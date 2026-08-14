// ByteFifo 单元测试（PC host 运行）
// 编译: gcc -o test_byte_fifo test_byte_fifo.c byte_fifo.c

#include "byte_fifo.h"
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

static void test_basic_push_pop(void)
{
    ByteFifo f;
    uint8_t b;
    bfifoInit(&f);
    check(bfifoCount(&f) == 0, "初始 count=0");
    check(bfifoSpace(&f) == BFR_FIFO_SIZE, "初始 space=1024");
    check(bfifoPop(&f, &b) == 0, "空 FIFO pop 返回 0");

    check(bfifoPush(&f, 0xAA) == 1, "push 成功");
    check(bfifoCount(&f) == 1, "count=1");
    check(bfifoPop(&f, &b) == 1 && b == 0xAA, "pop 取出 0xAA");
    check(bfifoCount(&f) == 0, "pop 后 count=0");
}

static void test_pushN_popN(void)
{
    ByteFifo f;
    bfifoInit(&f);
    uint8_t in[8] = {0, 1, 2, 3, 4, 5, 6, 7};
    check(bfifoPushN(&f, in, 8) == 8, "pushN 写入 8 字节");
    check(bfifoCount(&f) == 8, "count=8");

    uint8_t out[8] = {0};
    check(bfifoPopN(&f, out, 3) == 3, "popN 读出 3 字节");
    check(out[0] == 0 && out[1] == 1 && out[2] == 2, "  前 3 字节正确");

    check(bfifoPopN(&f, out, 10) == 5, "popN 请求多于剩余，只返回 5");
    check(out[0] == 3 && out[4] == 7, "  剩余 5 字节顺序正确");
    check(bfifoCount(&f) == 0, "全部读完 count=0");
}

static void test_full_and_overflow(void)
{
    ByteFifo f;
    bfifoInit(&f);
    uint8_t one = 0x5A;
    int all_ok = 1;
    for (int i = 0; i < BFR_FIFO_SIZE; i++)
        if (bfifoPush(&f, (uint8_t)i) != 1) { all_ok = 0; break; }
    check(all_ok, "填满 FIFO(1024 次 push 全部成功)");
    check(bfifoCount(&f) == BFR_FIFO_SIZE, "count=1024");
    check(bfifoSpace(&f) == 0, "space=0");
    check(bfifoPush(&f, 0xFF) == 0, "满时 push 返回 0");
    check(bfifoPushN(&f, &one, 5) == 0, "满时 pushN 返回 0");
}

static void test_wraparound_order(void)
{
    ByteFifo f;
    bfifoInit(&f);
    // 写入 1500 字节，但只保留最后 1024 字节（前 476 被覆盖丢弃）。
    // 采用「先填满再边读边写」验证环形绕回顺序：
    uint8_t seed[BFR_FIFO_SIZE];
    for (int i = 0; i < BFR_FIFO_SIZE; i++) seed[i] = (uint8_t)i;
    check(bfifoPushN(&f, seed, BFR_FIFO_SIZE) == BFR_FIFO_SIZE, "填满 1024");

    // 读出 512，再写 512 个新字节（值 100..611）
    uint8_t dump[512];
    check(bfifoPopN(&f, dump, 512) == 512, "先读出 512");
    int push_ok = 1;
    for (int i = 0; i < 512; i++)
        if (bfifoPush(&f, (uint8_t)(100 + i)) != 1) { push_ok = 0; break; }
    check(push_ok, "再写 512 全部成功");

    // 此时应依次读出 512..1023 与 100..611（共 1024）
    int ok = 1;
    for (int i = 0; i < 512; i++) {
        uint8_t b; bfifoPop(&f, &b);
        if (b != (uint8_t)(512 + i)) { ok = 0; break; }
    }
    for (int i = 0; i < 512; i++) {
        uint8_t b; bfifoPop(&f, &b);
        if (b != (uint8_t)(100 + i)) { ok = 0; break; }
    }
    check(ok, "绕回后顺序正确(512..1023 再 100..611)");
    check(bfifoCount(&f) == 0, "读完 count=0");
}

static void test_clear(void)
{
    ByteFifo f;
    bfifoInit(&f);
    uint8_t x;
    bfifoPush(&f, 1); bfifoPush(&f, 2); bfifoPush(&f, 3);
    bfifoClear(&f);
    check(bfifoCount(&f) == 0, "clear 后 count=0");
    check(bfifoPop(&f, &x) == 0, "clear 后 pop 返回 0");
    check(bfifoPush(&f, 9) == 1, "clear 后仍可 push");
}

int main(void)
{
    test_basic_push_pop();
    test_pushN_popN();
    test_full_and_overflow();
    test_wraparound_order();
    test_clear();

    printf("\n%s\n", g_fail == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_fail == 0 ? 0 : 1;
}
