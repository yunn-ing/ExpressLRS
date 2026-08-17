#pragma once
// Radio PHY 抽象接口
// 目的：把上层(TDD / APP / UART / Frame / ARQ)与具体射频后端隔离。
//   2.4G  -> phy_sx1281_flrc (SX1281 + FLRC)
//   915M  -> phy_sx1276_<PHY 待定> (SX1276；PHY 由源码审计确定，暂 OPEN，禁止预设 GFSK)
// 上层只依赖本接口，不直接碰具体射频驱动(SX1280Driver / SX127xDriver)。

#include <stdint.h>
#include <stdbool.h>

// RX 完成时的状态标志(后端把具体芯片的 IRQ 状态翻译成这些通用标志)
#define PHY_RX_OK              0
#define PHY_RX_CRC_FAIL        (1 << 0)
#define PHY_RX_SYNCWORD_ERROR  (1 << 1)

// 回调
// TX 完成(异步发送结束后由射频中断触发)
typedef void (*PhyTxDoneCb)(void);
// RX 完成(status = PHY_RX_* 标志)；返回 true 表示该帧已被上层处理(丢弃坏帧等)
typedef bool (*PhyRxDoneCb)(uint8_t status);

typedef struct RadioPhy
{
    // 初始化射频(频率范围用于校准/合法性检查)。返回 true 成功。
    bool (*init)(uint32_t freqMinHz, uint32_t freqMaxHz);

    // 注册回调(由上层提供；射频中断里调用)
    void (*setTxDoneCb)(PhyTxDoneCb cb);
    void (*setRxDoneCb)(PhyRxDoneCb cb);

    // 异步发送一帧(完成后回调 txDoneCb)
    void (*tx)(uint8_t *data, uint8_t len);

    // 进入连续接收(收到完整帧后回调 rxDoneCb)
    void (*startRx)(void);

    // 取最近一帧 RSSI(在 rxDoneCb 之后有效；内部会先刷新统计)
    int16_t (*getLastRssi)(void);

    // 取 RX 数据缓冲(长度固定为帧长，见后端定义)
    const uint8_t *(*getRxBuffer)(void);
} RadioPhy;
