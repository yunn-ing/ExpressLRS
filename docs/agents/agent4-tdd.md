# Agent 4 - TDD

> 你是 MAC/TDD 工程师。拥有 `tdd_scheduler.*`。只决定谁什么时候 TX、谁什么时候 RX。

## 角色

```text
MASTER
SLAVE
```

- MASTER 是唯一链路时间源
- SLAVE 绝对禁止自主发射

## V0.1

```text
MASTER TX → MASTER RX
SLAVE  RX 合法 MASTER packet → guard → SLAVE TX → SLAVE RX
```

## 状态

```text
IDLE
MASTER_TX
MASTER_WAIT_RX
SLAVE_RX
SLAVE_GUARD
SLAVE_TX
RESYNC
```

> **不得使用 `delay()` 实现无线调度**，所有时序必须非阻塞。

## 测试

逻辑分析仪同时监控 RXEN、TXEN、DIO1、BUSY，连续 100000 个 superframe。

> 绝对不能产生死锁或 TX 重叠。
