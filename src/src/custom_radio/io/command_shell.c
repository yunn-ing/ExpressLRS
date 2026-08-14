// BAYCKRC-FLRC-DATALINK 命令壳实现（纯 C，无硬件依赖）

#include "command_shell.h"
#include <stdio.h>

static int asciiLower(int ch)
{
    if (ch >= 'A' && ch <= 'Z')
        return ch + 32;
    return ch;
}

static int cieq(const char *a, const char *b)
{
    while (*a && *b)
    {
        if (asciiLower((unsigned char)*a) != asciiLower((unsigned char)*b))
            return 0;
        a++;
        b++;
    }
    return *a == *b;
}

// 若 s 以 p 开头（大小写不敏感），返回指向剩余部分的指针，否则 NULL
static const char *ciPrefix(const char *s, const char *p)
{
    while (*p)
    {
        if (asciiLower((unsigned char)*s) != asciiLower((unsigned char)*p))
            return NULL;
        s++;
        p++;
    }
    return s;
}

static int parseU32(const char *s, uint32_t *out)
{
    if (*s == '\0')
        return 0;
    uint32_t v = 0;
    for (; *s; s++)
    {
        if (*s < '0' || *s > '9')
            return 0;
        v = v * 10u + (uint32_t)(*s - '0');
    }
    *out = v;
    return 1;
}

static void respByte(CommandShell *c, uint8_t b)
{
    if (c->resp_out_len < CMD_BUF_RESP_LEN)
        c->resp_out[c->resp_out_len++] = b;
}

static void respStr(CommandShell *c, const char *s)
{
    while (*s)
        respByte(c, (uint8_t)*s++);
}

static void respU32(CommandShell *c, uint32_t v)
{
    char tmp[16];
    snprintf(tmp, sizeof(tmp), "%lu", (unsigned long)v);
    respStr(c, tmp);
}

static void respI32(CommandShell *c, int32_t v)
{
    char tmp[16];
    snprintf(tmp, sizeof(tmp), "%ld", (long)v);
    respStr(c, tmp);
}

static void respOk(CommandShell *c)
{
    respStr(c, "OK\r\n");
}

static void respError(CommandShell *c)
{
    respStr(c, "ERROR\r\n");
}

static void dataPush(CommandShell *c, uint8_t b)
{
    if (c->data_out_len < CMD_BUF_DATA_LEN)
        c->data_out[c->data_out_len++] = b;
    else
        c->data_overflow++;
}

static void flushEsc(CommandShell *c)
{
    for (uint8_t i = 0; i < c->esc_len; i++)
        dataPush(c, c->esc_pending[i]);
    c->esc_len = 0;
}

static void enterCommand(CommandShell *c)
{
    c->mode = CMD_MODE_COMMAND;
    c->esc_len = 0;
    c->line_len = 0;
    respStr(c, "OK:CMD\r\n");
}

static void enterData(CommandShell *c)
{
    c->mode = CMD_MODE_DATA;
    c->esc_len = 0;
    c->line_len = 0;
    c->last_rx_ms = c->uptime_ms; // 重新要求前置静默
    respStr(c, "OK:DATA\r\n");
}

static void respAti(CommandShell *c)
{
    RadioConfigStore *cfg = c->cfg;
    respStr(c, "BAYCKRC-FLRC-DATALINK\r\n");
    respStr(c, "FW=0.1.0\r\n");
    respStr(c, "MCU=ESP8285\r\n");
    respStr(c, "RADIO=SX1281\r\n");
    respStr(c, "PHY=FLRC\r\n");
    respStr(c, "ROLE="); respStr(c, cfgRoleName(cfg->current.role)); respStr(c, "\r\n");
    respStr(c, "MODE="); respStr(c, cfgModeName(cfg->current.mode)); respStr(c, "\r\n");
    respOk(c);
}

static void respStats(CommandShell *c)
{
    RadioStats *s = c->stats;
    if (!s)
    {
        respError(c);
        return;
    }
    respStr(c, "+UPTIME:"); respU32(c, c->uptime_ms); respStr(c, "\r\n");
    respStr(c, "+TX_UART:"); respU32(c, s->tx_uart_bytes); respStr(c, "\r\n");
    respStr(c, "+RX_UART:"); respU32(c, s->rx_uart_bytes); respStr(c, "\r\n");
    respStr(c, "+TX_RF:"); respU32(c, s->tx_rf_frames); respStr(c, "\r\n");
    respStr(c, "+RX_RF:"); respU32(c, s->rx_rf_frames); respStr(c, "\r\n");
    respStr(c, "+CRC_ERR:"); respU32(c, s->crc_errors); respStr(c, "\r\n");
    respStr(c, "+SYNC_ERR:"); respU32(c, s->sync_errors); respStr(c, "\r\n");
    respStr(c, "+TIMEOUT:"); respU32(c, s->timeouts); respStr(c, "\r\n");
    respStr(c, "+RETRY:"); respU32(c, s->retries); respStr(c, "\r\n");
    respStr(c, "+DUP:"); respU32(c, s->duplicates); respStr(c, "\r\n");
    respStr(c, "+DROP:"); respU32(c, s->drops); respStr(c, "\r\n");
    respStr(c, "+TX_FIFO_HW:"); respU32(c, s->tx_fifo_highwater); respStr(c, "\r\n");
    respStr(c, "+RX_FIFO_HW:"); respU32(c, s->rx_fifo_highwater); respStr(c, "\r\n");
    respStr(c, "+RSSI:"); respI32(c, s->last_rssi); respStr(c, "\r\n");
    respStr(c, "+RSSI_MIN:"); respI32(c, s->min_rssi); respStr(c, "\r\n");
    respStr(c, "+RSSI_MAX:"); respI32(c, s->max_rssi); respStr(c, "\r\n");
    respStr(c, "+RESYNC:"); respU32(c, s->resync_count); respStr(c, "\r\n");
    respOk(c);
}

static void cmdParseLine(CommandShell *c)
{
    const char *ln = c->line;
    RadioConfigStore *cfg = c->cfg;
    const char *p;

    if (cieq(ln, "AT"))      { respOk(c); return; }
    if (cieq(ln, "ATI"))     { respAti(c); return; }
    if (cieq(ln, "ATO"))     { enterData(c); return; }
    if (cieq(ln, "AT+SAVE")) { cfgSave(cfg); respOk(c); return; }
    if (cieq(ln, "AT+DEFAULT")) { cfgReset(cfg); respOk(c); return; }
    if (cieq(ln, "AT+RESET"))   { c->pending_reset = 1; respOk(c); return; }

    p = ciPrefix(ln, "AT+MODE");
    if (p)
    {
        if (p[0] == '?')
        {
            respStr(c, "+MODE:"); respStr(c, cfgModeName(cfg->current.mode));
            respStr(c, "\r\n"); respOk(c);
        }
        else if (p[0] == '=')
        {
            uint8_t v;
            if (cieq(p + 1, "IDLE")) v = MODE_IDLE;
            else if (cieq(p + 1, "LINK")) v = MODE_LINK;
            else { respError(c); return; }
            if (cfgSetMode(cfg, v)) respOk(c); else respError(c);
        }
        else respError(c);
        return;
    }

    p = ciPrefix(ln, "AT+ROLE");
    if (p)
    {
        if (p[0] == '?')
        {
            respStr(c, "+ROLE:"); respStr(c, cfgRoleName(cfg->current.role));
            respStr(c, "\r\n"); respOk(c);
        }
        else if (p[0] == '=')
        {
            uint8_t v;
            if (cieq(p + 1, "MASTER")) v = ROLE_MASTER;
            else if (cieq(p + 1, "SLAVE")) v = ROLE_SLAVE;
            else { respError(c); return; }
            if (cfgSetRole(cfg, v)) respOk(c); else respError(c);
        }
        else respError(c);
        return;
    }

    p = ciPrefix(ln, "AT+FREQ");
    if (p)
    {
        if (p[0] == '?')
        {
            respStr(c, "+FREQ:"); respU32(c, cfg->current.freq_hz);
            respStr(c, "\r\n"); respOk(c);
        }
        else if (p[0] == '=')
        {
            uint32_t v;
            if (!parseU32(p + 1, &v) || !cfgSetFreq(cfg, v)) { respError(c); return; }
            respOk(c);
        }
        else respError(c);
        return;
    }

    p = ciPrefix(ln, "AT+PROFILE");
    if (p)
    {
        if (p[0] == '?')
        {
            respStr(c, "+PROFILE:"); respStr(c, cfgProfileName(cfg->current.profile));
            respStr(c, "\r\n"); respOk(c);
        }
        else if (p[0] == '=')
        {
            uint8_t v;
            if (cieq(p + 1, "SAFE")) v = PROFILE_SAFE;
            else if (cieq(p + 1, "NORMAL")) v = PROFILE_NORMAL;
            else if (cieq(p + 1, "FAST")) v = PROFILE_FAST;
            else { respError(c); return; }
            if (cfgSetProfile(cfg, v)) respOk(c); else respError(c);
        }
        else respError(c);
        return;
    }

    p = ciPrefix(ln, "AT+POWER");
    if (p)
    {
        if (p[0] == '?')
        {
            respStr(c, "+POWER:"); respU32(c, cfg->current.power);
            respStr(c, "\r\n"); respOk(c);
        }
        else if (p[0] == '=')
        {
            uint32_t v;
            if (!parseU32(p + 1, &v) || v > CFG_POWER_MAX) { respError(c); return; }
            cfgSetPower(cfg, (uint8_t)v);
            respOk(c);
        }
        else respError(c);
        return;
    }

    p = ciPrefix(ln, "AT+LINKID");
    if (p)
    {
        if (p[0] == '?')
        {
            respStr(c, "+LINKID:"); respU32(c, cfg->current.link_id);
            respStr(c, "\r\n"); respOk(c);
        }
        else if (p[0] == '=')
        {
            uint32_t v;
            if (!parseU32(p + 1, &v) || v > 255) { respError(c); return; }
            cfgSetLinkId(cfg, (uint8_t)v);
            respOk(c);
        }
        else respError(c);
        return;
    }

    p = ciPrefix(ln, "AT+STAT");
    if (p && p[0] == '?')
    {
        respStats(c);
        return;
    }

    respError(c);
}

static void cmdFeedLine(CommandShell *c, uint8_t b)
{
    if (b == '\r' || b == '\n')
    {
        if (c->line_len > 0)
        {
            c->line[c->line_len] = '\0';
            cmdParseLine(c);
            c->line_len = 0;
        }
        return;
    }
    if (b == 0x08) // 退格
    {
        if (c->line_len > 0)
            c->line_len--;
        return;
    }
    if (c->line_len >= CMD_LINE_LEN - 1)
        return; // 行满丢弃
    c->line[c->line_len++] = (char)b;
}

void cmdInit(CommandShell *c, RadioConfigStore *cfg, RadioStats *stats)
{
    c->mode = CMD_MODE_DATA;
    c->esc_len = 0;
    c->last_rx_ms = 0;
    c->uptime_ms = 0;
    c->line_len = 0;
    c->data_out_len = 0;
    c->data_overflow = 0;
    c->resp_out_len = 0;
    c->pending_reset = 0;
    c->cfg = cfg;
    c->stats = stats;
}

void cmdFeed(CommandShell *c, uint8_t b, uint32_t now_ms)
{
    c->uptime_ms = now_ms;

    if (c->mode == CMD_MODE_COMMAND)
    {
        c->last_rx_ms = now_ms;
        cmdFeedLine(c, b);
        return;
    }

    // DATA 模式转义守卫检测
    if (c->esc_len == CMD_ESCAPE_LEN)
    {
        // 完整 "+++BFR" 已匹配，等待尾随静默
        if (now_ms - c->last_rx_ms >= CMD_GUARD_MS)
        {
            enterCommand(c);
            cmdFeedLine(c, b); // 该字节作为 COMMAND 首个字节
        }
        else
        {
            flushEsc(c);
            dataPush(c, b);
        }
        c->last_rx_ms = now_ms;
        return;
    }

    if (c->esc_len > 0)
    {
        // 正在匹配转义序列
        if (b == (uint8_t)CMD_ESCAPE_SEQ[c->esc_len])
        {
            c->esc_pending[c->esc_len] = b;
            c->esc_len++;
        }
        else
        {
            flushEsc(c);
            dataPush(c, b);
        }
        c->last_rx_ms = now_ms;
        return;
    }

    // 空闲：需前置静默 + 首个 '+' 才开始转义
    if ((now_ms - c->last_rx_ms >= CMD_GUARD_MS) && b == (uint8_t)'+')
    {
        c->esc_pending[0] = b;
        c->esc_len = 1;
    }
    else
    {
        dataPush(c, b);
    }
    c->last_rx_ms = now_ms;
}

void cmdPoll(CommandShell *c, uint32_t now_ms)
{
    c->uptime_ms = now_ms;
    if (c->mode == CMD_MODE_DATA && c->esc_len == CMD_ESCAPE_LEN)
    {
        if (now_ms - c->last_rx_ms >= CMD_GUARD_MS)
            enterCommand(c);
    }
}
