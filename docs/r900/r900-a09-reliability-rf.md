# R900-A09：Reliability / RF Qualification（RF Validation Engineer）

> 前置：A08 PASS。不重写核心协议，只做可靠性与 RF 表征。

## 任务

处理 Hardware Facts 里仍 UNKNOWN 的项：

```text
U900-004 PA output path
U900-006 actual TX power
U900-008 optimal PHY
U900-009 60B stability
U900-010 TX/RX turnaround
U900-011 thermal
```

## 测试

### 时长阶梯
```text
30min → 2h → 8h
```
记录：byte errors / timeouts / retry / resync / heap / reset / RSSI / 温度 / 供电电压电流。

### 距离阶梯
```text
短距离 / 中距离 / 远距离
```

### 环境
```text
LOS / 遮挡
```

## 输出

```text
average RTT / p95 RTT / p99 RTT
goodput
packet error behavior
recovery time
```

## V0.1 验收标准

```text
aggregate goodput >= 2500 B/s
byte-perfect
restart recovery 正常
MAVLink/QGC stable
8h 无致命故障
```

## 完成后

915M Backend FROZEN。之后才进入 A12（2.4G / 915M / 混合四链路）。

## HANDOFF

2400_REGRESSION = NOT_REQUIRED。
