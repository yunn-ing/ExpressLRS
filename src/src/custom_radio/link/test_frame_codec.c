// Frame 编解码器单元测试（PC host 运行）
// 编译: gcc -o test_frame_codec test_frame_codec.c frame_codec.c

#include "frame_codec.h"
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

static void test_roundtrip(const char *name, uint16_t seq, uint16_t ack, const uint8_t *payload, uint8_t payload_len)
{
    uint8_t buf[FRAME_TOTAL_LEN];
    Frame f, g;
    memset(&f, 0, sizeof(f));
    f.type = FRAME_TYPE_DATA;
    f.link_id = 0xAB;
    f.epoch = 0x12;
    f.seq = seq;
    f.ack = ack;
    f.payload_len = payload_len;
    if (payload_len > 0)
        memcpy(f.payload, payload, payload_len);

    frameEncode(buf, &f);

    int r = frameDecode(buf, &g);
    check(r == FRAME_DECODE_OK, name);
    if (r != FRAME_DECODE_OK) return;

    check(g.type == f.type, "  type");
    check(g.link_id == f.link_id, "  link_id");
    check(g.epoch == f.epoch, "  epoch");
    check(g.seq == seq, "  seq");
    check(g.ack == ack, "  ack");
    check(g.payload_len == payload_len, "  payload_len");
    if (payload_len > 0)
        check(memcmp(g.payload, payload, payload_len) == 0, "  payload content");
}

static void test_flags_roundtrip(void)
{
    uint8_t buf[FRAME_TOTAL_LEN];
    Frame f, g;
    memset(&f, 0, sizeof(f));
    f.type = FRAME_TYPE_DATA;
    f.seq = 7;
    f.ack = 3;
    f.flags = FRAME_FLAG_END_BURST;
    f.payload_len = 0;
    frameEncode(buf, &f);

    int r = frameDecode(buf, &g);
    check(r == FRAME_DECODE_OK, "flags round-trip");
    check(g.flags == FRAME_FLAG_END_BURST, "  END_BURST 标志保留");

    // flags=0 正常解码
    memset(&f, 0, sizeof(f));
    f.type = FRAME_TYPE_KEEPALIVE;
    f.seq = 0;
    f.ack = 9;
    f.flags = 0;
    frameEncode(buf, &f);
    r = frameDecode(buf, &g);
    check(r == FRAME_DECODE_OK && g.flags == 0, "  flags=0 保留");
}

int main(void)
{
    uint8_t payload48[48];
    uint8_t payload1[1] = {0xAA};
    int i;

    // payload=0
    test_roundtrip("payload=0", 100, 200, NULL, 0);

    // payload=1
    test_roundtrip("payload=1", 101, 201, payload1, 1);

    // payload=48
    for (i = 0; i < 48; i++) payload48[i] = (uint8_t)i;
    test_roundtrip("payload=48", 102, 202, payload48, 48);

    // flags round-trip
    test_flags_roundtrip();

    // seq wrap: 65535
    test_roundtrip("seq=65535", 65535, 0, NULL, 0);
    // seq wrap: 0
    test_roundtrip("seq=0", 0, 65535, NULL, 0);

    // 非法 payload 长度 49
    {
        uint8_t buf[FRAME_TOTAL_LEN];
        Frame f;
        memset(&f, 0, sizeof(f));
        f.type = FRAME_TYPE_DATA;
        f.payload_len = 49;  // 非法
        frameEncode(buf, &f);  // encode 会截断到 48
        int r = frameDecode(buf, &f);
        check(r == FRAME_DECODE_OK, "payload 超长被截断为48");
    }
    // 手工构造 payload_len=49 的非法帧
    {
        uint8_t buf[FRAME_TOTAL_LEN];
        Frame f;
        memset(buf, 0, sizeof(buf));
        buf[0] = FRAME_MAGIC_0;
        buf[1] = FRAME_MAGIC_1;
        buf[2] = FRAME_VERSION;
        buf[10] = 49;  // 非法
        int r = frameDecode(buf, &f);
        check(r == FRAME_DECODE_ERR_PAYLOAD, "非法payload=49 解码报错");
    }

    // 错误 magic
    {
        uint8_t buf[FRAME_TOTAL_LEN];
        Frame f;
        memset(buf, 0, sizeof(buf));
        buf[0] = 0x00;  // 错误 magic
        buf[1] = 0x00;
        int r = frameDecode(buf, &f);
        check(r == FRAME_DECODE_ERR_MAGIC, "错误magic 解码报错");
    }

    // 错误 version
    {
        uint8_t buf[FRAME_TOTAL_LEN];
        Frame f;
        memset(buf, 0, sizeof(buf));
        buf[0] = FRAME_MAGIC_0;
        buf[1] = FRAME_MAGIC_1;
        buf[2] = 0xFF;  // 错误 version
        int r = frameDecode(buf, &f);
        check(r == FRAME_DECODE_ERR_VERSION, "错误version 解码报错");
    }

    // 随机 60B（合法头 + 随机 payload）
    {
        uint8_t buf[FRAME_TOTAL_LEN];
        Frame f, g;
        memset(&f, 0, sizeof(f));
        f.type = FRAME_TYPE_SYNC;
        f.link_id = 0x5A;
        f.epoch = 0xA5;
        f.seq = 0x1234;
        f.ack = 0x5678;
        f.payload_len = 48;
        for (i = 0; i < 48; i++) f.payload[i] = (uint8_t)(i * 7 + 13);
        frameEncode(buf, &f);
        int r = frameDecode(buf, &g);
        check(r == FRAME_DECODE_OK, "随机60B round-trip");
        check(g.seq == 0x1234 && g.ack == 0x5678, "  随机 seq/ack");
        check(memcmp(g.payload, f.payload, 48) == 0, "  随机 payload");
    }

    // 全 00
    {
        uint8_t buf[FRAME_TOTAL_LEN];
        Frame f;
        memset(buf, 0x00, sizeof(buf));
        int r = frameDecode(buf, &f);
        check(r == FRAME_DECODE_ERR_MAGIC, "全00 解码报错(magic)");
    }

    // 全 FF
    {
        uint8_t buf[FRAME_TOTAL_LEN];
        Frame f;
        memset(buf, 0xFF, sizeof(buf));
        int r = frameDecode(buf, &f);
        check(r == FRAME_DECODE_ERR_MAGIC, "全FF 解码报错(magic)");
    }

    printf("\n%s\n", g_fail == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_fail == 0 ? 0 : 1;
}
