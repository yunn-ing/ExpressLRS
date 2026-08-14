// BAYCKRC-FLRC-DATALINK 配置存储实现（纯 C，无硬件依赖）

#include "radio_config.h"

static void cfgDefault(RadioConfig *c)
{
    c->mode = MODE_IDLE;
    c->role = ROLE_MASTER;
    c->freq_hz = CFG_DEFAULT_FREQ_HZ;
    c->profile = CFG_DEFAULT_PROFILE;
    c->power = CFG_DEFAULT_POWER;
    c->link_id = CFG_DEFAULT_LINK_ID;
}

void cfgInit(RadioConfigStore *s)
{
    cfgDefault(&s->current);
    cfgDefault(&s->saved);
}

void cfgReset(RadioConfigStore *s)
{
    cfgDefault(&s->current);
}

void cfgSave(RadioConfigStore *s)
{
    s->saved = s->current;
}

const char *cfgModeName(uint8_t mode)
{
    switch (mode)
    {
    case MODE_IDLE:  return "IDLE";
    case MODE_LINK:  return "LINK";
    case MODE_COMMAND: return "COMMAND";
    default:         return "UNKNOWN";
    }
}

const char *cfgRoleName(uint8_t role)
{
    switch (role)
    {
    case ROLE_MASTER: return "MASTER";
    case ROLE_SLAVE:  return "SLAVE";
    default:          return "UNKNOWN";
    }
}

const char *cfgProfileName(uint8_t profile)
{
    switch (profile)
    {
    case PROFILE_SAFE:   return "SAFE";
    case PROFILE_NORMAL: return "NORMAL";
    case PROFILE_FAST:   return "FAST";
    default:             return "UNKNOWN";
    }
}

int cfgSetMode(RadioConfigStore *s, uint8_t mode)
{
    if (mode != MODE_IDLE && mode != MODE_LINK)
        return 0;
    s->current.mode = mode;
    return 1;
}

int cfgSetRole(RadioConfigStore *s, uint8_t role)
{
    if (role != ROLE_MASTER && role != ROLE_SLAVE)
        return 0;
    s->current.role = role;
    return 1;
}

int cfgSetProfile(RadioConfigStore *s, uint8_t profile)
{
    if (profile != PROFILE_SAFE && profile != PROFILE_NORMAL && profile != PROFILE_FAST)
        return 0;
    s->current.profile = profile;
    return 1;
}

int cfgSetFreq(RadioConfigStore *s, uint32_t freq_hz)
{
    if (freq_hz < CFG_FREQ_MIN_HZ || freq_hz > CFG_FREQ_MAX_HZ)
        return 0;
    s->current.freq_hz = freq_hz;
    return 1;
}

int cfgSetPower(RadioConfigStore *s, uint8_t power)
{
    if (power > CFG_POWER_MAX)
        return 0;
    s->current.power = power;
    return 1;
}

int cfgSetLinkId(RadioConfigStore *s, uint8_t link_id)
{
    s->current.link_id = link_id;
    return 1;
}
