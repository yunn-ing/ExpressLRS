# R900_HARDWARE_FACTS（900MHz BAYCKRC Nano 硬件事实表 V0.1）

> 本文件是 915M 板硬件事实的唯一权威清单。所有条目必须标注可信度等级。
> 状态分五级：CONFIRMED / TARGET_DERIVED / INFERRED / UNKNOWN / MEASURED。
> 禁止把 INFERRED 写成 CONFIRMED，禁止猜测。

---

## 1. 已确认（CONFIRMED，产品资料/图片直接确认）

| 项 | 值 |
|----|----|
| 产品名 | ELRS-915M-NANO |
| MCU | ESP8285 |
| Radio | SX1276 |
| 标称频段 | 915MHz |
| 回传功率 | 50mW |
| VIN | 3.6 ~ 5.5V |
| 天线 | IPEX1（配套 T 天线） |
| 尺寸 | 11 × 18 mm |
| 外部接口 | GND / VIN / TX / RX |
| BOOT | 板载按键 |

## 2. Target 推导（TARGET_DERIVED，来自官方 Generic 900.json）

ExpressLRS 官方 Target：BAYCKRC 900MHz Nano RX = `ESP8285 + Unified_ESP8285_900_RX + Generic 900.json`。

```text
serial_rx = GPIO3
serial_tx = GPIO1

radio_dio0 = GPIO4
radio_dio1 = GPIO5

radio_miso = GPIO12
radio_mosi = GPIO13
radio_nss  = GPIO15
radio_rst  = GPIO2
radio_sck  = GPIO14

led    = GPIO16
button = GPIO0
```

## 3. 软件可见硬件网表（当前最可靠表达）

```text
               ESP8285
                  │ SPI
 GPIO14 SCK  ─────┼──► SX1276 SCK
 GPIO13 MOSI ─────┼──► SX1276 MOSI
 GPIO12 MISO ◄────┼─── SX1276 MISO
 GPIO15 NSS  ─────┼──► SX1276 NSS
 GPIO2  RESET ────┼──► SX1276 RESET
 GPIO4  DIO0  ◄───┼─── SX1276 DIO0
 GPIO5  DIO1  ◄───┼─── SX1276 DIO1
 GPIO1  UART TX ──┼──► PCB TX PAD
 GPIO3  UART RX ◄─┼─── PCB RX PAD
 GPIO16 ──────────┼──► LED
 GPIO0  ◄─────────┼─── BOOT BUTTON

SX1276 → [UNKNOWN RF MATCHING / FILTER / FRONT-END] → IPEX1 → 915MHz 天线
```

## 4. 与 2.4G 板的软件差异（关键）

| 项 | 2.4G（SX1281） | 915M（SX1276） |
|----|----------------|----------------|
| GPIO5 | BUSY | DIO1 |
| GPIO4 | DIO1 | DIO0 |
| 调制 | FLRC | LoRa / FSK 家族（待审计） |
| 外部 PA 控制 | RX_EN(GPIO9)/TX_EN(GPIO10) | 未发现 power_rxen/power_txen |

**因此通用代码绝不能出现 `digitalRead(GPIO5)` 当 BUSY。** 必须通过 Radio Backend 隔离。

## 5. 不能声称的东西（当前 UNKNOWN）

目前不能像 2.4G 板一样画成 `SX1276 → 某PA → 某BPF → IPEX`，因为无证据。
`Generic 900.json` 只定义了 power_min/high/max/default/control/values，没有 power_rxen/power_txen。

```text
软件可见独立 RXEN: 未发现
软件可见独立 TXEN: 未发现
外部 PA:  UNKNOWN
外部 LNA: UNKNOWN
RF Switch: UNKNOWN
BPF: UNKNOWN
匹配网络: UNKNOWN
供电 LDO: UNKNOWN
SX1276 RF 端用 RFO 还是 PA_BOOST: UNKNOWN（需源码/实测确认）
实际 TX 功率: UNKNOWN
```

> **没有定义外部 PA 控制 GPIO ≠ 板子一定没有 PA。** 这一条是项目宪法。

## 6. UNKNOWN 登记表

| ID | 项 | 状态 |
|----|----|------|
| U900-001 | SX1276 RF 前端具体电路 | UNKNOWN |
| U900-002 | 是否存在外部 PA/LNA | UNKNOWN |
| U900-003 | BPF / 匹配网络 | UNKNOWN |
| U900-004 | SX1276 实际 PA output path（RFO/PA_BOOST） | UNKNOWN |
| U900-005 | 电源 LDO / 供电拓扑 | UNKNOWN |
| U900-006 | 实际 TX 功率 | UNKNOWN |
| U900-007 | 3.5.3 SX127xDriver 是否适合自定义 GFSK backend | UNKNOWN |
| U900-008 | 最佳 900 PHY（LoRa / FSK / GFSK） | UNKNOWN |
| U900-009 | 60B 帧在所选 PHY 下的真实稳定性 | UNKNOWN |
| U900-010 | TX/RX turnaround 时序 | UNKNOWN |
| U900-011 | 915M 高占空比温升 | UNKNOWN |

这些 UNKNOWN 不是失败，逐个通过 Agent + 实验升级为 MEASURED。
