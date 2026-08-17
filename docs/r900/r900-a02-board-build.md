# R900-A02：900 Board + Build Target（Build / Board Backend Engineer）

> 前置：A01 PASS（PHY 方案已定）。本阶段只做【能编译 + 能启动 + SPI 能访问芯片】，不追求空口通信，禁止 RF TX。

## 任务

### 1. 新增 900 board 定义（TARGET_DERIVED，非实测）

```text
src/src/custom_radio/board/bayckrc_900_board.h
src/src/custom_radio/board/bayckrc_900_target.h
```

GPIO 用 Generic 900.json（TARGET_DERIVED）：

```text
UART RX = GPIO3    UART TX = GPIO1
DIO0 = GPIO4       DIO1 = GPIO5
MISO = GPIO12      MOSI = GPIO13
NSS  = GPIO15      RESET = GPIO2     SCK = GPIO14
LED  = GPIO16      BOOT = GPIO0
```

### 2. 新增 900 build 环境（保持 2400 环境原样可编译）

```text
BAYCKRC_900_RADIO_TX
BAYCKRC_900_RADIO_RX
BAYCKRC_900_RADIO_MASTER
BAYCKRC_900_RADIO_SLAVE
```

在 `src/targets/custom_radio.ini` 增加 900 公共段（参考现有 `bayckrc_flrc_common`，但 board 头指向 bayckrc_900_target.h）。

### 3. 本阶段只实现

BOOT / UART LOG / LED / SPI setup。启动打印：

```text
BOARD=BAYCKRC_900
MCU=ESP8285
```

## 禁止

RF TX / TDD / ARQ / Frame integration。

## 验收

1. 900 四环境 build PASS，烧入 915M 板，UART 打印 BOARD=BAYCKRC_900 / MCU=ESP8285，LED 正常，冷启动 20 次稳定。
2. SPI 能访问 SX1276（读回寄存器/版本，若有可靠方式；没有则报 UNKNOWN，不得编造）。
3. 2400 四环境 + 6 单测回归 PASS（改动涉及 build 公共段，强制）。

## HANDOFF

2400_REGRESSION = PASS（本阶段动了 build 配置）。
