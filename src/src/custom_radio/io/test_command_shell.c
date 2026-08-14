// CommandShell 单元测试（PC host 运行）
// 编译: gcc -o test_command_shell test_command_shell.c command_shell.c ../config/radio_config.c -I..

#include "command_shell.h"
#include <stdio.h>
#include <string.h>

static int g_fail = 0;

static void check(int cond, const char *name)
{
    if (cond) {
        printf("PASS: %s\n", name);
    } else {
        printf("FAIL: %s\n", name);
        g_fail++;
    }
}

// 把 resp_out 排空为字符串并复位
static void drain_resp(CommandShell *c, char *out, int cap)
{
    int n = c->resp_out_len < cap - 1 ? c->resp_out_len : cap - 1;
    memcpy(out, c->resp_out, n);
    out[n] = '\0';
    c->resp_out_len = 0;
}

static void drain_data(CommandShell *c, char *out, int cap)
{
    int n = c->data_out_len < cap - 1 ? c->data_out_len : cap - 1;
    memcpy(out, c->data_out, n);
    out[n] = '\0';
    c->data_out_len = 0;
}

static int resp_equals(CommandShell *c, const char *expect)
{
    char got[256];
    drain_resp(c, got, sizeof(got));
    return strcmp(got, expect) == 0;
}

// 逐字节喂一个字符串，时间戳连续（t 起）
static void feed_str(CommandShell *c, const char *s, uint32_t t)
{
    for (; *s; s++, t++)
        cmdFeed(c, (uint8_t)*s, t);
}

// 带守卫进入 COMMAND：前置静默 → +++BFR → 尾随静默
static void enter_cmd_guarded(CommandShell *c, uint32_t t)
{
    cmdFeed(c, '+', t + 1000);
    cmdFeed(c, '+', t + 1001);
    cmdFeed(c, '+', t + 1002);
    cmdFeed(c, 'B', t + 1003);
    cmdFeed(c, 'F', t + 1004);
    cmdFeed(c, 'R', t + 1005);
    cmdPoll(c, t + 1600); // 尾随静默 >= 500ms
}

static void test_guarded_escape(void)
{
    CommandShell c;
    RadioConfigStore cfg;
    RadioStats stats;
    cfgInit(&cfg);
    statsInit(&stats);
    cmdInit(&c, &cfg, &stats);

    enter_cmd_guarded(&c, 0);
    check(c.mode == CMD_MODE_COMMAND, "守卫 +++BFR 进入 COMMAND");
    check(resp_equals(&c, "OK:CMD\r\n"), "回复 OK:CMD");
}

static void test_escape_without_silence(void)
{
    CommandShell c;
    RadioConfigStore cfg;
    RadioStats stats;
    cfgInit(&cfg);
    statsInit(&stats);
    cmdInit(&c, &cfg, &stats);

    feed_str(&c, "+++BFR", 0); // 无前置静默
    check(c.mode == CMD_MODE_DATA, "无静默 +++BFR 不进入 COMMAND");
    check(c.resp_out_len == 0, "  无任何响应");
    char got[16];
    drain_data(&c, got, sizeof(got));
    check(strcmp(got, "+++BFR") == 0, "  +++BFR 作为数据透传");
}

static void test_escape_abort(void)
{
    CommandShell c;
    RadioConfigStore cfg;
    RadioStats stats;
    cfgInit(&cfg);
    statsInit(&stats);
    cmdInit(&c, &cfg, &stats);

    // 前置静默 + +++BFR，但尾随静默不足（500ms 内又来字节）
    cmdFeed(&c, '+', 1000);
    cmdFeed(&c, '+', 1001);
    cmdFeed(&c, '+', 1002);
    cmdFeed(&c, 'B', 1003);
    cmdFeed(&c, 'F', 1004);
    cmdFeed(&c, 'R', 1005);
    cmdFeed(&c, 'X', 1200); // 195ms < 500ms → 中止

    check(c.mode == CMD_MODE_DATA, "尾随静默不足 → 保持 DATA");
    check(c.resp_out_len == 0, "  无响应");
    char got[16];
    drain_data(&c, got, sizeof(got));
    check(strcmp(got, "+++BFRX") == 0, "  中止后 +++BFRX 透传为数据");
}

static void test_random_binary_no_trigger(void)
{
    CommandShell c;
    RadioConfigStore cfg;
    RadioStats stats;
    cfgInit(&cfg);
    statsInit(&stats);
    cmdInit(&c, &cfg, &stats);

    // 确定性 LCG，生成伪随机二进制，连续无静默
    uint32_t state = 0x12345678u;
    int triggered = 0;
    const int N = 1000000;

    for (int i = 0; i < N; i++)
    {
        state = state * 1664525u + 1013904223u;
        uint8_t b = (uint8_t)(state >> 24);
        cmdFeed(&c, b, (uint32_t)i);
        if (c.mode == CMD_MODE_COMMAND)
        {
            triggered = 1;
            break;
        }
        if (i % 200 == 0) // 模拟 app 周期性排空 data_out
            c.data_out_len = 0;
    }
    check(!triggered, "1000000 字节伪随机二进制误触发次数 = 0");
    check(c.resp_out_len == 0, "  随机流无命令响应");
}

static void test_command_set(void)
{
    CommandShell c;
    RadioConfigStore cfg;
    RadioStats stats;
    cfgInit(&cfg);
    statsInit(&stats);
    cmdInit(&c, &cfg, &stats);
    enter_cmd_guarded(&c, 0);
    drain_resp(&c, (char[256]){0}, 256); // 丢弃 OK:CMD

    feed_str(&c, "AT\r", 2000);
    check(resp_equals(&c, "OK\r\n"), "AT → OK");

    feed_str(&c, "ATI\r", 3000);
    check(resp_equals(&c,
        "BAYCKRC-FLRC-DATALINK\r\n"
        "FW=0.1.0\r\n"
        "MCU=ESP8285\r\n"
        "RADIO=SX1281\r\n"
        "PHY=FLRC\r\n"
        "ROLE=MASTER\r\n"
        "MODE=IDLE\r\n"
        "OK\r\n"), "ATI → banner");

    feed_str(&c, "AT+MODE?\r", 4000);
    check(resp_equals(&c, "+MODE:IDLE\r\nOK\r\n"), "AT+MODE? 查询");

    feed_str(&c, "AT+MODE=LINK\r", 5000);
    check(resp_equals(&c, "OK\r\n"), "AT+MODE=LINK 设置");
    check(cfg.current.mode == MODE_LINK, "  cfg mode=LINK");

    feed_str(&c, "AT+MODE=BAD\r", 6000);
    check(resp_equals(&c, "ERROR\r\n"), "AT+MODE=BAD 报错");

    feed_str(&c, "AT+ROLE=SLAVE\r", 7000);
    check(resp_equals(&c, "OK\r\n"), "AT+ROLE=SLAVE 设置");
    check(cfg.current.role == ROLE_SLAVE, "  cfg role=SLAVE");

    feed_str(&c, "AT+ROLE?\r", 8000);
    check(resp_equals(&c, "+ROLE:SLAVE\r\nOK\r\n"), "AT+ROLE? 查询");

    feed_str(&c, "AT+FREQ=2445000000\r", 9000);
    check(resp_equals(&c, "OK\r\n"), "AT+FREQ=2445000000 设置");
    check(cfg.current.freq_hz == 2445000000UL, "  cfg freq 已更新");

    feed_str(&c, "AT+FREQ=999\r", 10000);
    check(resp_equals(&c, "ERROR\r\n"), "AT+FREQ 越界报错");

    feed_str(&c, "AT+FREQ?\r", 11000);
    check(resp_equals(&c, "+FREQ:2445000000\r\nOK\r\n"), "AT+FREQ? 查询");

    feed_str(&c, "AT+PROFILE=FAST\r", 12000);
    check(resp_equals(&c, "OK\r\n"), "AT+PROFILE=FAST 设置");
    check(cfg.current.profile == PROFILE_FAST, "  cfg profile=FAST");

    feed_str(&c, "AT+POWER=10\r", 13000);
    check(resp_equals(&c, "OK\r\n"), "AT+POWER=10 设置");
    feed_str(&c, "AT+POWER=99\r", 14000);
    check(resp_equals(&c, "ERROR\r\n"), "AT+POWER=99 越界报错");

    feed_str(&c, "AT+LINKID=7\r", 15000);
    check(resp_equals(&c, "OK\r\n"), "AT+LINKID=7 设置");
    check(cfg.current.link_id == 7, "  cfg link_id=7");

    // 预置统计值，验证 AT+STAT? 完整输出
    stats.tx_uart_bytes = 1000;
    stats.rx_uart_bytes = 2000;
    stats.tx_rf_frames = 100;
    stats.rx_rf_frames = 99;
    stats.crc_errors = 1;
    stats.sync_errors = 2;
    stats.timeouts = 3;
    stats.retries = 4;
    stats.duplicates = 5;
    stats.drops = 6;
    stats.tx_fifo_highwater = 48;
    stats.rx_fifo_highwater = 32;
    stats.last_rssi = -40;
    stats.min_rssi = -60;
    stats.max_rssi = -30;
    stats.resync_count = 7;

    feed_str(&c, "AT+STAT?\r", 16000);
    {
        char got[512];
        drain_resp(&c, got, sizeof(got));
        check(strstr(got, "+TX_UART:1000\r\n") != NULL, "AT+STAT? 含 TX_UART");
        check(strstr(got, "+RX_UART:2000\r\n") != NULL, "  RX_UART");
        check(strstr(got, "+CRC_ERR:1\r\n") != NULL, "  CRC_ERR");
        check(strstr(got, "+DROP:6\r\n") != NULL, "  DROP");
        check(strstr(got, "+TX_FIFO_HW:48\r\n") != NULL, "  TX_FIFO_HW");
        check(strstr(got, "+RSSI:-40\r\n") != NULL, "  RSSI 负数正确");
        check(strstr(got, "+RSSI_MIN:-60\r\n") != NULL, "  RSSI_MIN");
        check(strstr(got, "+RSSI_MAX:-30\r\n") != NULL, "  RSSI_MAX");
        check(strstr(got, "+RESYNC:7\r\n") != NULL, "  RESYNC");
        check(strstr(got, "\r\nOK\r\n") != NULL, "  以 OK 结尾");
    }

    feed_str(&c, "AT+SAVE\r", 17000);
    check(resp_equals(&c, "OK\r\n"), "AT+SAVE → OK");
    check(cfg.saved.link_id == 7, "  save 后 saved 同步");

    feed_str(&c, "AT+DEFAULT\r", 18000);
    check(resp_equals(&c, "OK\r\n"), "AT+DEFAULT → OK");
    check(cfg.current.freq_hz == 2440000000UL, "  default 恢复 freq");

    feed_str(&c, "AT+RESET\r", 19000);
    check(resp_equals(&c, "OK\r\n"), "AT+RESET → OK");
    check(c.pending_reset == 1, "  pending_reset 置位");

    feed_str(&c, "FOO\r", 20000);
    check(resp_equals(&c, "ERROR\r\n"), "未知命令 → ERROR");
}

static void test_ato_back_to_data(void)
{
    CommandShell c;
    RadioConfigStore cfg;
    RadioStats stats;
    cfgInit(&cfg);
    statsInit(&stats);
    cmdInit(&c, &cfg, &stats);
    enter_cmd_guarded(&c, 0);
    drain_resp(&c, (char[256]){0}, 256);

    feed_str(&c, "ATO\r", 2000);
    check(resp_equals(&c, "OK:DATA\r\n"), "ATO → OK:DATA");
    check(c.mode == CMD_MODE_DATA, "  ATO 回到 DATA");

    // 回到 DATA 后，普通字节应透传
    cmdFeed(&c, 'H', 3000);
    cmdFeed(&c, 'i', 3001);
    char got[8];
    drain_data(&c, got, sizeof(got));
    check(strcmp(got, "Hi") == 0, "  DATA 模式字节透传");
}

int main(void)
{
    test_guarded_escape();
    test_escape_without_silence();
    test_escape_abort();
    test_random_binary_no_trigger();
    test_command_set();
    test_ato_back_to_data();

    printf("\n%s\n", g_fail == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_fail == 0 ? 0 : 1;
}
