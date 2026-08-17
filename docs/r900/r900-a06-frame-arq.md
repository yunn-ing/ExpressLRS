# R900-A06：Frame + GBN ARQ 集成（Common Link Integration Engineer）

> 前置：A04 PASS + A05 PASS + 60B 兼容 PASS。

## 任务

复用冻结的 COMMON（禁止为 900 复制新副本）：

```text
link/frame_codec.{c,h}      （60 字节帧）
link/arq.{c,h}              （Go-Back-N W=8 + piggyback ACK + epoch resync）
buffer/byte_fifo
```

把 900 后端接入 main.cpp 的对称 TDD + GBN（通过 gPhy，不直接碰芯片）。

禁止未经 Change Request 修改已验证的 Frame 协议。

## 测试

```text
0% loss / 1% / 5% / 10% / 20% 丢包
Slave power cycle
Master power cycle
seq wrap（65535→0）
```

要求：

```text
byte-perfect
无 duplicate delivery
无 reordering
重启后可 resync（epoch）
不存在永久死锁
```

**915M 必须重新证明这些，不能引用 2.4G 结果。**

## 验收

丢包 + 断电恢复 + seq wrap 全 PASS。

## HANDOFF

2400_REGRESSION = PASS（本阶段动了 main.cpp 公共 TDD/ARQ 集成路径，强制回归）。
