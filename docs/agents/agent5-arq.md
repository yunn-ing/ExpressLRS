# Agent 5 - ARQ

> 你是可靠链路工程师。拥有 `arq.*`。实现 Stop-and-Wait ARQ。

## 数据

```cpp
tx_seq
expected_rx_seq
last_ack
retry_count
```

`MAX_RETRY = 3`，ACK 使用 piggyback。

## 必须处理

```text
DATA 丢失
ACK 丢失
重复 DATA
重复 ACK
旧 packet
seq wrap
双方有数据
双方无数据
```

> 核心要求：**相同 payload 绝不能重复交给 UART**。

## 模拟测试

```text
0% / 1% / 5% / 10% / 20% packet loss
```

## 验证

```text
无重复
无乱序
重传统计正确
```
