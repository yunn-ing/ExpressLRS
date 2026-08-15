// BAYCKRC-FLRC-DATALINK 半双工 Go-Back-N 滑动窗口 ARQ 实现（纯 C，无硬件依赖）

#include "arq.h"

void arqInit(Arq *arq, uint8_t max_retry, uint8_t window)
{
    arq->send_base = 0;
    arq->next_seq = 0;
    arq->expected_rx_seq = 0;
    arq->window = window;
    arq->retry_count = 0;
    arq->max_retry = max_retry;
    arq->dropped = 0;
    arq->epoch = 1;           // 默认会话 1；调用方可用随机值覆盖（重启后变化）
    arq->last_rx_epoch = 0;   // 0 = 尚未同步到对端
}

int arqCanSend(const Arq *arq)
{
    int16_t outstanding = (int16_t)(arq->next_seq - arq->send_base);
    return outstanding < (int16_t)arq->window;
}

int arqOutstanding(const Arq *arq)
{
    return (int)(int16_t)(arq->next_seq - arq->send_base);
}

uint16_t arqBuildTxFrame(Arq *arq, Frame *frame, const uint8_t *payload, uint8_t len, uint8_t type, uint8_t flags)
{
    frame->type = type;
    frame->link_id = 0;
    frame->epoch = arq->epoch;         // 本端会话 ID
    frame->seq = arq->next_seq;
    frame->ack = arq->expected_rx_seq;  // piggyback 累积 ACK（双向共用）
    frame->payload_len = len;
    frame->flags = flags;
    if (len > 0 && payload != NULL)
    {
        for (uint8_t i = 0; i < len && i < FRAME_PAYLOAD_LEN; i++)
            frame->payload[i] = payload[i];
    }
    arq->next_seq++;  // 发送即占用窗口
    return frame->seq;
}

void arqBuildAckFrame(Arq *arq, Frame *frame)
{
    frame->type = FRAME_TYPE_KEEPALIVE;
    frame->link_id = 0;
    frame->epoch = arq->epoch;         // 本端会话 ID
    frame->seq = arq->next_seq;
    frame->ack = arq->expected_rx_seq;  // 累积 ack：seq < expected 已全部确认
    frame->payload_len = 0;
    frame->flags = 0;
}

int arqOnAck(Arq *arq, uint16_t ack)
{
    // ack=N 表示 seq<N 已确认。计算相对 send_base 的推进量（16-bit 环绕安全）
    int16_t advance = (int16_t)(ack - arq->send_base);
    if (advance <= 0)
        return 0;  // 旧/重复 ack，无推进

    // 防御：ack 不得超过已发送范围
    int16_t outstanding = (int16_t)(arq->next_seq - arq->send_base);
    if (advance > outstanding)
        advance = outstanding;

    arq->send_base = (uint16_t)(arq->send_base + advance);
    arq->retry_count = 0;  // 有确认就清零重试
    return (int)advance;
}

int arqOnTimeout(Arq *arq)
{
    arq->retry_count++;
    if (arq->retry_count > arq->max_retry)
    {
        // 超过最大重试：不清零窗口（不放弃），持续重发以保证 byte-perfect 不丢帧。
        // 仅记录一次"超限重发"事件供诊断；链路恢复后重发窗口会按序被接收。
        arq->retry_count = 0;
        arq->dropped++;
    }
    return 1;  // 总是重发整个窗口
}

int arqRxProcess(Arq *arq, const Frame *frame)
{
    // 非 DATA 帧（KEEPALIVE/SYNC）不含数据，不交付，也不修改 expected_rx_seq
    if (frame->type != FRAME_TYPE_DATA)
    {
        return 0;
    }

    // 对端 epoch 变化（新会话/重启）→ 重新同步到对端当前 seq，丢弃旧会话进度
    if (frame->epoch != arq->last_rx_epoch)
    {
        arq->last_rx_epoch = frame->epoch;
        arq->expected_rx_seq = frame->seq;
    }

    // 纯 Go-Back-N：只按序交付。seq==expected 交付并推进，否则（乱序超前或重复）丢弃。
    // 不能"跳间隙交付"，否则与发送端整窗口重发冲突，会把真正丢失的帧永久跳过。
    int16_t delta = (int16_t)(frame->seq - arq->expected_rx_seq);

    if (delta == 0)
    {
        arq->expected_rx_seq++;
        return 1;            // 交付
    }
    return 0;                // 乱序/重复：丢弃，累积 ack 不变
}
