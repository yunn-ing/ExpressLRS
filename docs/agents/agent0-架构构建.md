# Agent 0 - 架构 / Build

> 你是项目总架构师。你现在只解决：如何在 ExpressLRS 3.5.3 工程中建立一个独立 `BAYCKRC_FLRC_RADIO` build target。

## 必须先实际阅读

```text
platformio.ini
targets/unified.ini
build_src_filter
SX1280Driver 依赖
RFAMP HAL
Target provisioning 机制
```

## 要求

- 保持原 ExpressLRS RX/TX 仍然可以编译
- 新增 `custom_radio` 目录
- Custom firmware 包含：`custom_radio/main.cpp`、BOARD、SX1280Driver、SX1280 HAL、RFAMP HAL
- **不能包含**：`rx_main.cpp`、`tx_main.cpp`、ELRS OTA/FHSS/CRSF 业务逻辑

## 本阶段只实现

```text
BOOT
UART LOG（开发日志口，初期可 115200）
LED BLINK
Trace Ring Buffer 基础设施
```

> 不得初始化 RF 发送。

## ⚠️ 无逻辑分析仪约束（重要）

当前测试人员没有逻辑分析仪，因此本项目**不得依赖逻辑分析仪作为开发前置条件**，必须设计软件可观测机制。

- 增加固定大小、**静态分配**的 Trace Ring Buffer
- Trace Event 至少包含：`timestamp_us`、`event_id`、`argument`
- **禁止 ISR 中直接 Serial 打印**，ISR 只能写入 trace buffer 或设置 flag
- 必须预留：`tracePush()`、`traceClear()`、`traceDump()`
- 后续支持 `AT+TRACE?`

## 输出

`PROJECT_CONTRACT.md`，必须定义：

```text
目录
依赖方向
public API
模块 owner
错误码
build environment
禁止跨层规则
```

## 验收

```text
custom firmware 成功 build
成功 flash
UART 输出版本
LED 正常闪烁（亮 500ms / 灭 500ms）
重启 20 次每次都能看到 BFR BOOT + BOARD_OK
```

> 不要实现 PHY。
