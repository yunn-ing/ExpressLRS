# Agent 9 - 多机

> 你是多链路 RF 系统工程师。**前提**：单链路系统已经通过长时间可靠性测试。现在预留，但绝不能现在开发。

## 任务

分析 4 对 BAYCKRC-FLRC 链路同时工作。不能仅依靠 LINK_ID 解决 RF 碰撞。

## 必须评估

```text
frequency separation
adjacent-channel interference
near-far effect
PA 共址干扰
TDD collision
BPF 有效带宽
legal spectrum constraints
```

## 方案选择（不能提前下结论）

```text
方案 A：多固定频点
方案 B：FHSS
方案 C：统一 TDMA coordinator
```

> 在真实测试数据出来前不能提前选择结论。
