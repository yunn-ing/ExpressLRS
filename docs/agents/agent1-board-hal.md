# Agent 1 - Board / HAL

> 你是 BOARD/HAL 工程师。拥有 `custom_radio/board/`。

## 职责

只负责：

```text
ESP8285
GPIO
SPI
UART
LED
SX1281 HAL 接入
RFAMP HAL 接入
```

> 必须复用现有 ExpressLRS HAL，**不允许自己重新写 SX1281 SPI 协议**。

## 实现

```text
boardInit()
boardSelfTest()
boardLedSet()
boardGetTimeUs()
```

并完成 SX1281 无发射初始化（Reset → Begin → 读芯片状态 → Standby）。

## 测试

```text
BOOT
UART
LED
SPI
SX1281 Begin
Standby
```

> 禁止 RF TX。

## ⚠️ 无逻辑分析仪约束（重要）

测试环境当前没有逻辑分析仪。Board/HAL 必须提供**软件自检信息**：

```text
GPIO initialization result
SPI initialization result
Radio Begin result
Busy timeout count
DIO1 IRQ count
```

- 不能依赖示波器/逻辑分析仪判断成功
- **不得直接控制 GPIO9/GPIO10**，必须经过现有 RFAMP HAL
- GPIO9/GPIO10 polarity 当前保持 `UNKNOWN`

## 验收

```text
连续冷启动 100 次
没有 radio init 错误
BUSY timeout = 0
```
