// ARQ 滑动窗口（Go-Back-N）单元测试（PC host 运行）
// 编译: gcc -o test_arq test_arq.c arq.c frame_codec.c

#include "arq.h"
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

// 基本：发 1 帧 + 累积 ACK 推进
static void test_basic_window(void)
{
    Arq tx;
    arqInit(&tx, 3, 8);
    Frame f;
    uint8_t p = 0xAA;
    arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, 0);
    check(f.seq == 0, "首帧 seq=0");
    check(tx.next_seq == 1 && tx.send_base == 0, "next_seq=1");
    check(arqOutstanding(&tx) == 1, "1 帧未确认");
    check(arqOnAck(&tx, 1) == 1, "ack=1 确认 1 帧");
    check(tx.send_base == 1, "send_base=1");
    check(arqOnAck(&tx, 0) == 0, "旧 ack=0 无推进");
}

// 窗口满：发满 W 帧后 arqCanSend=0，累积 ACK 后恢复空位
static void test_window_full(void)
{
    Arq tx;
    arqInit(&tx, 3, 8);
    int i;
    for (i = 0; i < 8; i++) {
        Frame f;
        uint8_t p = (uint8_t)i;
        check(arqCanSend(&tx) == 1, "窗口有空位");
        arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, 0);
    }
    check(tx.next_seq == 8, "发满 8 帧");
    check(arqCanSend(&tx) == 0, "窗口满，不能发");
    check(arqOutstanding(&tx) == 8, "8 帧未确认");
    check(arqOnAck(&tx, 4) == 4, "累积 ACK 确认 4 帧");
    check(tx.send_base == 4, "send_base=4");
    check(arqCanSend(&tx) == 1, "窗口恢复空位");
}

// flags 传递
static void test_flags(void)
{
    Arq tx;
    arqInit(&tx, 3, 8);
    Frame f;
    uint8_t p = 0;
    arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, FRAME_FLAG_END_BURST);
    check(f.flags == FRAME_FLAG_END_BURST, "flags 传递 END_BURST");
}

// ACK 帧构建：ack = expected_rx_seq（累积确认）
static void test_ack_frame(void)
{
    Arq rx;
    arqInit(&rx, 3, 8);
    rx.expected_rx_seq = 5;
    Frame ack;
    arqBuildAckFrame(&rx, &ack);
    check(ack.type == FRAME_TYPE_KEEPALIVE, "ACK 帧 type=KEEPALIVE");
    check(ack.ack == 5, "ACK=expected=5");
    check(ack.payload_len == 0, "ACK 空 payload");
}

// 接收端纯 GBN：严格按序，乱序/重复丢弃
static void test_rx_strict_order(void)
{
    Arq rx;
    arqInit(&rx, 3, 8);
    Frame f;
    memset(&f, 0, sizeof(f));
    f.type = FRAME_TYPE_DATA;
    f.seq = 0;
    check(arqRxProcess(&rx, &f) == 1, "seq=0 交付");
    f.seq = 1;
    check(arqRxProcess(&rx, &f) == 1, "seq=1 交付");
    f.seq = 3;
    check(arqRxProcess(&rx, &f) == 0, "乱序 seq=3 丢弃(纯GBN)");
    check(rx.expected_rx_seq == 2, "expected 仍=2");
    f.seq = 0;
    check(arqRxProcess(&rx, &f) == 0, "重复 seq=0 丢弃");
    f.seq = 2;
    check(arqRxProcess(&rx, &f) == 1, "seq=2 补齐交付");
    check(rx.expected_rx_seq == 3, "expected=3");
}

// 关键正确性：丢中间帧后 GBN 整窗口重发恢复（byte-perfect）
static void test_gbn_recover_from_gap(void)
{
    Arq tx, rx;
    arqInit(&tx, 3, 8);
    arqInit(&rx, 3, 8);

    Frame frames[4];
    uint8_t payloads[4] = {0x10, 0x11, 0x12, 0x13};
    int i;
    for (i = 0; i < 4; i++) {
        uint8_t flags = (i == 3) ? FRAME_FLAG_END_BURST : 0;
        arqBuildTxFrame(&tx, &frames[i], &payloads[i], 1, FRAME_TYPE_DATA, flags);
    }
    check(tx.send_base == 0 && tx.next_seq == 4, "burst 发 4 帧");

    // 信道：seq=0,1 送达，seq=2 丢失，seq=3 送达
    check(arqRxProcess(&rx, &frames[0]) == 1, "rx 交付 seq=0");
    check(arqRxProcess(&rx, &frames[1]) == 1, "rx 交付 seq=1");
    check(arqRxProcess(&rx, &frames[3]) == 0, "rx 丢弃乱序 seq=3");
    check(rx.expected_rx_seq == 2, "expected=2");

    // 接收端回累积 ACK=2
    Frame ack;
    arqBuildAckFrame(&rx, &ack);
    check(ack.ack == 2, "累积 ack=2");

    // 发送端处理 ACK=2：确认 seq=0,1
    check(arqOnAck(&tx, ack.ack) == 2, "确认 2 帧");
    check(tx.send_base == 2 && tx.next_seq == 4, "send_base=2, next_seq=4");

    // GBN 重发：复用缓存的 frames[2], frames[3]（seq 不变，不推进 next_seq）
    check(arqRxProcess(&rx, &frames[2]) == 1, "rx 交付重发 seq=2");
    check(arqRxProcess(&rx, &frames[3]) == 1, "rx 交付重发 seq=3");
    check(rx.expected_rx_seq == 4, "expected=4");

    // 回累积 ACK=4，全部确认
    arqBuildAckFrame(&rx, &ack);
    check(ack.ack == 4, "累积 ack=4");
    check(arqOnAck(&tx, ack.ack) == 2, "确认剩余 2 帧");
    check(tx.send_base == 4 && tx.next_seq == 4, "全部确认，无未确认帧");
}

// 超时：持续重发，不放弃（byte-perfect 不丢帧），dropped 记录超限事件
static void test_timeout_retry(void)
{
    Arq tx;
    arqInit(&tx, 3, 8);
    Frame f;
    uint8_t p = 0;
    arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, 0);
    check(arqOnTimeout(&tx) == 1, "重发窗口 1");
    check(arqOnTimeout(&tx) == 1, "重发窗口 2");
    check(arqOnTimeout(&tx) == 1, "重发窗口 3");
    check(arqOnTimeout(&tx) == 1, "超限仍重发(不放弃)");
    check(tx.send_base == 0 && tx.next_seq == 1, "窗口未清零(不丢帧)");
    check(tx.dropped == 1, "dropped 记录超限事件");
}

// seq 环绕（65535 → 0）
static void test_seq_wrap(void)
{
    Arq tx;
    arqInit(&tx, 3, 8);
    tx.send_base = 65534;
    tx.next_seq = 65534;
    Frame f;
    uint8_t p = 0;
    arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, 0);
    check(f.seq == 65534, "seq=65534");
    arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, 0);
    check(f.seq == 65535, "seq=65535");
    check(arqOnAck(&tx, 65535) == 1, "ack=65535 确认 1 帧");
    check(tx.send_base == 65535, "send_base=65535");
    arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, 0);
    check(f.seq == 0, "seq wrap 到 0");
    check(arqOnAck(&tx, 0) == 1, "ack=0 确认 seq=65535");
    check(tx.send_base == 0, "send_base wrap 到 0");
}

// 接收端 seq 环绕
static void test_rx_seq_wrap(void)
{
    Arq rx;
    arqInit(&rx, 3, 8);
    rx.expected_rx_seq = 65535;
    Frame f;
    memset(&f, 0, sizeof(f));
    f.type = FRAME_TYPE_DATA;
    f.seq = 65535;
    check(arqRxProcess(&rx, &f) == 1, "seq=65535 交付");
    check(rx.expected_rx_seq == 0, "expected wrap 到 0");
    f.seq = 0;
    check(arqRxProcess(&rx, &f) == 1, "seq=0 交付");
    f.seq = 65534;
    check(arqRxProcess(&rx, &f) == 0, "旧 seq=65534 丢弃");
}

// 双向 piggyback：A 的 DATA 帧携带对 B 的累积 ACK（ack = A.expected_rx_seq），B 据此确认自己的发送
static void test_bidirectional_piggyback(void)
{
    Arq a, b;
    arqInit(&a, 3, 8);
    arqInit(&b, 3, 8);

    Frame f;
    uint8_t p = 0xAA;

    // B 发 2 帧给 A（seq=0,1），A 按序收到，expected_rx_seq=2
    arqBuildTxFrame(&b, &f, &p, 1, FRAME_TYPE_DATA, 0);
    check(arqRxProcess(&a, &f) == 1, "A 收 b.seq=0");
    arqBuildTxFrame(&b, &f, &p, 1, FRAME_TYPE_DATA, 0);
    check(arqRxProcess(&a, &f) == 1, "A 收 b.seq=1");
    check(a.expected_rx_seq == 2, "A expected=2");

    // A 发 DATA 帧给 B，piggyback ack = a.expected_rx_seq = 2
    arqBuildTxFrame(&a, &f, &p, 1, FRAME_TYPE_DATA, 0);
    check(f.ack == 2, "A DATA 帧 piggyback ack=2");

    // B 收到 A 的 DATA 帧，用 piggyback ack 确认自己的 2 帧
    check(arqOnAck(&b, f.ack) == 2, "B 确认自己的 2 帧");
    check(b.send_base == 2, "B send_base=2");
}

// 接收端重启：rx 重新 arqInit 后 last_rx_epoch 归零，收到对端同 epoch 帧，检测 epoch 变化跳 expected 重新同步
static void test_epoch_rx_reset(void)
{
    Arq tx, rx;
    arqInit(&tx, 3, 8);
    arqInit(&rx, 3, 8);
    tx.epoch = 7;  // 对端会话 ID

    Frame f;
    uint8_t p = 0xAA;
    int i;

    // tx 发 seq=0,1,2,3,4（epoch=7）
    for (i = 0; i < 5; i++)
    {
        arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, 0);
    }
    // rx 只收到 seq=0,1,2（seq=3,4 在空中/丢失）
    for (i = 0; i < 3; i++)
    {
        uint8_t d = (uint8_t)i;
        Frame g;
        memset(&g, 0, sizeof(g));
        g.type = FRAME_TYPE_DATA;
        g.seq = (uint16_t)i;
        g.epoch = 7;
        g.payload_len = 1;
        check(arqRxProcess(&rx, &g) == 1, "rx 正常交付 seq");
    }
    check(rx.expected_rx_seq == 3, "rx expected=3");

    // 模拟 rx 重启：重新 arqInit（expected=0, last_rx_epoch=0）
    arqInit(&rx, 3, 8);

    // tx 重发 seq=3（epoch 仍 7）
    Frame g;
    memset(&g, 0, sizeof(g));
    g.type = FRAME_TYPE_DATA;
    g.seq = 3;
    g.epoch = 7;
    g.payload_len = 1;
    // 旧逻辑：seq=3 vs expected=0 -> 乱序丢弃。新逻辑：epoch 变化跳 expected=3 交付
    check(arqRxProcess(&rx, &g) == 1, "rx 重启后靠 epoch 跳 expected 交付 seq=3");
    check(rx.expected_rx_seq == 4, "rx expected=4");
}

// 发送端重启：tx 重新 arqInit 后 epoch 变化、seq 归零，rx 检测 epoch 变化跳 expected
static void test_epoch_tx_reset(void)
{
    Arq tx, rx;
    arqInit(&tx, 3, 8);
    arqInit(&rx, 3, 8);
    tx.epoch = 7;

    Frame f;
    uint8_t p = 0xAA;
    int i;

    for (i = 0; i < 5; i++)
    {
        arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, 0);
    }
    for (i = 0; i < 5; i++)
    {
        uint8_t d = (uint8_t)i;
        Frame g;
        memset(&g, 0, sizeof(g));
        g.type = FRAME_TYPE_DATA;
        g.seq = (uint16_t)i;
        g.epoch = 7;
        g.payload_len = 1;
        arqRxProcess(&rx, &g);
    }
    check(rx.expected_rx_seq == 5, "rx expected=5");

    // 模拟 tx 重启：epoch 变为 42，seq 归零
    arqInit(&tx, 3, 8);
    tx.epoch = 42;
    arqBuildTxFrame(&tx, &f, &p, 1, FRAME_TYPE_DATA, 0);
    check(f.seq == 0 && f.epoch == 42, "tx 重启后 seq=0 epoch=42");

    Frame g;
    memset(&g, 0, sizeof(g));
    g.type = FRAME_TYPE_DATA;
    g.seq = 0;
    g.epoch = 42;
    g.payload_len = 1;
    check(arqRxProcess(&rx, &g) == 1, "rx 检测 epoch 变化跳 expected 交付 seq=0");
    check(rx.expected_rx_seq == 1, "rx expected=1");
}

int main(void)
{
    test_basic_window();
    test_window_full();
    test_flags();
    test_ack_frame();
    test_rx_strict_order();
    test_gbn_recover_from_gap();
    test_timeout_retry();
    test_seq_wrap();
    test_rx_seq_wrap();
    test_bidirectional_piggyback();
    test_epoch_rx_reset();
    test_epoch_tx_reset();

    printf("\n%s\n", g_fail == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_fail == 0 ? 0 : 1;
}
