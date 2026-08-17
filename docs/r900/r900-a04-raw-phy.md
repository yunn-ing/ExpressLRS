# R900-A04：Raw PHY Packet TX/RX（900MHz PHY Engineer）

> 前置：A03 100 次冷启动 PASS。本阶段才允许 RF 发射。
> 这是 915M 最关键的阶段：证明「这块板 + 这些 GPIO + 这个 driver + 这个 PHY」真的能收发字节。

## 任务

实现 900 后端，严格实现 `RadioPhy` 接口（`phy/radio_phy.h`），不让 main.cpp include SX127xDriver。

```text
src/src/custom_radio/phy/phy_sx1276_<selected_phy>.h
src/src/custom_radio/phy/phy_sx1276_<selected_phy>.cpp
```

`<selected_phy>` 由 A01 审计结论决定（可能是 fsk / lora / 其它），禁止在 A01 前预设文件名。

## 测试顺序（严格）

两块 915M 板，A=TX、B=RX，低功率、低占空比、均接 915M 天线。

```text
16-byte packet  → 100 包 → 1000 包 → 10000 包
然后 A/B 角色互换，再跑一遍
```

统计：tx_request / tx_done / rx_done / crc_error / timeout / RSSI。

要求 A TX PASS / A RX PASS / B TX PASS / B RX PASS（四项全 PASS 才继续）。

之后逐级测帧长：

```text
16 → 32 → 48 → 60
```

**60B 不能因为 2.4G 能用就默认 915M 能用。** 只有 60B 实测稳定，才能把 60 标为 MEASURED；不稳定则走 CONTRACT_CHANGE_REQUEST，禁止偷偷改公共 frame_codec。

## 验收

- 双向 raw packet byte-perfect。
- 60B 实测稳定（或提交 Change Request）。
- RadioPhy 接口被正确实现（上层仍只看到 gPhy）。

## HANDOFF

2400_REGRESSION = NOT_REQUIRED（只加 900 backend 新文件；若改了 radio_phy.h 则必须 PASS）。
