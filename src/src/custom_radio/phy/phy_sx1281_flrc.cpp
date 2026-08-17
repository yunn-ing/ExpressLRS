// SX1281 + FLRC 后端实现(2.4GHz)
// 所有 SX1280/FLRC 相关的寄存器、参数、驱动调用都收敛在本文件。
// 上层(main.cpp 的 TDD)只通过 RadioPhy 接口调用，不感知 SX1280。

#include "phy_sx1281_flrc.h"
#include "SX1280Driver.h"

// ---- FLRC 配置(保守 profile:650kbps, CR 1/2, BT 1.0) ----
#define PHY_FREQ_HZ      2440000000UL   // 中心频率(2.44GHz)
#define PHY_PAYLOAD_LEN  60             // 必须等于 frame_codec.h 的 FRAME_TOTAL_LEN
#define PHY_SYNC_WORD    0x12345678UL
#define PHY_CRC_SEED     0x1234

static SX1280Driver sRadio;

static PhyTxDoneCb sTxDoneCb = NULL;
static PhyRxDoneCb sRxDoneCb = NULL;

// ---- SX1280 驱动回调(由射频中断触发)，翻译后转发给上层 ----
static ICACHE_RAM_ATTR void isrTxDone(void)
{
    if (sTxDoneCb)
        sTxDoneCb();
}

static ICACHE_RAM_ATTR bool isrRxDone(uint8_t status)
{
    uint8_t phyStatus = PHY_RX_OK;
    if (status & SX12xxDriverCommon::SX12XX_RX_CRC_FAIL)
        phyStatus |= PHY_RX_CRC_FAIL;
    if (status & SX12xxDriverCommon::SX12XX_RX_SYNCWORD_ERROR)
        phyStatus |= PHY_RX_SYNCWORD_ERROR;

    if (sRxDoneCb)
        return sRxDoneCb(phyStatus);
    return true;  // 无上层回调时丢弃该帧
}

// ---- RadioPhy 接口实现 ----
static bool phyInit(uint32_t freqMinHz, uint32_t freqMaxHz)
{
    if (!sRadio.Begin(freqMinHz, freqMaxHz))
        return false;

    sRadio.Config(
        SX1280_FLRC_BR_0_650_BW_0_6,   // bw = 650 kbps
        SX1280_FLRC_BT_1,              // Gaussian filter BT = 1.0
        SX1280_FLRC_CR_1_2,            // cr = 1/2
        (uint32_t)((double)PHY_FREQ_HZ / FREQ_STEP),  // 频率寄存器值
        32,                            // 前导码
        false,                         // 不反转 IQ
        PHY_PAYLOAD_LEN,               // payload 长度
        0xFFFF,                        // RX 超时(0xFFFF = 连续)
        PHY_SYNC_WORD,                 // 同步字
        PHY_CRC_SEED,                  // CRC 种子
        1                              // FLRC 模式
    );
    return true;
}

static void phySetTxDoneCb(PhyTxDoneCb cb)
{
    sTxDoneCb = cb;
    sRadio.TXdoneCallback = isrTxDone;
}

static void phySetRxDoneCb(PhyRxDoneCb cb)
{
    sRxDoneCb = cb;
    sRadio.RXdoneCallback = isrRxDone;
}

static void phyTx(uint8_t *data, uint8_t len)
{
    sRadio.TXnb(data, len, SX12XX_Radio_1);
}

static void phyStartRx(void)
{
    sRadio.RXnb(SX1280_MODE_RX_CONT, 0xFFFF);
}

static int16_t phyGetLastRssi(void)
{
    sRadio.GetLastPacketStats();
    return (int16_t)sRadio.LastPacketRSSI;
}

static const uint8_t *phyGetRxBuffer(void)
{
    return sRadio.RXdataBuffer;
}

const RadioPhy phySx1281Flrc = {
    phyInit,
    phySetTxDoneCb,
    phySetRxDoneCb,
    phyTx,
    phyStartRx,
    phyGetLastRssi,
    phyGetRxBuffer,
};
