#pragma once
// BAYCKRC-FLRC-DATALINK Frame 编解码器（纯软件模块，无硬件依赖）
// 固定 64 字节帧：12 字节头 + 52 字节 payload

#include <stdint.h>
#include <stddef.h>

#define FRAME_TOTAL_LEN    60
#define FRAME_HEADER_LEN   12
#define FRAME_PAYLOAD_LEN  48

#define FRAME_MAGIC_0      0xBA
#define FRAME_MAGIC_1      0xBE
#define FRAME_VERSION      0x01

// 类型（TYPE_FLAGS 低 4 位）
#define FRAME_TYPE_DATA      0x00
#define FRAME_TYPE_KEEPALIVE 0x01
#define FRAME_TYPE_SYNC      0x02

// FLAGS 位（byte 11，滑动窗口 burst 控制）
#define FRAME_FLAG_END_BURST 0x01  // 该帧是本次 burst 的最后一帧，接收端收到后应回累积 ACK

// 字段偏移
#define FRAME_OFF_MAGIC      0
#define FRAME_OFF_VERSION    2
#define FRAME_OFF_TYPE       3
#define FRAME_OFF_LINK_ID    4
#define FRAME_OFF_EPOCH      5
#define FRAME_OFF_SEQ        6
#define FRAME_OFF_ACK        8
#define FRAME_OFF_PAYLOAD_LEN 10
#define FRAME_OFF_FLAGS      11
#define FRAME_OFF_PAYLOAD    12

// 解码结果
#define FRAME_DECODE_OK        0
#define FRAME_DECODE_ERR_LEN   (-1)  // 长度错误
#define FRAME_DECODE_ERR_MAGIC (-2)  // magic 错误
#define FRAME_DECODE_ERR_VERSION (-3) // 版本错误
#define FRAME_DECODE_ERR_PAYLOAD (-4) // payload 长度非法

typedef struct
{
    uint8_t  type;          // 帧类型
    uint8_t  link_id;       // 链路 ID
    uint8_t  epoch;         // 纪元
    uint16_t seq;           // 序号
    uint16_t ack;           // 确认序号（piggyback）
    uint8_t  payload_len;   // payload 实际长度
    uint8_t  flags;         // 控制标志（FRAME_FLAG_*）
    uint8_t  payload[FRAME_PAYLOAD_LEN];
} Frame;

#ifdef __cplusplus
extern "C" {
#endif

// 编码：把 Frame 字段写入 64 字节 buf
void frameEncode(uint8_t *buf, const Frame *frame);

// 解码：从 64 字节 buf 提取 Frame 字段，返回 FRAME_DECODE_*
int frameDecode(const uint8_t *buf, Frame *frame);

#ifdef __cplusplus
}
#endif
