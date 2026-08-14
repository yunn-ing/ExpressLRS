#pragma once
// BAYCKRC-FLRC-DATALINK 诊断统计（纯软件模块，无硬件依赖）
// 由 main.cpp 在数据通路各观测点累加，AT+STAT? 读出。

#include <stdint.h>

typedef struct
{
    uint32_t tx_uart_bytes;     // UART 输入（进入 TX FIFO 的字节数）
    uint32_t rx_uart_bytes;     // UART 输出（RX FIFO 交付的字节数）
    uint32_t tx_rf_frames;      // 发送的 RF 帧数
    uint32_t rx_rf_frames;      // 成功接收的 RF 帧数
    uint32_t crc_errors;        // FLRC CRC 错误
    uint32_t sync_errors;       // 同步字错误
    uint32_t timeouts;          // RX 等待超时次数
    uint32_t retries;           // ARQ 重传次数
    uint32_t duplicates;        // ARQ 重复包（重新 ACK，不交付）
    uint32_t drops;             // ARQ 放弃帧数
    uint16_t tx_fifo_highwater; // TX FIFO 峰值占用
    uint16_t rx_fifo_highwater; // RX FIFO 峰值占用
    int16_t  last_rssi;         // 最近 RSSI (dBm)
    int16_t  min_rssi;          // 最小 RSSI
    int16_t  max_rssi;          // 最大 RSSI
    uint32_t rssi_count;        // 已记录 RSSI 样本数
    uint32_t resync_count;      // 接收端跳间隙/重同步次数
} RadioStats;

#ifdef __cplusplus
extern "C" {
#endif

void statsInit(RadioStats *s);
void statsNoteRssi(RadioStats *s, int16_t rssi);

#ifdef __cplusplus
}
#endif
