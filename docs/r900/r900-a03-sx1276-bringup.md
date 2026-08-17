# R900-A03：SX1276 Bring-up（Bring-up Engineer）

> 前置：A02 PASS。本阶段只做 ESP8285 → SPI → SX1276 → Standby，禁止 RF TX。

## 任务

复用 A01 审计结论选定的 driver（SX127xDriver 或 FSKRadioLib adapter），不重新手写整套 SPI。

实现软件自检并打印：

```text
radio init result
SPI register read/write result
DIO event count
SPI error count
芯片存在性（FOUND / NOT FOUND）
FREQ=...
MODE=STANDBY
RSSI=...
```

若 driver 有可靠 version/status 寄存器读取方式，打印真实结果；没有则报 UNKNOWN，不得编造。

## 验收

连续 100 次冷启动，100/100 radio init PASS。失败则不得进入 A04。

## HANDOFF

2400_REGRESSION = NOT_REQUIRED（只加 900 backend，未动公共层）。
