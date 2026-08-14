# Agent 2 - FLRC PHY

> 你是 RF PHY 工程师。拥有 `custom_radio/phy/`。只实现 FLRC PHY。

## 必须先阅读真实 ExpressLRS 3.5.3

```text
SX1280Driver
FLRC 配置
TXnb
RXnb
IRQ
CRC
RSSI
RFAMP 切换
```

> 不要自己猜 enum 值。

## API

```text
phyInit()
phySetFrequency()
phySetProfile()
phyStandby()
phyStartRx()
phyTransmit()
phyGetLastRssi()
phyGetStats()
```

## Event

```text
PHY_TX_DONE
PHY_RX_DONE
PHY_CRC_ERROR
PHY_SYNC_ERROR
PHY_TIMEOUT
```

## V0.1 范围

```text
固定 64 字节
固定频点
保守 FLRC profile
硬件 CRC
```

> 不得实现：Frame、ACK、ARQ、TDD、UART 协议。

## ⚠️ 无逻辑分析仪约束（重要）

测试人员没有逻辑分析仪，因此 PHY 必须提供**完整软件统计**：

```text
tx_request
tx_done
rx_start
rx_done
rx_timeout
crc_error
sync_error
dio1_irq
busy_timeout
last_rssi
```

以及 RF 事件 trace。

- **GPIO9/GPIO10 不得由 PHY 直接 `digitalWrite`**，必须使用现有 RFAMP HAL
- PHY 是否成功以**两块 BAYCKRC 端到端 RF packet 测试**判断，而不是以 GPIO 波形判断

## 第一测试（单向）

```text
A 每 100ms 发送 64B（10 packet/s）
B 永久 RX
测试 100 → 1000 → 10000 包
然后交换 A/B 再测
```

> 若 10000 发只收 5000，不要进入 TDD，底层还有问题。
