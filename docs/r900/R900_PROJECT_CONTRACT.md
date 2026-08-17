# R900_PROJECT_CONTRACT（项目契约，冻结）

> 本文件定义 900 后端接入时的公共层/后端边界、RadioPhy 接口契约、以及禁止违反的兼容约束。
> 任何 Agent 改动公共接口前必须先提交 CONTRACT_CHANGE_REQUEST，否则不得改动。

---

## 1. 代码分层（基于当前实际目录）

```text
src/src/custom_radio/
├── main.cpp              APP + TDD（四角色，已通过 gPhy 操作射频）
├── board/                BOARD（引脚/Target/Boot hook）
├── phy/                  Radio PHY 抽象 + 各后端
│   ├── radio_phy.h           接口契约（本文件第 2 节）
│   ├── phy_sx1281_flrc.{h,cpp}   2.4G 后端（FROZEN）
│   └── phy_sx1276_*.{h,cpp}      900 后端（NEW，待加）
├── link/                 FRAME + ARQ（纯软件，无硬件依赖）
├── buffer/               FIFO（纯软件）
├── config/               CONFIG（纯软件）
├── io/                   COMMAND（纯软件）
└── diag/                 DIAG（纯软件）
```

## 2. RadioPhy 接口契约

### 2.1 当前已实现（简化版，2.4G 后端在用）

```c
typedef struct RadioPhy {
    bool (*init)(uint32_t freqMinHz, uint32_t freqMaxHz);
    void (*setTxDoneCb)(PhyTxDoneCb cb);
    void (*setRxDoneCb)(PhyRxDoneCb cb);
    void (*tx)(uint8_t *data, uint8_t len);
    void (*startRx)(void);
    int16_t (*getLastRssi)(void);
    const uint8_t *(*getRxBuffer)(void);
} RadioPhy;
```

RX 状态标志：`PHY_RX_OK=0` / `PHY_RX_CRC_FAIL` / `PHY_RX_SYNCWORD_ERROR`。

回调：`PhyTxDoneCb(void)`，`PhyRxDoneCb(uint8_t status)->bool`（返回 true = 上层已处理/丢弃坏帧）。

### 2.2 900 后端接入需要新增的能力（当前【不存在】，由 R900 按需扩展）

- `standby()`：优雅停机（改频/改 profile 前）
- `setFrequency(hz)` / `setProfile(...)`
- `getCapabilities()` → 至少：`max_packet_len`, `has_rssi`, `has_snr`, `fixed_packet_len`, `hardware_crc`, `min/max_frequency_hz`
- `getTiming()` → 至少：`packet_airtime_us`, `tx_to_rx_guard_us`, `rx_to_tx_guard_us`, `rx_timeout_us`
- `poll()`（如果后端需要主循环轮询事件）

扩展接口时不得破坏 2.4G 后端（`phy_sx1281_flrc`）的既有行为；若函数指针表结构改变，2.4G 后端必须同步适配，且 2400_REGRESSION=PASS。

### 2.3 禁止泄漏

上层（main.cpp 的 TDD/APP/UART/Frame/ARQ）禁止出现：
`SX127xDriver` / `SX1280Driver` / `GPIO_PIN_DIO0` / `GPIO_PIN_BUSY` / 寄存器名 / 具体芯片符号。
TDD 以下才允许知道具体芯片。

## 3. 复用边界（冻结）

### COMMON —— 复用，禁止复制新副本

| 模块 | 文件 | 状态 |
|------|------|------|
| FIFO | buffer/byte_fifo.{c,h} | 复用 |
| Frame | link/frame_codec.{c,h} | 复用 |
| ARQ | link/arq.{c,h}（GBN W=8 + epoch） | 复用 |
| Command | io/command_shell.{c,h} | 复用 |
| Config | config/radio_config.{c,h} | 复用 |
| Diag | diag/radio_stats.{c,h} | 复用 |
| UART 透明 | main.cpp serviceUart/drainCommandOutputs | 复用 |
| Boot hook | board/bayckrc_boot_cmd_elrs353.h | 复用 |
| 测试工具 | tools/radio_test.py, tools/mavlink_stub/ | 复用 |

### BACKEND —— 900 专用新写

board pin map / radio driver adapter / IRQ / PHY 配置 / TX-RX 切换 / RSSI / airtime / turnaround / power control。

## 4. 兼容目标与约束

- 逻辑帧：60 字节 = 12 头 + 48 payload（当前 2.4G 实测稳定值）。
- 帧头字段（frame_codec.h，冻结）：MAGIC(0xBA 0xBE)+VERSION+TYPE+LINK_ID+EPOCH+SEQ(2)+ACK(2)+PAYLOAD_LEN+FLAGS。FLAGS byte11 = FRAME_FLAG_END_BURST(0x01)。
- ARQ：Go-Back-N，W=8，piggyback ACK（ack=expected_rx_seq），epoch 会话重同步（epoch 随机初始化，last_rx_epoch=0 未同步，检测变化跳 expected）。
- 60 字节兼容是【目标】不是【结论】。900 PHY 实测顺序 16→32→48→60，只有 60B 稳定才把 FRAME_TOTAL_LEN=60 标 MEASURED。
- 若 60B 在 900 上不可用，提交 CONTRACT_CHANGE_REQUEST，不得偷偷改通用 frame_codec。

## 5. CONTRACT_CHANGE_REQUEST 格式

```text
CONTRACT_CHANGE_REQUEST
标题: ...
影响模块: ...
原因(技术证据): ...
对 2.4G 的影响: 无 / 有(说明)
是否需要 2400_REGRESSION: 是/否
备选方案: ...
```

## 6. 2.4G 冻结与回归

- 2.4G 后端（phy_sx1281_flrc）FROZEN。
- 回归基线 = 6 个 PC 单测（byte_fifo/radio_config/radio_stats/command_shell/frame_codec/arq）+ 4 环境固件编译（TX/RX/MASTER/SLAVE）。
- 任何改公共代码的 Agent 必须 2400_REGRESSION=PASS。
- gcc 路径：`export PATH="/c/develop/MinGW/w64devkit/bin:$PATH"`
- 单测编译：`cd src/src/custom_radio/link && gcc -o test_arq test_arq.c arq.c frame_codec.c && ./test_arq.exe`
- 固件编译：`cd src && pio run -e BAYCKRC_FLRC_RADIO_TX -e BAYCKRC_FLRC_RADIO_RX -e BAYCKRC_FLRC_RADIO_MASTER -e BAYCKRC_FLRC_RADIO_SLAVE`
