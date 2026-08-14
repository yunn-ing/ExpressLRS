// BAYCKRC-FLRC-DATALINK
// Agent 1：Board/HAL（SPI + SX1281 初始化 + Standby），禁止 RF 发射

#include <Arduino.h>
#include "board/bayckrc_board.h"
#include "SX1280Driver.h"

// 全局射频实例（ELRS 的 common.cpp 里本来有，这里自己定义）
SX1280Driver Radio;

static bool radioOk = false;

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

    // SPI + SX1281 初始化（Radio.Begin 内部：SPI init → reset → RFAMP init → standby → 读固件版本）
    Serial.print("SPI_INIT...");
    radioOk = Radio.Begin(2400000000UL, 2500000000UL);
    Serial.println(radioOk ? "OK" : "FAIL");

    if (radioOk)
    {
        Serial.println("SPI_OK");
        Serial.println("RADIO_OK");
        Serial.println("RADIO_STANDBY");
    }
    else
    {
        Serial.println("RADIO_FAIL");
    }
}

void loop()
{
    // LED：亮 500ms / 灭 500ms
    digitalWrite(PIN_LED, HIGH);
    delay(500);
    digitalWrite(PIN_LED, LOW);
    delay(500);

    // 心跳输出（带射频状态，便于持续验证）
    Serial.print("ALIVE RADIO=");
    Serial.println(radioOk ? "OK" : "FAIL");
}
