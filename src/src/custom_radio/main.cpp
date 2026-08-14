// BAYCKRC-FLRC-DATALINK
// 角色：TX(单向发) / RX(单向收) / MASTER(Ping-Pong 主) / SLAVE(Ping-Pong 从)
// MASTER/SLAVE 已集成 Frame 编解码 + Stop-and-Wait ARQ

#include <Arduino.h>
#include "board/bayckrc_board.h"
#include "board/bayckrc_boot_cmd_elrs353.h"
#include "SX1280Driver.h"
#include "link/frame_codec.h"
#include "link/arq.h"

SX1280Driver Radio;

// FLRC 配置（保守 profile：650 kbps, CR 1/2, BT 1.0）
#define RF_FREQ_HZ      2440000000UL
#define RF_PAYLOAD_LEN  FRAME_TOTAL_LEN  // 60 字节帧（FLRC 上限：4 的倍数且 ≤60）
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

// 检查软件 Boot 命令（BAYCKRC:BOOT353\n @ 应用 UART baud）
// 命中则调用 ESP.rebootIntoUartDownloadMode() 进入 ROM Bootloader
static void checkBootloaderCommand()
{
    while (Serial.available())
    {
        uint8_t c = (uint8_t)Serial.read();
        if (bayckrcBoot353FeedByte(c))
        {
            bayckrcBoot353Enter(Serial);  // 不会返回
        }
    }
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
    checkBootloaderCommand();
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
    checkBootloaderCommand();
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

// ===================== TDD MASTER（Frame + ARQ） =====================
#elif defined(RADIO_ROLE_MASTER)

static Arq arq;
static uint8_t  mState = 0;      // 0=IDLE 1=TX 2=WAIT_RX
static uint32_t mEnterTime = 0;
static uint32_t mRttStart = 0;
static uint16_t mDataCounter = 0;
static uint8_t  mTxBuf[FRAME_TOTAL_LEN];

#define M_IDLE            0
#define M_TX              1
#define M_WAIT_RX         2
#define M_RX_TIMEOUT_US   60000UL   // 60ms 等回包超时
#define M_CYCLE_US        100000UL  // 100ms 周期
#define TEST_PAYLOAD_LEN  40

static void fillTestPayload(uint8_t *payload, uint16_t counter)
{
    payload[0] = (uint8_t)(counter >> 8);
    payload[1] = (uint8_t)(counter & 0xFF);
    for (int i = 2; i < TEST_PAYLOAD_LEN; i++)
        payload[i] = (uint8_t)i;
}

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("BFR BOOT MASTER");
    pinMode(PIN_LED, OUTPUT);

    if (!Radio.Begin(2400000000UL, 2500000000UL)) { Serial.println("RADIO=FAIL"); return; }
    Serial.println("RADIO=OK");
    configFlrc();
    arqInit(&arq, 3);
    Serial.print("DEBUG RXbuf=");
    Serial.print(sizeof(Radio.RXdataBuffer));
    Serial.print(" maxretry=");
    Serial.println(arq.max_retry);
    Radio.TXdoneCallback = onTxDone;
    Radio.RXdoneCallback = onRxDone;
    Serial.println("MASTER_READY");
}

void loop()
{
    checkBootloaderCommand();
    uint32_t now = micros();
    Frame frame;

    switch (mState)
    {
    case M_IDLE:
        if (now - mEnterTime >= M_CYCLE_US)
        {
            // 构建新数据帧（seq=tx_seq，ack=last_rx_ack）
            uint8_t payload[TEST_PAYLOAD_LEN];
            fillTestPayload(payload, mDataCounter);
            arqBuildTxFrame(&arq, &frame, payload, TEST_PAYLOAD_LEN, FRAME_TYPE_DATA);
            frameEncode(mTxBuf, &frame);

            txDone = false;
            Radio.TXnb(mTxBuf, FRAME_TOTAL_LEN, SX12XX_Radio_1);
            mState = M_TX;
        }
        break;

    case M_TX:
        if (txDone)
        {
            Serial.print("M_TX seq=");
            Serial.print(arq.tx_seq);
            Serial.print(" ack=");
            Serial.println(arq.last_rx_ack);

            rxDone = false;
            Radio.RXnb(SX1280_MODE_RX, 50000);
            mRttStart = micros();
            mEnterTime = micros();
            mState = M_WAIT_RX;
        }
        break;

    case M_WAIT_RX:
        if (rxDone)
        {
            rxDone = false;
            frameDecode(Radio.RXdataBuffer, &frame);
            arqRxProcess(&arq, &frame);
            int acked = arqOnAck(&arq, frame.ack);

            Serial.print("M_RX ack=");
            Serial.print(frame.ack);
            Serial.print(" RTT=");
            Serial.println(micros() - mRttStart);

            if (acked)
            {
                mDataCounter++;
                mEnterTime = micros();
                mState = M_IDLE;
            }
            else
            {
                // 旧 ack，重传当前帧
                txDone = false;
                Radio.TXnb(mTxBuf, FRAME_TOTAL_LEN, SX12XX_Radio_1);
                mState = M_TX;
            }
        }
        else if (micros() - mEnterTime >= M_RX_TIMEOUT_US)
        {
            int retry = arqOnTimeout(&arq);
            Serial.print("M_TIMEOUT seq=");
            Serial.print(arq.tx_seq);
            Serial.print(" retry=");
            Serial.print(arq.retry_count);
            Serial.print(" max=");
            Serial.print(arq.max_retry);
            Serial.print(" ret=");
            Serial.println(retry);

            if (retry)
            {
                // 重传当前帧
                txDone = false;
                Radio.TXnb(mTxBuf, FRAME_TOTAL_LEN, SX12XX_Radio_1);
                mState = M_TX;
            }
            else
            {
                // 超过最大重试，放弃
                mDataCounter++;
                mEnterTime = micros();
                mState = M_IDLE;
            }
        }
        break;
    }
    yield();
}

// ===================== TDD SLAVE（Frame + ARQ） =====================
#elif defined(RADIO_ROLE_SLAVE)

static Arq arq;
static uint8_t  sState = 0;      // 0=RX 1=GUARD 2=TX
static uint32_t sEnterTime = 0;
static uint8_t  sTxBuf[FRAME_TOTAL_LEN];

#define S_RX              0
#define S_GUARD           1
#define S_TX              2
#define S_GUARD_TIME_US   500UL  // 0.5ms guard，等 MASTER 切到 RX

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("BFR BOOT SLAVE");
    pinMode(PIN_LED, OUTPUT);

    if (!Radio.Begin(2400000000UL, 2500000000UL)) { Serial.println("RADIO=FAIL"); return; }
    Serial.println("RADIO=OK");
    configFlrc();
    arqInit(&arq, 3);
    Radio.TXdoneCallback = onTxDone;
    Radio.RXdoneCallback = onRxDone;
    Radio.RXnb(SX1280_MODE_RX_CONT, 0xFFFF);
    Serial.println("SLAVE_READY");
}

void loop()
{
    checkBootloaderCommand();
    Frame frame;

    switch (sState)
    {
    case S_RX:
        if (rxDone)
        {
            rxDone = false;
            frameDecode(Radio.RXdataBuffer, &frame);
            // 只处理 DATA 帧；KEEPALIVE/SYNC（含自身回声）忽略，不回复
            if (frame.type == FRAME_TYPE_DATA)
            {
                int deliver = arqRxProcess(&arq, &frame);
                if (deliver)
                {
                    Serial.print("S_RX seq=");
                    Serial.print(frame.seq);
                    Serial.print(" len=");
                    Serial.println(frame.payload_len);
                }

                // 构建回包（KEEPALIVE，piggyback ACK = 收到的 seq）
                arqBuildTxFrame(&arq, &frame, NULL, 0, FRAME_TYPE_KEEPALIVE);
                frameEncode(sTxBuf, &frame);
                sEnterTime = micros();
                sState = S_GUARD;
            }
        }
        break;

    case S_GUARD:
        if (micros() - sEnterTime >= S_GUARD_TIME_US)
        {
            txDone = false;
            Radio.TXnb(sTxBuf, FRAME_TOTAL_LEN, SX12XX_Radio_1);
            sState = S_TX;
        }
        break;

    case S_TX:
        if (txDone)
        {
            Serial.print("S_TX ack=");
            Serial.println(arq.last_rx_ack);
            Radio.RXnb(SX1280_MODE_RX_CONT, 0xFFFF);
            sState = S_RX;
        }
        break;
    }
    yield();
}

#endif
