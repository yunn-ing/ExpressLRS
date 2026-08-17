# R900-A05：900M TDD Timing（TDD Timing Engineer）

> 前置：A04 PASS（raw PHY 双向 + 60B 稳定）。

## 任务

TDD 算法可复用（MASTER 唯一时间源，SLAVE 禁止自主发射），但**时序参数必须重测，禁止照搬 2.4G 的 2ms guard**。

先实测并记录：

```text
packet_airtime_us
TX_DONE → RX ready 耗时
RX → TX ready 耗时
RX timeout
IRQ latency
```

再确定：

```text
MASTER down burst 时序
guard
SLAVE up burst 时序
ARQ timeout
burst length
```

这一步很可能需要扩展 RadioPhy 接口（加入 getTiming() / getCapabilities()）。若改 `radio_phy.h`，2.4G 后端必须同步适配 + 2400_REGRESSION=PASS。

## 测试

```text
100 / 1000 / 10000 / 100000 superframes
Master 断电：Slave 必须永远保持 RX，绝不自主 TX
Slave 断电：Master 必须 Timeout 并继续工作，不得死锁
```

## 验收

TDD 状态机在 900 时序下稳定，断电行为符合预期，无 TX 重叠。

## HANDOFF

2400_REGRESSION = 若改了 radio_phy.h 则 PASS，否则 NOT_REQUIRED。
