// RadioStats 单元测试（PC host 运行）
// 编译: gcc -o test_radio_stats test_radio_stats.c radio_stats.c

#include "radio_stats.h"
#include <stdio.h>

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

static void test_init(void)
{
    RadioStats s;
    statsInit(&s);
    check(s.tx_uart_bytes == 0, "init tx_uart_bytes=0");
    check(s.tx_rf_frames == 0, "init tx_rf_frames=0");
    check(s.crc_errors == 0, "init crc_errors=0");
    check(s.drops == 0, "init drops=0");
    check(s.tx_fifo_highwater == 0, "init tx_fifo_highwater=0");
    check(s.rssi_count == 0, "init rssi_count=0");
    check(s.resync_count == 0, "init resync_count=0");
}

static void test_rssi(void)
{
    RadioStats s;
    statsInit(&s);

    statsNoteRssi(&s, -40);
    check(s.last_rssi == -40 && s.min_rssi == -40 && s.max_rssi == -40,
          "首个样本 last=min=max=-40");

    statsNoteRssi(&s, -60);
    check(s.last_rssi == -60 && s.min_rssi == -60 && s.max_rssi == -40,
          "第二个样本更新 min=-60, max 保持 -40");

    statsNoteRssi(&s, -30);
    check(s.last_rssi == -30 && s.min_rssi == -60 && s.max_rssi == -30,
          "第三个样本更新 max=-30, min 保持 -60");

    check(s.rssi_count == 3, "rssi_count=3");
}

int main(void)
{
    test_init();
    test_rssi();

    printf("\n%s\n", g_fail == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_fail == 0 ? 0 : 1;
}
