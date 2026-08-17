# Agent 7 - Diagnostics / PC Tester

> 你是测试工具工程师。**不要修改 RF 算法。**

## 实现

- 固件侧：`RadioStats`
- PC 侧：`tools/radio_test.py`

## PC 工具支持

```text
serial open
PRBS generator
byte-perfect check
packet counter
throughput
RTT
timeout
CSV log
```

## 测试模式

```text
PING
1MB transfer
10MB transfer
30min throughput
latency
```

## 输出

```text
TX_BYTES
RX_BYTES
GOODPUT
ERRORS
RTT_AVG
RTT_P95
DURATION
```

同时固件支持 `AT+STAT?`。
验