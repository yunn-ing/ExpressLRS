// BAYCKRC-FLRC-DATALINK
// Agent 0：最小固件（BOOT + UART + LED + Trace），禁止 RF 发送

#include <Arduino.h>
#include "board/bayckrc_board.h"

// ===================== RF TRACE（软件自观测） =====================
// 固定大小、静态分配环形缓冲。ISR 只 tracePush，禁止 Serial 打印。

#define TRACE_SIZE 128

struct TraceEvent
{
    uint32_t time_us;
    uint8_t  event;
    uint16_t arg;
};

static TraceEvent traceBuf[TRACE_SIZE];
static uint16_t  traceHead  = 0;
static uint16_t  traceCount = 0;

static void tracePush(uint8_t event, uint16_t arg)
{
    traceBuf[traceHead].time_us = micros();
    traceBuf[traceHead].event   = event;
    traceBuf[traceHead].arg     = arg;
    traceHead = (traceHead + 1) % TRACE_SIZE;
    if (traceCount < TRACE_SIZE)
        traceCount++;
}

static void traceClear()
{
    traceHead  = 0;
    traceCount = 0;
}

static void traceDump()
{
    uint16_t n     = traceCount;
    uint16_t start = (traceHead + TRACE_SIZE - n) % TRACE_SIZE;
    Serial.print("TRACE_COUNT=");
    Serial.println(n);
    for (uint16_t i = 0; i < n; i++)
    {
        uint16_t idx = (start + i) % TRACE_SIZE;
        Serial.print(traceBuf[idx].time_us);
        Serial.print(" EV=");
        Serial.print(traceBuf[idx].event);
        Serial.print(" ARG=");
        Serial.println(traceBuf[idx].arg);
    }
}

// 事件 ID
enum : uint8_t
{
    EV_BOOT       = 0,
    EV_UART_OK    = 1,
    EV_LED_INIT   = 2,
    EV_LED_ON     = 3,
    EV_LED_OFF    = 4,
};

// ===================== 主程序 =====================

void setup()
{
    Serial.begin(115200);
    delay(100);

    Serial.println();
    Serial.println("BFR BOOT");
    Serial.println("FW=0.1.0");
    Serial.println("BOARD=BAYCKRC_NANO");
    Serial.println("MCU=ESP8285");
    Serial.println("BOOT_OK");

    pinMode(PIN_LED, OUTPUT);
    digitalWrite(PIN_LED, LOW);

    tracePush(EV_BOOT, 0);
    tracePush(EV_UART_OK, 0);
    tracePush(EV_LED_INIT, 0);

    traceDump();
}

void loop()
{
    // LED：亮 500ms / 灭 500ms
    digitalWrite(PIN_LED, HIGH);
    tracePush(EV_LED_ON, 0);
    delay(500);

    digitalWrite(PIN_LED, LOW);
    tracePush(EV_LED_OFF, 0);
    delay(500);

    // 心跳输出（验证串口用，后续可移除）
    Serial.println("ALIVE");
}
