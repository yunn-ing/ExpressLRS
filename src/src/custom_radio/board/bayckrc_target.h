#pragma once
// BAYCKRC 2.4GHz Nano RX 目标头（硬编码 GPIO，TARGET-DERIVED）
// 来源：Generic 2400 PA.json layout
// 通过 -include 强制包含，供 SX1280Driver / RFAMP HAL 使用
// 注意：不 include targets.h（避免框架文件找不到），只定义引脚

#ifndef UNDEF_PIN
#define UNDEF_PIN (-1)
#endif

// 射频接收缓冲（需容纳 64 字节帧）
#ifndef RXBuffSize
#define RXBuffSize 64
#endif

// SX1281 SPI
#define GPIO_PIN_NSS   15
#define GPIO_PIN_MOSI  13
#define GPIO_PIN_MISO  12
#define GPIO_PIN_SCK   14

// SX1281 控制
#define GPIO_PIN_BUSY  5
#define GPIO_PIN_DIO1  4
#define GPIO_PIN_RST   2

// RF FEM（经 RFAMP HAL 控制，极性 UNKNOWN）
#define GPIO_PIN_RX_ENABLE 9
#define GPIO_PIN_TX_ENABLE 10

// 单射频，无第二组
#define GPIO_PIN_NSS_2       UNDEF_PIN
#define GPIO_PIN_BUSY_2      UNDEF_PIN
#define GPIO_PIN_DIO1_2      UNDEF_PIN
#define GPIO_PIN_RST_2       UNDEF_PIN
#define GPIO_PIN_RX_ENABLE_2 UNDEF_PIN
#define GPIO_PIN_TX_ENABLE_2 UNDEF_PIN

// 无独立 PA enable 引脚
#define GPIO_PIN_PA_ENABLE UNDEF_PIN
