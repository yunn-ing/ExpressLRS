// BAYCKRC-FLRC-DATALINK
// 角色：TX(单向发) / RX(单向收) / MASTER(Ping-Pong 主) / SLAVE(Ping-Pong 从)
// MASTER/SLAVE 已集成 Frame 编解码 + Stop-and-Wait ARQ

#include <Arduino.h>
#include "board/bayckrc_board.h"
#include "board/bayckrc_boot_cmd_elrs353.h"
#include "SX1280Driver.h"
#include "link/frame_codec.h"
#include "link/arq.h"
#include "buffer/byte_fifo.h"
#include "config/radio_config.h"
#include "io/command_shell.h"
#include "diag/radio_stats.h"

SX1280Driver Radio;

// FLRC 配置（保守 profile：650 kbps, CR 1/2, BT 1.0）
#define RF_FREQ_HZ      2440000000UL
#define RF_PAYLOAD_LEN  FRAME_TOTAL_LEN  // 60 字节帧（FLRC 上限：4 的倍数且 ≤60）
#define RF_SYNC_WORD    0x12345678UL
#define RF_CRC_SEED     0x1234

static volatile bool txDone = false;
static volatile bool rxDone = false;

// ISR 内只累加错误计数，主循环再同步进 stats（避免跨 ISR 访问复杂结构）
static volatile uint32_t gCrcErrors = 0;
static volatile uint32_t gSyncErrors = 0;

static ICACHE_RAM_ATTR bool onRxDone(uint8_t status)
{
    if (status & SX12xxDriverCommon::SX12XX_RX_CRC_FAIL)
    {
        gCrcErrors++;
        return true;  // 不置 rxDone：丢弃坏帧，靠发送端超时重传
    }
    if (status & SX12xxDriverCommon::SX12XX_RX_SYNCWORD_ERROR)
    {
        gSyncErrors++;
        return true;
    }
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

// 统一 UART 接收路径：每字节先喂 Boot hook，再喂命令壳（DATA/COMMAND 判定）
static void serviceUart(CommandShell *cmd)
{
    while (Serial.available())
    {
        uint8_t c = (uint8_t)Serial.read();
        if (bayckrcBoot353FeedByte(c))
            bayckrcBoot353Enter(Serial);  // 不会返回
        cmdFeed(cmd, c, millis());
    }
    cmdPoll(cmd, millis());
}

// 排空命令壳输出：响应 → UART TX；透传数据 → txFifo（NULL 则丢弃，先单向 SLAVE 无上行）
// 返回实际写入 txFifo 的字节数（供 tx_uart_bytes 统计）
static uint16_t drainCommandOutputs(CommandShell *cmd, ByteFifo *txFifo)
{
    uint16_t pushed = 0;
    if (cmd->resp_out_len > 0)
    {
        Serial.write(cmd->resp_out, cmd->resp_out_len);
        cmd->resp_out_len = 0;
    }
    if (cmd->data_out_len > 0)
    {
        if (txFifo)
            pushed = bfifoPushN(txFifo, cmd->data_out, cmd->data_out_len);
        cmd->data_out_len = 0;  // 无上行通路时丢弃
    }
    return pushed;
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

// ===================== TDD MASTER（Frame + ARQ + UART/Command） =====================
#elif defined(RADIO_ROLE_MASTER)

static Arq arq;
static uint8_t  mState = 0;      // 0=IDLE 1=TX 2=WAIT_ACK
static uint32_t mEnterTime = 0;

// 窗口帧缓存：seq & (W-1) 索引，缓存编码后的完整帧供 GBN 重发
static uint8_t  txWindow[ARQ_WINDOW_DEFAULT][FRAME_TOTAL_LEN];
static uint8_t  mRetransmit = 0; // 0=首次 burst，1=重发窗口
static int16_t  mTxIdx = 0;      // 当前发送的窗口内偏移
static uint8_t  mTxLast = 0;     // 当前 TX 帧是否为 burst 最后一帧（END_BURST）

static ByteFifo         txFifo;
static RadioConfigStore cfg;
static CommandShell     cmd;
static RadioStats       stats;

#define M_IDLE            0
#define M_TX              1
#define M_WAIT_ACK        2
#define M_RX_TIMEOUT_US   10000UL   // 10ms 等累积 ACK 超时

void setup()
{
    Serial.begin(115200);
    delay(100);
    Serial.println("BFR BOOT MASTER");
    pinMode(PIN_LED, OUTPUT);

    if (!Radio.Begin(2400000000UL, 2500000000UL)) { Serial.println("RADIO=FAIL"); return; }
    Serial.println("RADIO=OK");
    configFlrc();
    arqInit(&arq, 3, ARQ_WINDOW_DEFAULT);
    bfifoInit(&txFifo);
    cfgInit(&cfg);
    statsInit(&stats);
    cmdInit(&cmd, &cfg, &stats);
    Radio.TXdoneCallback = onTxDone;
    Radio.RXdoneCallback = onRxDone;
    Serial.println("MASTER_READY");
}

// 发送当前窗口帧（mTxIdx 对应）。首次 burst 从 txFifo 取数并 build 进窗口缓存；
// 重发直接复用缓存帧。返回 1=该帧是 burst 最后一帧（带 END_BURST）。
static int masterSendCurrent(void)
{
    int is_last = 0;
    if (mRetransmit)
    {
        uint16_t seq = arq.send_base + (uint16_t)mTxIdx;
        is_last = (mTxIdx == arqOutstanding(&arq) - 1);
        txDone = false;
        Radio.TXnb(txWindow[seq & (ARQ_WINDOW_DEFAULT - 1)], FRAME_TOTAL_LEN, SX12XX_Radio_1);
        stats.tx_rf_frames++;
        stats.retries++;
    }
    else
    {
        uint8_t payload[FRAME_PAYLOAD_LEN];
        uint8_t n = bfifoPopN(&txFifo, payload, FRAME_PAYLOAD_LEN);
        uint8_t flags = 0;
        int16_t outstanding_after = arqOutstanding(&arq) + 1;
        if (outstanding_after >= (int16_t)arq.window || bfifoCount(&txFifo) == 0)
            flags |= FRAME_FLAG_END_BURST;

        Frame frame;
        uint16_t seq = arqBuildTxFrame(&arq, &frame, payload, n, FRAME_TYPE_DATA, flags);
        frameEncode(txWindow[seq & (ARQ_WINDOW_DEFAULT - 1)], &frame);

        txDone = false;
        Radio.TXnb(txWindow[seq & (ARQ_WINDOW_DEFAULT - 1)], FRAME_TOTAL_LEN, SX12XX_Radio_1);
        stats.tx_rf_frames++;
        is_last = (flags & FRAME_FLAG_END_BURST) ? 1 : 0;
    }
    return is_last;
}

void loop()
{
    serviceUart(&cmd);
    stats.tx_uart_bytes += drainCommandOutputs(&cmd, &txFifo);
    stats.crc_errors = gCrcErrors;
    stats.sync_errors = gSyncErrors;
    if (cmd.pending_reset)
        ESP.restart();

    if (bfifoCount(&txFifo) > stats.tx_fifo_highwater)
        stats.tx_fifo_highwater = bfifoCount(&txFifo);

    Frame frame;

    switch (mState)
    {
    case M_IDLE:
        // 有数据且窗口空时才发起新 burst（去掉了固定周期门控）
        if (bfifoCount(&txFifo) > 0 && arqOutstanding(&arq) == 0)
        {
            mRetransmit = 0;
            mTxIdx = 0;
            mTxLast = (uint8_t)masterSendCurrent();
            mState = M_TX;
        }
        break;

    case M_TX:
        if (txDone)
        {
            if (mTxLast)
            {
                // burst 最后一帧已发完，切 RX 等累积 ACK
                rxDone = false;
                Radio.RXnb(SX1280_MODE_RX, M_RX_TIMEOUT_US);
                mEnterTime = micros();
                mState = M_WAIT_ACK;
            }
            else
            {
                mTxIdx++;
                mTxLast = (uint8_t)masterSendCurrent();
            }
        }
        break;

    case M_WAIT_ACK:
        if (rxDone)
        {
            rxDone = false;
            Radio.GetLastPacketStats();
            statsNoteRssi(&stats, Radio.LastPacketRSSI);
            stats.rx_rf_frames++;
            frameDecode(Radio.RXdataBuffer, &frame);
            arqOnAck(&arq, frame.ack);

            if (arqOutstanding(&arq) == 0)
            {
                mState = M_IDLE;  // 全部确认
            }
            else
            {
                // Go-Back-N：从 send_base 重发整个窗口
                mRetransmit = 1;
                mTxIdx = 0;
                mTxLast = (uint8_t)masterSendCurrent();
                mState = M_TX;
            }
        }
        else if (micros() - mEnterTime >= M_RX_TIMEOUT_US)
        {
            stats.timeouts++;
            arqOnTimeout(&arq);  // 总是返回 1（重发），不放弃
            mRetransmit = 1;
            mTxIdx = 0;
            mTxLast = (uint8_t)masterSendCurrent();
            mState = M_TX;
        }
        break;
    }
    yield();
}

// ===================== TDD SLAVE（Frame + ARQ + UART/Command） =====================
#elif defined(RADIO_ROLE_SLAVE)

static Arq arq;
static uint8_t  sState = 0;      // 0=RX 1=GUARD 2=TX
static uint32_t sEnterTime = 0;
static uint8_t  sTxBuf[FRAME_TOTAL_LEN];

static ByteFifo         rxFifo;
static RadioConfigStore cfg;
static CommandShell     cmd;
static RadioStats       stats;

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
    arqInit(&arq, 3, ARQ_WINDOW_DEFAULT);
    bfifoInit(&rxFifo);
    cfgInit(&cfg);
    statsInit(&stats);
    cmdInit(&cmd, &cfg, &stats);
    Radio.TXdoneCallback = onTxDone;
    Radio.RXdoneCallback = onRxDone;
    Radio.RXnb(SX1280_MODE_RX_CONT, 0xFFFF);
    Serial.println("SLAVE_READY");
}

void loop()
{
    serviceUart(&cmd);
    drainCommandOutputs(&cmd, NULL);  // 先单向：SLAVE 无上行数据通路
    stats.crc_errors = gCrcErrors;
    stats.sync_errors = gSyncErrors;
    if (cmd.pending_reset)
        ESP.restart();

    Frame frame;

    switch (sState)
    {
    case S_RX:
        if (rxDone)
        {
            rxDone = false;
            Radio.GetLastPacketStats();
            statsNoteRssi(&stats, Radio.LastPacketRSSI);
            stats.rx_rf_frames++;
            frameDecode(Radio.RXdataBuffer, &frame);
            // 只处理 DATA 帧；KEEPALIVE/SYNC（含自身回声）忽略，不回复
            if (frame.type == FRAME_TYPE_DATA)
            {
                int deliver = arqRxProcess(&arq, &frame);
                if (deliver)
                {
                    bfifoPushN(&rxFifo, frame.payload, frame.payload_len);
                    if (bfifoCount(&rxFifo) > stats.rx_fifo_highwater)
                        stats.rx_fifo_highwater = bfifoCount(&rxFifo);
                }
                else
                {
                    stats.duplicates++;  // 乱序/重复帧，纯 GBN 丢弃
                }

                // 收到 burst 最后一帧（END_BURST）→ 回累积 ACK（ack = expected_rx_seq）
                if (frame.flags & FRAME_FLAG_END_BURST)
                {
                    arqBuildAckFrame(&arq, &frame);
                    frameEncode(sTxBuf, &frame);
                    sEnterTime = micros();
                    sState = S_GUARD;
                }
                // 否则继续 RX，等 burst 后续帧
            }
        }
        break;

    case S_GUARD:
        if (micros() - sEnterTime >= S_GUARD_TIME_US)
        {
            txDone = false;
            Radio.TXnb(sTxBuf, FRAME_TOTAL_LEN, SX12XX_Radio_1);
            stats.tx_rf_frames++;
            sState = S_TX;
        }
        break;

    case S_TX:
        if (txDone)
        {
            Radio.RXnb(SX1280_MODE_RX_CONT, 0xFFFF);
            sState = S_RX;
        }
        break;
    }

    // 透明输出：RF 收到的数据 → UART（仅 DATA 模式，避免污染命令响应）
    if (cmd.mode == CMD_MODE_DATA && bfifoCount(&rxFifo) > 0)
    {
        uint8_t out[64];
        uint16_t n = bfifoPopN(&rxFifo, out, sizeof(out));
        Serial.write(out, n);
        stats.rx_uart_bytes += n;
    }

    yield();
}

#endif
