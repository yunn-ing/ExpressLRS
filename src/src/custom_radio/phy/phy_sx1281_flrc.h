#pragma once
// SX1281 + FLRC 后端(2.4GHz, 650kbps)
// 实现 RadioPhy 接口，封装 SX1280Driver + FLRC 参数。

#include "radio_phy.h"

extern const RadioPhy phySx1281Flrc;
