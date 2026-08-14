#pragma once
// BAYCKRC-FLRC-DATALINK 半双工 Go-Back-N 滑动窗口 ARQ（纯软件模块，无硬件依赖）

#include <stdint.h>
#include "frame_codec.h"

#define ARQ_MAX_RETRY_DEFAULT 3
#define ARQ_WINDOW_DEFAULT    8

typedef struct
{
    uint16_t send_base;       // 窗口下界：最早未确认 seq（含）
    uint16_t next_seq;        // 窗口上界：下一发送 seq（不含）
    uint16_t expected_rx_seq; // 接收侧：期望收到的下一个 seq
    uint16_t last_rx_ack;     // 最近收到的累积 ack（piggyback 用）
    uint8_t  window;          // 窗口大小 W
    uint8_t  retry_count;     // 当前整窗口重发次数
    uint8_t  max_retry;       // 最大整窗口重发次数（超过后持续重发，仅计数）
    uint16_t dropped;         // 超限重发事件统计（诊断，不代表丢帧）
} Arq;

#ifdef __cplusplus
extern "C" {
#endif

void arqInit(Arq *arq, uint8_t max_retry, uint8_t window);

// 窗口是否还有空位（next_seq - send_base < window）
int arqCanSend(const Arq *arq);

// 窗口内已发送但未确认的帧数
int arqOutstanding(const Arq *arq);

// 构建发送帧：seq = next_seq（发送即占用窗口，next_seq++），ack = last_rx_ack（piggyback）
// 返回该帧的 seq，供发送端按 seq 索引窗口帧缓存（如 seq & (window-1)，window 须为 2 的幂）
uint16_t arqBuildTxFrame(Arq *arq, Frame *frame, const uint8_t *payload, uint8_t len, uint8_t type, uint8_t flags);

// 构建纯 ACK 帧（SLAVE 回累积 ACK）：type=KEEPALIVE，ack=expected_rx_seq，空 payload
void arqBuildAckFrame(Arq *arq, Frame *frame);

// 收到累积 ACK：ack=N 表示 seq<N 已全部确认。send_base 推进到 N（钳制在窗口内）
// 返回确认的帧数（>0 表示有推进），0=旧/重复 ack 无推进
int arqOnAck(Arq *arq, uint16_t ack);

// 超时：整窗口重发。retry_count++。始终返回 1（应重发整个窗口）。
// 超过 max_retry 时不清零窗口（不放弃，保证 byte-perfect 不丢帧），仅 dropped++ 记录超限事件。
int arqOnTimeout(Arq *arq);

// 处理收到的数据帧（纯 Go-Back-N，严格按序，16-bit 环绕安全比较）：
//   seq == expected_rx_seq：新数据，推进 expected，更新 last_rx_ack，返回 1(交付)
//   seq != expected_rx_seq（乱序超前或重复）：丢弃、不交付、不改 last_rx_ack，返回 0
//   非 DATA 帧：不交付、不改 last_rx_ack，返回 0
int arqRxProcess(Arq *arq, const Frame *frame);

#ifdef __cplusplus
}
#endif
