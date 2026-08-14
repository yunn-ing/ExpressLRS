// BAYCKRC-FLRC-DATALINK
// 角色：TX(单向发) / RX(单向收) / MASTER(Ping-Pong 主) / SLAVE(Ping-Pong 从)

#include <Arduino.h>
#include "board/bayckrc_board.h"
#include "SX1280Driver.h"

SX1280Driver Radio;

// FLRC 配置（保守 profile：650 kbps, CR 1/2, BT 1.0）
#define RF_FREQ_HZ      2440000000UL
#define RF_PAYLOAD_LEN  16
#define RF_SYNC_WORD    0x12345678UL
#define RF_CRC_SEED     0x1234

static volatile bool txDone = false;
static volatile bool rxDone = false;

static ICACHE_RAM_ATTR bool onRxDone(uint8_t status)
{
    (void)status;
    rxDone = true;
    return true;
}

static ICACHE_RAM_ATTR void onTxDone()
{
    txDone = true;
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

static void fillBuf(uint8_t *buf, uint16_t seq)
{
    buf[0] = 0xBA;
    buf[1] = 0xBE;
    buf[2] = (uint8_t)(seq >> 8);
    buf[3] = (uint8_t)(seq & 0xFF);
    for (int i = 4; i < RF_PAYLOAD_LEN; i++)
        buf[i] = (uint8_t)(i - 4);
}

static uint16_t readSeq()
{
    return ((uint16_t)Radio.RXdataBuffer[2] << 8) | Radio.RXdataBuffer[3];
}

static void waitTxDone()
{
    uint32_t t0 = millis();
    while (!txDone && (millis() - t0 < 50))
        yield();
}

// ===================== 单向 TX =====================
#ifdef RADIO_ROLE_TX

static uint16_t txSeq = 0;

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("BFR BOOT TX");
    pinMode(PIN_LED, OUTPUT);

    if (!Radio.Begin(2400000000UL, 2500000000UL)) { Serial.println("RADIO=FAIL"); return; }
    Serial.println("RADIO=OK");
    configFlrc();
    Radio.TXdoneCallback = onTxDone;
    Serial.println("TX_READY");
}

void loop()
{
    uint8_t buf[RF_PAYLOAD_LEN];
    fillBuf(buf, txSeq);

    txDone = false;
    Radio.TXnb(buf, RF_PAYLOAD_LEN, SX12XX_Radio_1);
    waitTxDone();

    Serial.print("TX seq=");
    Serial.println(txSeq);
    txSeq++;

    digitalWrite(PIN_LED, !digitalRead(PIN_LED));
    delay(100);
}

// ===================== 单向 RX =====================
#elif defined(RADIO_ROLE_RX)

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("BFR BOOT RX");
    pinMode(PIN_LED, OUTPUT);

    if (!Radio.Begin(2400000000UL, 2500000000UL)) { Serial.println("RADIO=FAIL"); return; }
    Serial.println("RADIO=OK");
    configFlrc();
    Radio.RXdoneCallback = onRxDone;
    Radio.RXnb(SX1280_MODE_RX_CONT, 0xFFFF);
    Serial.println("RX_READY");
}

void loop()
{
    if (rxDone)
    {
        rxDone = false;
        Radio.GetLastPacketStats();
        Serial.print("RX seq=");
        Serial.print(readSeq());
        Serial.print(" RSSI=");
        Serial.println(Radio.LastPacketRSSI);
        digitalWrite(PIN_LED, !digitalRead(PIN_LED));
    }
    delay(1);
}

// ===================== Ping-Pong MASTER =====================
#elif defined(RADIO_ROLE_MASTER)

static uint16_t mSeq = 0;

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("BFR BOOT MASTER");
    pinMode(PIN_LED, OUTPUT);

    if (!Radio.Begin(2400000000UL, 2500000000UL)) { Serial.println("RADIO=FAIL"); return; }
    Serial.println("RADIO=OK");
    configFlrc();
    Radio.TXdoneCallback = onTxDone;
    Radio.RXdoneCallback = onRxDone;
    Serial.println("MASTER_READY");
}

void loop()
{
    uint8_t buf[RF_PAYLOAD_LEN];
    fillBuf(buf, mSeq);

    // 1. TX
    txDone = false;
    Radio.TXnb(buf, RF_PAYLOAD_LEN, SX12XX_Radio_1);
    waitTxDone();
    Serial.print("M_TX seq=");
    Serial.println(mSeq);

    // 2. RX 等待回包（软件超时 60ms）
    rxDone = false;
    uint32_t t0 = micros();
    Radio.RXnb(SX1280_MODE_RX, 50000);
    uint32_t t1 = millis();
    while (!rxDone && (millis() - t1 < 60))
        yield();
    uint32_t rtt = micros() - t0;

    if (rxDone)
    {
        Serial.print("M_RX seq=");
        Serial.print(readSeq());
        Serial.print(" RTT=");
        Serial.println(rtt);
    }
    else
    {
        Serial.print("M_TIMEOUT seq=");
        Serial.println(mSeq);
    }

    mSeq++;
    delay(100);
}

// ===================== Ping-Pong SLAVE =====================
#elif defined(RADIO_ROLE_SLAVE)

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("BFR BOOT SLAVE");
    pinMode(PIN_LED, OUTPUT);

    if (!Radio.Begin(2400000000UL, 2500000000UL)) { Serial.println("RADIO=FAIL"); return; }
    Serial.println("RADIO=OK");
    configFlrc();
    Radio.TXdoneCallback = onTxDone;
    Radio.RXdoneCallback = onRxDone;
    Radio.RXnb(SX1280_MODE_RX_CONT, 0xFFFF);
    Serial.println("SLAVE_READY");
}

void loop()
{
    if (rxDone)
    {
        rxDone = false;
        uint16_t seq = readSeq();
        Serial.print("S_RX seq=");
        Serial.println(seq);

        // 回包
        uint8_t buf[RF_PAYLOAD_LEN];
        fillBuf(buf, seq);
        txDone = false;
        Radio.TXnb(buf, RF_PAYLOAD_LEN, SX12XX_Radio_1);
        waitTxDone();
        Serial.print("S_TX seq=");
        Serial.println(seq);

        // 回到 RX
        Radio.RXnb(SX1280_MODE_RX_CONT, 0xFFFF);
    }
    delay(1);
}

#endif
