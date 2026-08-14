#pragma once
// BAYCKRC-FLRC-DATALINK Stop-and-Wait ARQ（纯软件模块，无硬件依赖）

#include <stdint.h>
#include "frame_codec.h"

#define ARQ_MAX_RETRY_DEFAULT 3

typedef struct
{
    uint16_t tx_seq;          // 下一个要发送的 seq
    uint16_t expected_rx_seq; // 期望接收的 seq
    uint16_t last_rx_ack;     // 最近收到的 ACK（用于 piggyback）
    uint8_t  retry_count;     // 当前重试次数
    uint8_t  max_retry;       // 最大重试次数
    uint16_t dropped;         // 放弃（超最大重试）的帧数统计
} Arq;

#ifdef __cplusplus
extern "C" {
#endif

void arqInit(Arq *arq, uint8_t max_retry);

// 构建发送帧：填入当前 tx_seq 和 piggyback ack（last_rx_ack）
// 同时填入 payload 和 type（不推进 tx_seq，只有收到 ACK 才推进）
void arqBuildTxFrame(Arq *arq, Frame *frame, const uint8_t *payload, uint8_t len, uint8_t type);

// 收到 ACK：如果 ack == tx_seq，说明当前帧已确认，推进 tx_seq 并清零 retry
// 返回 1=当前帧已确认(可发新帧), 0=旧 ack(忽略)
int arqOnAck(Arq *arq, uint16_t ack);

// 超时：重试次数+1。返回 1=还有重试机会(应重传), 0=超过最大重试(放弃当前帧：
// 推进 tx_seq、清零 retry_count、dropped++)
int arqOnTimeout(Arq *arq);

// 处理收到的数据帧（seq 比较用 16-bit 环绕安全的方式）：
//   seq == expected_rx_seq：新数据，推进 expected，更新 last_rx_ack，返回 1(交付)
//   seq >  expected_rx_seq（间隙/超前）：发送端放弃了一些帧，跳间隙交付，expected=seq+1，返回 1
//   seq <  expected_rx_seq（重复/旧）：重新 ACK，返回 0(不交付)
//   非 DATA 帧：不交付、不改 last_rx_ack，返回 0
int arqRxProcess(Arq *arq, const Frame *frame);

// 是否还有待确认的帧（retry_count > 0 或未收到 ACK）
// 简化：始终返回 1（上层决定是否重传）

#ifdef __cplusplus
}
#endif
