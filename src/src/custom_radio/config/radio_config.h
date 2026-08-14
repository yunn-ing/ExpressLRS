#pragma once
// BAYCKRC-FLRC-DATALINK 配置存储（纯软件模块，无硬件依赖）
// Agent 6 版本：内存 stub（AT+SAVE 只复制到 RAM，EEPROM 持久化留待后续）

#include <stdint.h>

// 运行模式（MODE_COMMAND 是运行时态，不持久化）
#define MODE_IDLE    0
#define MODE_COMMAND 1
#define MODE_LINK    2

// 设备角色
#define ROLE_MASTER  0
#define ROLE_SLAVE   1

// RF profile
#define PROFILE_SAFE   0
#define PROFILE_NORMAL 1
#define PROFILE_FAST   2

// 默认值
#define CFG_DEFAULT_FREQ_HZ   2440000000UL
#define CFG_DEFAULT_PROFILE   PROFILE_SAFE
#define CFG_DEFAULT_POWER     0
#define CFG_DEFAULT_LINK_ID   0

#define CFG_FREQ_MIN_HZ       2400000000UL
#define CFG_FREQ_MAX_HZ       2500000000UL
#define CFG_POWER_MAX         15

typedef struct
{
    uint8_t  mode;       // MODE_IDLE / MODE_LINK
    uint8_t  role;       // ROLE_MASTER / ROLE_SLAVE
    uint32_t freq_hz;
    uint8_t  profile;    // PROFILE_SAFE / NORMAL / FAST
    uint8_t  power;      // 0..15
    uint8_t  link_id;    // 0..255（与 Frame.link_id 一致）
} RadioConfig;

typedef struct
{
    RadioConfig current;
    RadioConfig saved;
} RadioConfigStore;

#ifdef __cplusplus
extern "C" {
#endif

void cfgInit(RadioConfigStore *s);   // current=saved=默认值
void cfgReset(RadioConfigStore *s);  // current=默认值
void cfgSave(RadioConfigStore *s);   // saved=current（内存 stub）

const char *cfgModeName(uint8_t mode);
const char *cfgRoleName(uint8_t role);
const char *cfgProfileName(uint8_t profile);

// setter 返回 1=成功 0=非法值
int cfgSetMode(RadioConfigStore *s, uint8_t mode);
int cfgSetRole(RadioConfigStore *s, uint8_t role);
int cfgSetProfile(RadioConfigStore *s, uint8_t profile);
int cfgSetFreq(RadioConfigStore *s, uint32_t freq_hz);
int cfgSetPower(RadioConfigStore *s, uint8_t power);
int cfgSetLinkId(RadioConfigStore *s, uint8_t link_id);

#ifdef __cplusplus
}
#endif
