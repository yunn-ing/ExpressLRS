# R900-A07：UART / Command / Diagnostics（Application Interface Integration Engineer）

> 前置：A06 PASS。

## 任务

复用冻结 COMMON，禁止重新写 UART：

```text
buffer/byte_fifo
serviceUart() / drainCommandOutputs()
io/command_shell
config/radio_config
diag/radio_stats
Boot hook
```

UART Bring-up 基线：115200 8N1。

保持命令集：`+++BFR` guard、AT / ATI / AT+STAT? / ATO。

ATI 必须如实识别（禁止伪装成 SX1281/FLRC）：

```text
BOARD=BAYCKRC_900
RADIO=SX1276
PHY=<真实当前 PHY>
```

AT+STAT 至少输出：UART bytes / RF frames / CRC errors / timeouts / retries / drops / FIFO highwater / RSSI / resync。

900 的 RSSI/CRC/timeout/retry/resync 要正确进入 RadioStats。

## 测试

```text
PRBS 1KB → 1MB → 10MB byte-perfect
双向 simultaneous
COMMAND 误触发 0 次（MAVLink/二进制流不误进命令模式）
```

## 验收

1MB byte-perfect + 双向 + 误触发 0 次全 PASS。

## HANDOFF

2400_REGRESSION = PASS（本阶段动了 main.cpp UART/Command/Diag 公共路径，强制回归）。
