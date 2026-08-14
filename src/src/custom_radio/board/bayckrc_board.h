#pragma once

// BAYCKRC 2.4GHz Nano RX 引脚定义
// 来源：Generic 2400 PA.json (TARGET-DERIVED，未实测)
// 可信度标记见 docs/02-硬件真值表.md

#include <Arduino.h>

// UART0（开发日志口，初期 115200）
#define PIN_UART_TX      1
#define PIN_UART_RX      3

// SX1281 SPI
#define PIN_RADIO_RESET  2
#define PIN_RADIO_DIO1   4
#define PIN_RADIO_BUSY   5
#define PIN_RADIO_MISO   12
#define PIN_RADIO_MOSI   13
#define PIN_RADIO_SCK    14
#define PIN_RADIO_NSS    15

// RF FEM（⚠️ 极性 UNKNOWN，不直接操作，经 RFAMP HAL）
#define PIN_RF_RX_EN     9
#define PIN_RF_TX_EN     10

// 外设
#define PIN_LED          16
#define PIN_BOOT         0
