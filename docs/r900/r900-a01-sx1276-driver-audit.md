# R900-A01：SX1276 源码审计（Driver Audit Engineer）

> 前置：A00 PASS（2.4G 已冻结）。本阶段【只读代码，禁止 RF 发射】。
> 目标：确定 915M 用哪个 PHY 和哪个 backend 文件名。审计完成前 PHY 保持 OPEN。

## 审计对象（真实本地源码，已确认存在）

```text
src/lib/SX127xDriver/
    SX127x.cpp / SX127x.h
    SX127xDriver.h
    SX127xHal.cpp / SX127xHal.h
    SX127xRegs.h

src/lib/FSKRadioLib/
    FSK_SX127x.cpp / FSK_SX127X.h        ← 关键：项目里已有 SX127x 的 FSK 代码

src/lib/SX12xxDriverCommon/            （公共基类，对比 SX1280 用）
src/lib/POWERMGNT/                      （power_values 解释）
```

同时看 targets 硬件 JSON 生成逻辑 + `Generic 900.json` 如何变成 GPIO 宏。

## 必须回答的问题（给源码证据，不知道就 UNKNOWN）

1. SX1276 如何初始化？（reset / SPI / 寄存器序列）
2. SPI 如何配置？
3. DIO0 承担什么中断？DIO1 呢？（注意 2.4G GPIO5=BUSY，915M GPIO5=DIO1，绝不能混）
4. TX_DONE 由哪个 IRQ 产生？RX_DONE 呢？
5. CRC fail 如何发现？RSSI 如何读取？
6. 当前 SX127xDriver 使用什么 modem（LoRa / FSK）？
7. FSKRadioLib/FSK_SX127x 提供什么能力？是否已有可复用的 FSK/GFSK packet 收发路径？bitrate / deviation / BW / 同步字 / CRC 如何配置？
8. 若 FSK 路径可用 → 方案 A（复用）；若只有 LoRa → 方案 B（先用 LoRa 打通）；若都没有 → 方案 C（新建最小 adapter）。
9. power_values（如 [120,124,127]）在真实源码中如何解释？对应多少 dBm？
10. SX1276 RF 端用 RFO 还是 PA_BOOST？给源码证据。
11. 最大 packet 长度？fixed/variable length 如何配置？
12. standby / RX / TX 切换耗时（源码能给的寄存器/注释，实测留 A05）。
13. Generic 900 pin map 最终如何变成 GPIO 宏？

## 输出

```text
docs/r900/R900_DRIVER_AUDIT.md      （审计结论 + 证据 + 推荐 PHY 方案 A/B/C）
更新 docs/r900/R900_HARDWARE_FACTS.md（把能确认的 UNKNOWN 升级）
```

## 禁止

- 写新 PHY / 发 RF / 改 Frame / 改 ARQ / 猜 GFSK 配置。
- 在审计完成前创建 `phy_sx1276_*.cpp`。

## 验收

R900_DRIVER_AUDIT.md 回答了全部 13 问，且 PHY 方案有明确结论（A/B/C）与源码证据。2400_REGRESSION = NOT_REQUIRED（只读，未改公共代码）。
