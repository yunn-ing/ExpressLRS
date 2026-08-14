// BAYCKRC-FLRC-DATALINK Frame 编解码器实现（纯 C，无硬件依赖）

#include "frame_codec.h"
#include <string.h>

void frameEncode(uint8_t *buf, const Frame *frame)
{
    uint8_t payload_len = frame->payload_len;
    if (payload_len > FRAME_PAYLOAD_LEN)
        payload_len = FRAME_PAYLOAD_LEN;

    buf[FRAME_OFF_MAGIC]     = FRAME_MAGIC_0;
    buf[FRAME_OFF_MAGIC + 1] = FRAME_MAGIC_1;
    buf[FRAME_OFF_VERSION]   = FRAME_VERSION;
    buf[FRAME_OFF_TYPE]      = frame->type;
    buf[FRAME_OFF_LINK_ID]   = frame->link_id;
    buf[FRAME_OFF_EPOCH]     = frame->epoch;
    buf[FRAME_OFF_SEQ]       = (uint8_t)(frame->seq >> 8);
    buf[FRAME_OFF_SEQ + 1]   = (uint8_t)(frame->seq & 0xFF);
    buf[FRAME_OFF_ACK]       = (uint8_t)(frame->ack >> 8);
    buf[FRAME_OFF_ACK + 1]   = (uint8_t)(frame->ack & 0xFF);
    buf[FRAME_OFF_PAYLOAD_LEN] = payload_len;
    buf[FRAME_OFF_FLAGS]    = frame->flags;

    if (payload_len > 0)
        memcpy(&buf[FRAME_OFF_PAYLOAD], frame->payload, payload_len);
    // 剩余 payload 区域清零
    memset(&buf[FRAME_OFF_PAYLOAD + payload_len], 0, FRAME_PAYLOAD_LEN - payload_len);
}

int frameDecode(const uint8_t *buf, Frame *frame)
{
    if (buf[FRAME_OFF_MAGIC] != FRAME_MAGIC_0 || buf[FRAME_OFF_MAGIC + 1] != FRAME_MAGIC_1)
        return FRAME_DECODE_ERR_MAGIC;

    if (buf[FRAME_OFF_VERSION] != FRAME_VERSION)
        return FRAME_DECODE_ERR_VERSION;

    if (buf[FRAME_OFF_PAYLOAD_LEN] > FRAME_PAYLOAD_LEN)
        return FRAME_DECODE_ERR_PAYLOAD;

    frame->type        = buf[FRAME_OFF_TYPE];
    frame->link_id     = buf[FRAME_OFF_LINK_ID];
    frame->epoch       = buf[FRAME_OFF_EPOCH];
    frame->seq         = ((uint16_t)buf[FRAME_OFF_SEQ] << 8) | buf[FRAME_OFF_SEQ + 1];
    frame->ack         = ((uint16_t)buf[FRAME_OFF_ACK] << 8) | buf[FRAME_OFF_ACK + 1];
    frame->payload_len = buf[FRAME_OFF_PAYLOAD_LEN];
    frame->flags       = buf[FRAME_OFF_FLAGS];

    if (frame->payload_len > 0)
        memcpy(frame->payload, &buf[FRAME_OFF_PAYLOAD], frame->payload_len);

    return FRAME_DECODE_OK;
}
