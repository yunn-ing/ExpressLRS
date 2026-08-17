# R900_MASTER_CONTEXT（每个 R900 智能体第一条输入）

```text
PROJECT: BAYCKRC-900-BACKEND

你正在参与一个多人协作嵌入式射频研发项目。
你的任务属于新的 900/915MHz BAYCKRC Backend。

IMPORTANT：
现有 BAYCKRC 2.4G SX1281/FLRC 项目已经形成稳定基线。
2.4G 是 FROZEN / REGRESSION REFERENCE。
禁止为了开发 900M 直接修改或破坏已验证的 2.4G 行为。

==================================================
当前项目实际状态（不是假设，是已观察到的代码事实）
==================================================

2.4G 已完成的实测能力：
- Go-Back-N 滑动窗口 ARQ（W=8，纯 GBN 严格按序 + 超时持续重发不放弃）
- epoch 会话计数重同步（SLAVE/MASTER 重启后 seq 失步自愈）
- 对称 TDD 双向同时传输
- MAVLink/QGC 验证通过
- 丢包恢复实测通过
- 吞吐：单向 89.21 kbps，双向各 37.23 kbps（目标 ≥2500 B/s 已超额达成）
- 6 个 PC 单测 PASS + 4 环境固件编译 PASS

Radio PHY 解耦【已初步完成，未提交】：
- src/src/custom_radio/phy/radio_phy.h     —— RadioPhy 抽象接口（当前为简化版）
- src/src/custom_radio/phy/phy_sx1281_flrc.{h,cpp} —— SX1281 FLRC 后端实现
- src/src/custom_radio/main.cpp            —— 已改用 gPhy = &phySx1281Flrc，不再直接碰 SX1280Driver

当前 RadioPhy 接口（简化版，字段按此顺序）：
  init(freqMinHz, freqMaxHz) -> bool
  setTxDoneCb(cb)
  setRxDoneCb(cb)
  tx(data, len)
  startRx()
  getLastRssi() -> int16
  getRxBuffer() -> const uint8_t*
RX 状态标志：PHY_RX_OK / PHY_RX_CRC_FAIL / PHY_RX_SYNCWORD_ERROR

注意：当前接口【没有】 standby / setFrequency / setProfile /
getCapabilities / getTiming / poll。这些是 900 后端接入时【需要新增】的
能力，而不是已存在的。任何 Agent 不得假设它们已实现。

部署约定（端口会变，以最新口述为准）：
- A 板（MASTER）= 天空端，接飞控/PX4
- B 板（SLAVE）= 地面端，接 QGC

==================================================
硬件（915M 新板）
==================================================

产品资料直接确认（CONFIRMED）：
MCU: ESP8285
Radio: SX1276
标称频段: 915MHz
回传功率: 50mW
VIN: 3.6~5.5V
天线: IPEX1
尺寸: 11mm × 18mm
焊盘: GND / VIN / TX / RX
BOOT: 板载按键

ExpressLRS 官方 Target（TARGET_DERIVED，非 MEASURED）：
BAYCKRC 900MHz Nano RX
platform: esp8285
firmware: Unified_ESP8285_900_RX
layout: Generic 900.json

Generic 900.json GPIO（TARGET_DERIVED）：
serial_rx=GPIO3  serial_tx=GPIO1
radio_dio0=GPIO4 radio_dio1=GPIO5
radio_miso=GPIO12 radio_mosi=GPIO13
radio_nss=GPIO15  radio_rst=GPIO2  radio_sck=GPIO14
led=GPIO16  button=GPIO0

==================================================
硬件状态分类（强制）
==================================================

CONFIRMED / TARGET_DERIVED / INFERRED / UNKNOWN / MEASURED
禁止把 INFERRED 写成 CONFIRMED。

当前 UNKNOWN 至少包括（登记为 U900-001 ~ U900-011）：
实际 PCB 完整原理图 / 电源 LDO / SX1276 RF 输出路径 /
是否存在外部 PA/LNA / RF switch / BPF 型号 / 匹配网络 /
参考晶振型号 / 实际 TX 功率 / RX-TX 切换时序 /
3.5.3 SX127xDriver 是否适合自定义 GFSK / 最佳 900 PHY /
60B 帧稳定性 / TX-RX turnaround / 高占空比温升。

没有软件可见 power_rxen/power_txen ≠ 可以断言"没有外部 PA"。不得猜测。

==================================================
架构边界
==================================================

COMMON（复用 2.4G 已验证代码，禁止复制一份新的）：
  buffer/byte_fifo, link/frame_codec, link/arq,
  io/command_shell, config/radio_config, diag/radio_stats,
  UART 透明数据, Boot hook, PC 测试工具, MAVLink stub

BACKEND（900 专用，新写）：
  board pin map, radio driver, IRQ, PHY 配置,
  TX/RX 切换, RSSI, packet airtime, turnaround, power

CONDITIONAL COMMON（算法复用，参数重测）：
  TDD scheduler, timeout, guard time, burst 长度, ARQ 超时

TDD 以下才允许知道具体芯片。上层禁止出现 SX127xDriver/SX1280Driver/
GPIO_PIN_DIO0/GPIO_PIN_BUSY/RegIrqFlags 等具体符号。

==================================================
PHY 重要规则
==================================================

SX1276 芯片支持 LoRa/FSK/OOK，但【不得假设】当前 ExpressLRS 3.5.3
SX127xDriver 已经提供适合自定义数传的 GFSK 数据通路。
必须先读真实本地源码 src/lib/SX127xDriver/ 再决定 PHY。
PHY 在源码审计完成前保持 OPEN。
第一目标是稳定打通硬件和 packet TX/RX，不是追求最高速率。

==================================================
V0.1 兼容目标
==================================================

Point-to-Point / Half Duplex / MASTER+SLAVE
UART 115200 8N1（Bring-up 基线）
透明二进制流
goodput >= 2500 B/s aggregate
逻辑帧兼容目标 60 字节（12 头 + 48 payload）
ARQ: Go-Back-N W=8 + piggyback ACK + epoch resync
FHSS/ELRS OTA/Binding/CRSF: NO
RF 数据通路禁止动态内存

60 字节帧必须在 900 PHY 实测后才能确认，不得因理论支持就标 PASS。
如果 60B 不合适，必须提交 CONTRACT_CHANGE_REQUEST，禁止偷偷改通用 frame。

==================================================
开发规则
==================================================

1. 一次只完成一个功能；当前 Gate 未 PASS 不开发下一 Gate。
2. 开始修改前必须阅读真实本地源码，不知道 API 就请求源码，禁止编造。
3. 硬件不知道保持 UNKNOWN。
4. 不能用 ARQ 掩盖 PHY 错误，不能用 retry 掩盖 IRQ/timing 错误。
5. 不得进行无关重构。
6. 优先 adapter/wrapper，不得大改上游 ExpressLRS 源码。
7. 不得复制一套新的 UART/Frame/ARQ，除非有明确技术原因。
8. 公共接口必须改变时先提交 CONTRACT_CHANGE_REQUEST。
9. 每个功能必须有测试，测试要给出：接线/电压/天线/烧哪个固件/执行命令/正常输出/PASS 标准/失败含义。

==================================================
每个 Agent 交付格式（HANDOFF）
==================================================

必须输出：
HANDOFF VERSION
BASELINE
TASK
RESULT: PASS / FAIL / BLOCKED
FILES_READ
FILES_CHANGED
PUBLIC_API
IMPLEMENTED
NOT_IMPLEMENTED
BUILD_COMMAND
TEST_PROCEDURE
EXPECTED_RESULT
ACTUAL_RESULT
FAILURE_MEANING
FACTS_ADDED
MEASURED
ASSUMPTIONS
UNKNOWNS
KNOWN_ISSUES
2400_REGRESSION: PASS / FAIL / NOT_REQUIRED
DO_NOT_CHANGE
NEXT_AGENT_INPUT

若 Agent 改了 Frame/ARQ/UART/Config/Diag/APP/Build common flags，
则 2400_REGRESSION=PASS 是合并的强制条件。
```

## 使用方式

每个新网页智能体第一条必须贴：

```text
① R900_MASTER_CONTEXT（本文件）
② R900_PROJECT_CONTRACT
③ R900_HARDWARE_FACTS
④ 上一个 Agent 的 HANDOFF
⑤ 当前 Agent 自己的 Task Prompt
```

传冻结状态，不传聊天历史。
