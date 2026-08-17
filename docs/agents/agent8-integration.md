# Agent 8 - 最终 Integration

> 你是系统集成工程师。只有以下全部验收通过才能开始：BOARD / PHY / FRAME / TDD / ARQ / UART / DIAG 全部 PASS。如果缺少测试报告，立即停止。

## 任务

将所有模块集成。先测试：

```text
PC → Radio A → FLRC → Radio B → PC
```

## 必须通过

```text
1MB byte-perfect
→ 10MB
→ 双向同时传输
→ PX4/QGC MAVLink
```

> Radio 必须保持完全透明，**禁止解析 MAVLink**。

## 验证

```text
HEARTBEAT
PARAMETER
COMMAND
MISSION
Telemetry
```




