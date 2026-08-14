// ARQ 单元测试（PC host 运行）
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

// 模拟一次完整的 Stop-and-Wait 传输（带确定性丢包），验证无重复、无丢失、有序
static void test_lossy_channel(void)
{
    Arq tx, rx;
    arqInit(&tx, 3);
    arqInit(&rx, 3);

    const int N = 50;
    uint8_t rx_payloads[N];
    int rx_count = 0;
    int tx_attempts = 0;
    int tx_retries = 0;

    // 确定性丢包：每第 3 次发送丢帧，每第 7 次回 ACK 丢（近似模拟 ~1/3 帧丢、~1/7 ACK 丢）
    int tx_attempt_no = 0;
    int ack_no = 0;

    for (int i = 0; i < N; i++)
    {
        uint8_t payload = (uint8_t)i;
        int acked = 0;

        for (int attempt = 0; attempt <= 3 && !acked; attempt++)
        {
            // 构建发送帧
            Frame frame;
            arqBuildTxFrame(&tx, &frame, &payload, 1, FRAME_TYPE_DATA);

            tx_attempts++;
            tx_attempt_no++;

            // 帧丢失？
            int frame_lost = (tx_attempt_no % 3 == 0);
            if (frame_lost)
            {
                // 超时重传
                tx_retries++;
                int can_retry = arqOnTimeout(&tx);
                check(can_retry == 1, "帧丢失后还有重试机会");
                continue;
            }

            // 接收端处理
            Frame rx_frame = frame;
            int deliver = arqRxProcess(&rx, &rx_frame);
            if (deliver)
            {
                rx_payloads[rx_count++] = rx_frame.payload[0];
            }

            // ACK 丢失？
            ack_no++;
            int ack_lost = (ack_no % 7 == 0);
            if (ack_lost)
            {
                tx_retries++;
                int can_retry = arqOnTimeout(&tx);
                check(can_retry == 1, "ACK丢失后还有重试机会");
                continue;
            }

            // 收到 ACK
            if (arqOnAck(&tx, rx.last_rx_ack))
            {
                acked = 1;
            }
        }
        check(acked, "payload 最终被确认");
    }

    // 验证：无丢失（rx_count == N），有序（rx_payloads[i] == i），无重复
    check(rx_count == N, "所有 payload 交付(无丢失)");
    int ordered = 1;
    for (int i = 0; i < rx_count; i++)
        if (rx_payloads[i] != (uint8_t)i) { ordered = 0; break; }
    check(ordered, "顺序正确(无重复/乱序)");
    printf("  (tx_attempts=%d, tx_retries=%d)\n", tx_attempts, tx_retries);
    check(tx_retries > 0, "发生了重传");
}

// 基本 ACK 推进
static void test_basic_ack(void)
{
    Arq tx;
    arqInit(&tx, 3);
    Frame f;
    uint8_t d = 0xAA;
    arqBuildTxFrame(&tx, &f, &d, 1, FRAME_TYPE_DATA);
    check(f.seq == 0, "初始 seq=0");
    check(arqOnAck(&tx, 0) == 1, "ack=0 确认当前帧");
    check(tx.tx_seq == 1, "推进到 seq=1");
    check(arqOnAck(&tx, 0) == 0, "旧 ack=0 忽略");
}

// 重复 DATA 检测
static void test_duplicate_data(void)
{
    Arq rx;
    arqInit(&rx, 3);
    Frame f;
    memset(&f, 0, sizeof(f));
    f.type = FRAME_TYPE_DATA;
    f.seq = 0;
    check(arqRxProcess(&rx, &f) == 1, "seq=0 交付");
    f.seq = 0;
    check(arqRxProcess(&rx, &f) == 0, "重复 seq=0 不交付");
    f.seq = 1;
    check(arqRxProcess(&rx, &f) == 1, "seq=1 交付");
}

// seq wrap（65535 → 0）
static void test_seq_wrap(void)
{
    Arq tx;
    arqInit(&tx, 3);
    tx.tx_seq = 65535;
    Frame f;
    uint8_t d = 0;
    arqBuildTxFrame(&tx, &f, &d, 1, FRAME_TYPE_DATA);
    check(f.seq == 65535, "seq=65535");
    check(arqOnAck(&tx, 65535) == 1, "ack=65535 确认");
    check(tx.tx_seq == 0, "wrap 到 seq=0");
}

// 超过最大重试：验证放弃时的副作用（推进 tx_seq、清零 retry_count、dropped 计数）
static void test_max_retry(void)
{
    Arq tx;
    arqInit(&tx, 3);
    check(arqOnTimeout(&tx) == 1, "重试1");
    check(arqOnTimeout(&tx) == 1, "重试2");
    check(arqOnTimeout(&tx) == 1, "重试3");
    check(arqOnTimeout(&tx) == 0, "超过最大重试(放弃)");
    check(tx.tx_seq == 1, "放弃后 tx_seq 推进到 1");
    check(tx.retry_count == 0, "放弃后 retry_count 清零");
    check(tx.dropped == 1, "放弃后 dropped=1");
}

// 接收端间隙处理：seq > expected 跳间隙交付
static void test_rx_gap_skip(void)
{
    Arq rx;
    arqInit(&rx, 3);
    Frame f;
    memset(&f, 0, sizeof(f));
    f.type = FRAME_TYPE_DATA;
    f.seq = 0;
    check(arqRxProcess(&rx, &f) == 1, "seq=0 交付");
    f.seq = 5;  // 间隙：seq 1~4 被发送端放弃
    check(arqRxProcess(&rx, &f) == 1, "seq=5 跳间隙交付");
    check(rx.expected_rx_seq == 6, "expected 跳到 6");
    check(rx.last_rx_ack == 5, "ack=5");
    f.seq = 6;
    check(arqRxProcess(&rx, &f) == 1, "seq=6 正常交付");
}

// 端到端：发送端放弃 seq=0 后，接收端跳间隙收到 seq=1
static void test_giveup_recovery(void)
{
    Arq tx, rx;
    arqInit(&tx, 3);
    arqInit(&rx, 3);

    uint8_t payload0 = 0x10;
    Frame f0;
    arqBuildTxFrame(&tx, &f0, &payload0, 1, FRAME_TYPE_DATA);
    check(f0.seq == 0, "首帧 seq=0");

    // seq=0 连续丢失，重试 3 次后放弃
    check(arqOnTimeout(&tx) == 1, "丢帧 重试1");
    check(arqOnTimeout(&tx) == 1, "丢帧 重试2");
    check(arqOnTimeout(&tx) == 1, "丢帧 重试3");
    check(arqOnTimeout(&tx) == 0, "丢帧 放弃");
    check(tx.tx_seq == 1, "放弃后 tx_seq=1");

    // 下一帧 seq=1，新 payload
    uint8_t payload1 = 0x11;
    Frame f1;
    arqBuildTxFrame(&tx, &f1, &payload1, 1, FRAME_TYPE_DATA);
    check(f1.seq == 1, "新帧 seq=1");

    // 接收端还在 expected=0（seq=0 从未交付），收到 seq=1 应跳间隙交付
    int deliver = arqRxProcess(&rx, &f1);
    check(deliver == 1, "接收端跳间隙交付 seq=1");
    check(rx.expected_rx_seq == 2, "接收端 expected=2");
    check(f1.payload[0] == 0x11, "交付的是新 payload");
}

// 接收端 seq 环绕安全比较
static void test_rx_seq_wrap(void)
{
    Arq rx;
    arqInit(&rx, 3);
    rx.expected_rx_seq = 65535;
    Frame f;
    memset(&f, 0, sizeof(f));
    f.type = FRAME_TYPE_DATA;
    f.seq = 65535;
    check(arqRxProcess(&rx, &f) == 1, "seq=65535 交付");
    check(rx.expected_rx_seq == 0, "expected wrap 到 0");
    f.seq = 0;
    check(arqRxProcess(&rx, &f) == 1, "seq=0 交付");
    f.seq = 65534;  // 旧帧（wrap 前已交付过）
    check(arqRxProcess(&rx, &f) == 0, "旧 seq=65534 不交付");
}

int main(void)
{
    test_basic_ack();
    test_duplicate_data();
    test_seq_wrap();
    test_max_retry();
    test_rx_gap_skip();
    test_giveup_recovery();
    test_rx_seq_wrap();
    test_lossy_channel();

    printf("\n%s\n", g_fail == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_fail == 0 ? 0 : 1;
}
