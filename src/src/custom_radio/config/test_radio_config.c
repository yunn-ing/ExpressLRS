// RadioConfig 单元测试（PC host 运行）
// 编译: gcc -o test_radio_config test_radio_config.c radio_config.c

#include "radio_config.h"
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

static void test_defaults(void)
{
    RadioConfigStore s;
    cfgInit(&s);
    check(s.current.mode == MODE_IDLE, "默认 mode=IDLE");
    check(s.current.role == ROLE_MASTER, "默认 role=MASTER");
    check(s.current.freq_hz == 2440000000UL, "默认 freq=2440MHz");
    check(s.current.profile == PROFILE_SAFE, "默认 profile=SAFE");
    check(s.current.power == 0, "默认 power=0");
    check(s.current.link_id == 0, "默认 link_id=0");
    check(s.saved.mode == MODE_IDLE, "saved 同步默认值");
}

static void test_setters(void)
{
    RadioConfigStore s;
    cfgInit(&s);

    check(cfgSetMode(&s, MODE_LINK) == 1, "设 mode=LINK 成功");
    check(s.current.mode == MODE_LINK, "  mode=LINK");
    check(cfgSetMode(&s, MODE_COMMAND) == 0, "设 mode=COMMAND 拒绝(运行时态)");
    check(cfgSetMode(&s, 99) == 0, "非法 mode=99 拒绝");

    check(cfgSetRole(&s, ROLE_SLAVE) == 1, "设 role=SLAVE 成功");
    check(s.current.role == ROLE_SLAVE, "  role=SLAVE");
    check(cfgSetRole(&s, 7) == 0, "非法 role=7 拒绝");

    check(cfgSetProfile(&s, PROFILE_FAST) == 1, "设 profile=FAST 成功");
    check(cfgSetProfile(&s, 9) == 0, "非法 profile=9 拒绝");

    check(cfgSetFreq(&s, 2445000000UL) == 1, "设 freq=2445MHz 成功");
    check(s.current.freq_hz == 2445000000UL, "  freq 已更新");
    check(cfgSetFreq(&s, 2300000000UL) == 0, "freq=2300MHz 越界拒绝");
    check(cfgSetFreq(&s, 2600000000UL) == 0, "freq=2600MHz 越界拒绝");
    check(s.current.freq_hz == 2445000000UL, "  越界后 freq 不变");

    check(cfgSetPower(&s, 15) == 1, "设 power=15 成功");
    check(cfgSetPower(&s, 16) == 0, "power=16 越界拒绝");

    check(cfgSetLinkId(&s, 255) == 1, "设 link_id=255 成功");
    check(s.current.link_id == 255, "  link_id=255");
}

static void test_save_reset(void)
{
    RadioConfigStore s;
    cfgInit(&s);
    cfgSetMode(&s, MODE_LINK);
    cfgSetFreq(&s, 2450000000UL);
    cfgSave(&s);
    check(s.saved.mode == MODE_LINK, "save 后 saved.mode=LINK");
    check(s.saved.freq_hz == 2450000000UL, "save 后 saved.freq=2450MHz");

    cfgReset(&s);
    check(s.current.mode == MODE_IDLE, "reset 后 current.mode=IDLE");
    check(s.current.freq_hz == 2440000000UL, "reset 后 current.freq=默认");
    check(s.saved.mode == MODE_LINK, "reset 不改 saved(仍 LINK)");
}

static void test_name_mapping(void)
{
    check(strcmp(cfgModeName(MODE_IDLE), "IDLE") == 0, "mode IDLE 名字");
    check(strcmp(cfgModeName(MODE_LINK), "LINK") == 0, "mode LINK 名字");
    check(strcmp(cfgRoleName(ROLE_MASTER), "MASTER") == 0, "role MASTER 名字");
    check(strcmp(cfgRoleName(ROLE_SLAVE), "SLAVE") == 0, "role SLAVE 名字");
    check(strcmp(cfgProfileName(PROFILE_NORMAL), "NORMAL") == 0, "profile NORMAL 名字");
    check(strcmp(cfgModeName(0xFF), "UNKNOWN") == 0, "未知 mode=UNKNOWN");
}

int main(void)
{
    test_defaults();
    test_setters();
    test_save_reset();
    test_name_mapping();

    printf("\n%s\n", g_fail == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return g_fail == 0 ? 0 : 1;
}
