// BAYCKRC-FLRC-DATALINK Stop-and-Wait ARQ 实现（纯 C，无硬件依赖）

#include "arq.h"

void arqInit(Arq *arq, uint8_t max_retry)
{
    arq->tx_seq = 0;
    arq->expected_rx_seq = 0;
    arq->last_rx_ack = 0;
    arq->retry_count = 0;
    arq->max_retry = max_retry;
    arq->dropped = 0;
}

void arqBuildTxFrame(Arq *arq, Frame *frame, const uint8_t *payload, uint8_t len, uint8_t type)
{
    frame->type = type;
    frame->link_id = 0;
    frame->epoch = 0;
    frame->seq = arq->tx_seq;
    frame->ack = arq->last_rx_ack;  // piggyback ACK
    frame->payload_len = len;
    if (len > 0 && payload != NULL)
    {
        for (uint8_t i = 0; i < len && i < FRAME_PAYLOAD_LEN; i++)
            frame->payload[i] = payload[i];
    }
}

int arqOnAck(Arq *arq, uint16_t ack)
{
    if (ack == arq->tx_seq)
    {
        arq->tx_seq++;       // 推进到下一个 seq
        arq->retry_count = 0; // 清零重试
        return 1;            // 当前帧已确认
    }
    return 0;                // 旧 ack，忽略
}

int arqOnTimeout(Arq *arq)
{
    arq->retry_count++;
    if (arq->retry_count > arq->max_retry)
    {
        // 超过最大重试：放弃当前帧，推进 tx_seq、清零重试、丢帧计数+1
        arq->tx_seq++;
        arq->retry_count = 0;
        arq->dropped++;
        return 0;
    }
    return 1;                // 还有重试机会
}

int arqRxProcess(Arq *arq, const Frame *frame)
{
    // 非 DATA 帧（KEEPALIVE/SYNC）不含数据，不交付，也不修改 last_rx_ack
    if (frame->type != FRAME_TYPE_DATA)
    {
        return 0;
    }

    // 16-bit 环绕安全的差值：>0 表示 seq 超前于 expected，<0 表示 seq 落后于 expected
    int16_t delta = (int16_t)(frame->seq - arq->expected_rx_seq);

    if (delta == 0)
    {
        // 新数据
        arq->expected_rx_seq++;
        arq->last_rx_ack = frame->seq;
        return 1;            // 交付
    }
    else if (delta > 0)
    {
        // 间隙/超前：发送端放弃了一些帧，跳间隙交付
        arq->expected_rx_seq = frame->seq + 1;
        arq->last_rx_ack = frame->seq;
        return 1;            // 交付
    }
    else
    {
        // 重复/旧数据：重新 ACK，但不交付
        arq->last_rx_ack = frame->seq;
        return 0;
    }
}
