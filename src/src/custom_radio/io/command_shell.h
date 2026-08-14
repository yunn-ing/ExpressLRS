#pragma once
// BAYCKRC-FLRC-DATALINK 命令壳（纯软件模块，无硬件依赖）
// DATA ↔ COMMAND 模式切换（+++BFR 守卫）+ AT 命令解析。
// 时间由调用方以 now_ms 传入（PC 可测）。

#include <stdint.h>
#include "config/radio_config.h"
#include "diag/radio_stats.h"

#define CMD_ESCAPE_SEQ  "+++BFR"
#define CMD_ESCAPE_LEN  6
#define CMD_GUARD_MS    500

#define CMD_MODE_DATA     0
#define CMD_MODE_COMMAND  1

#define CMD_BUF_DATA_LEN  256
#define CMD_BUF_RESP_LEN  256
#define CMD_LINE_LEN      64

typedef struct
{
    uint8_t  mode;                 // CMD_MODE_DATA / CMD_MODE_COMMAND
    uint8_t  esc_len;              // 已匹配转义字符数 0..6
    uint8_t  esc_pending[CMD_ESCAPE_LEN]; // 候选转义字节（中止时冲刷为数据）
    uint32_t last_rx_ms;           // 上一个字节时间戳
    uint32_t uptime_ms;            // 最近 now_ms（供 AT+STAT?）

    char     line[CMD_LINE_LEN];
    uint8_t  line_len;

    // 透传数据输出（DATA 模式非转义字节，调用方负责排空 → TX FIFO）
    uint8_t  data_out[CMD_BUF_DATA_LEN];
    uint16_t data_out_len;
    uint16_t data_overflow;        // 因 data_out 满被丢弃的字节数（诊断）

    // 命令响应输出（调用方负责排空 → UART TX）
    uint8_t  resp_out[CMD_BUF_RESP_LEN];
    uint16_t resp_out_len;

    uint8_t  pending_reset;        // AT+RESET 置位，由 app 处理

    RadioConfigStore *cfg;
    RadioStats       *stats;       // 诊断统计（供 AT+STAT?）
} CommandShell;

#ifdef __cplusplus
extern "C" {
#endif

void cmdInit(CommandShell *c, RadioConfigStore *cfg, RadioStats *stats);
void cmdFeed(CommandShell *c, uint8_t b, uint32_t now_ms); // 喂一个字节
void cmdPoll(CommandShell *c, uint32_t now_ms);            // 检测尾随静默 → 进 COMMAND

#ifdef __cplusplus
}
#endif
