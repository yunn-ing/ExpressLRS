// BAYCKRC-FLRC-DATALINK
// Agent 2：FLRC PHY 单方向测试
// 板 A = TX 角色（每 100ms 发 16 字节），板 B = RX 角色（永久接收）

#include <Arduino.h>
#include "board/bayckrc_board.h"
#include "SX1280Driver.h"

SX1280Driver Radio;

// FLRC 配置（保守 profile：650 kbps, CR 1/2, BT 1.0）
#define RF_FREQ_HZ      2440000000UL
#define RF_PAYLOAD_LEN  16
#define RF_SYNC_WORD    0x12345678UL
#define RF_CRC_SEED     0x1234

static volatile bool rfDone = false;

static ICACHE_RAM_ATTR bool onRxDone(uint8_t status)
{
    (void)status;
    rfDone = true;
    return true;
}

static ICACHE_RAM_ATTR void onTxDone()
{
    rfDone = true;
}

static void configFlrc()
{
    Radio.Config(
        SX1280_FLRC_BR_0_650_BW_0_6,   // bw = 650 kbps
        SX1280_FLRC_BT_1,              // sf/BT = Gaussian filter 1.0
        SX1280_FLRC_CR_1_2,            // cr = 1/2
        (uint32_t)((double)RF_FREQ_HZ / FREQ_STEP),  // 频率寄存器值
        32,                            // 前导码
        false,                         // 不反转 IQ
        RF_PAYLOAD_LEN,                // payload 长度
        0xFFFF,                        // RX 超时（0xFFFF = 连续）
        RF_SYNC_WORD,                  // 同步字
        RF_CRC_SEED,                   // CRC 种子
        1                              // FLRC 模式
    );
}

#ifdef RADIO_ROLE_TX

static uint16_t txSeq = 0;

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("BFR BOOT TX");
    pinMode(PIN_LED, OUTPUT);

    bool ok = Radio.Begin(2400000000UL, 2500000000UL);
    Serial.print("RADIO=");
    Serial.println(ok ? "OK" : "FAIL");
    if (!ok) return;

    configFlrc();
    Radio.TXdoneCallback = onTxDone;
    Serial.println("TX_READY");
}

void loop()
{
    static uint8_t buf[RF_PAYLOAD_LEN];
    buf[0] = 0xBA;
    buf[1] = 0xBE;
    buf[2] = (uint8_t)(txSeq >> 8);
    buf[3] = (uint8_t)(txSeq & 0xFF);
    for (int i = 4; i < RF_PAYLOAD_LEN; i++)
        buf[i] = (uint8_t)(i - 4);

    rfDone = false;
    Radio.TXnb(buf, RF_PAYLOAD_LEN, SX12XX_Radio_1);
    uint32_t t0 = millis();
    while (!rfDone && (millis() - t0 < 50))
        yield();

    Serial.print("TX seq=");
    Serial.println(txSeq);
    txSeq++;

    digitalWrite(PIN_LED, !digitalRead(PIN_LED));
    delay(100);
}

#else // RADIO_ROLE_RX

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("BFR BOOT RX");
    pinMode(PIN_LED, OUTPUT);

    bool ok = Radio.Begin(2400000000UL, 2500000000UL);
    Serial.print("RADIO=");
    Serial.println(ok ? "OK" : "FAIL");
    if (!ok) return;

    configFlrc();
    Radio.RXdoneCallback = onRxDone;
    Radio.RXnb(SX1280_MODE_RX_CONT, 0xFFFF);
    Serial.println("RX_READY");
}

void loop()
{
    if (rfDone)
    {
        rfDone = false;
        Radio.GetLastPacketStats();
        uint16_t seq = ((uint16_t)Radio.RXdataBuffer[2] << 8) | Radio.RXdataBuffer[3];
        int8_t rssi = Radio.LastPacketRSSI;

        Serial.print("RX seq=");
        Serial.print(seq);
        Serial.print(" RSSI=");
        Serial.println(rssi);

        digitalWrite(PIN_LED, !digitalRead(PIN_LED));
        // 连续 RX 模式，无需重启接收
    }
    delay(1);
}

#endif
