# R900-A00 HANDOFF

```text
HANDOFF VERSION: 1.0

BASELINE:
  2400_BASELINE_COMMIT = 3c9867a5d7e352e68fe37a9effb7f09ca3a8344c
  tag    = bayckrc-2400-stable-v1
  branch = archive/bayckrc-2400-stable
  当前工作分支 = bayckrc-ground-mavlink

TASK:
  R900-A00 冻结与架构：确认 2.4G 基线 + 处理未提交 PHY 解耦 + 审核契约文档 + 回归。

RESULT: PASS

FILES_READ:
  src/src/custom_radio/main.cpp
  src/src/custom_radio/phy/radio_phy.h
  src/src/custom_radio/phy/phy_sx1281_flrc.{h,cpp}
  src/targets/custom_radio.ini
  src/lib/（确认 SX127xDriver/ 与 FSKRadioLib/FSK_SX127x 存在）
  docs/09-进度摘要.md

FILES_CHANGED:
  src/src/custom_radio/phy/radio_phy.h        （纠正 PHY OPEN 表述，去掉 gfsk 预设）
  docs/09-进度摘要.md                          （PHY 记录 + 纠正 gfsk）
  docs/r900/（R900_MASTER_CONTEXT / PROJECT_CONTRACT / HARDWARE_FACTS /
             REGRESSION_PLAN / r900-a00~a09 任务书，共 14 文件）
  src/src/custom_radio/main.cpp               （已由前置工作完成 PHY 解耦）
  src/src/custom_radio/phy/phy_sx1281_flrc.*  （已由前置工作完成）
  tools/mavlink_stub/mavlink_stub.py          （姿态固定水平 + 1Hz）

PUBLIC_API:
  RadioPhy（radio_phy.h）：init / setTxDoneCb / setRxDoneCb / tx / startRx /
  getLastRssi / getRxBuffer。RX 状态 PHY_RX_OK/CRC_FAIL/SYNCWORD_ERROR。
  注：当前为【简化版】，尚无 standby/setFrequency/getCapabilities/getTiming/poll。

IMPLEMENTED:
  2.4G PHY 解耦（gPhy 接口）已作为基线提交。
  R900 母提示词/契约/硬件事实/回归计划 + A00~A09 任务书已就绪。

NOT_IMPLEMENTED:
  900 backend 代码（phy_sx1276_*）。PHY 未定，禁止预设 GFSK。

BUILD_COMMAND:
  export PATH="/c/develop/MinGW/w64devkit/bin:$PATH"
  cd src && pio run -e BAYCKRC_FLRC_RADIO_TX -e BAYCKRC_FLRC_RADIO_RX \
    -e BAYCKRC_FLRC_RADIO_MASTER -e BAYCKRC_FLRC_RADIO_SLAVE

TEST_PROCEDURE:
  6 个 PC 单测 + 4 环境固件编译（见 R900_REGRESSION_PLAN）。

EXPECTED_RESULT: 全 PASS
ACTUAL_RESULT:   全 PASS（6 单测 ALL PASSED，4 环境 SUCCESS）

FAILURE_MEANING: 任一回归失败则不得开始 900 RF。

FACTS_ADDED:
  src/lib/SX127xDriver/ 存在（SX127x.cpp/.h, SX127xHal, SX127xRegs.h）。
  src/lib/FSKRadioLib/FSK_SX127x.cpp / FSK_SX127X.h 存在（FSK 代码，A01 审计重点）。
  src/lib/LR1121Driver 存在（LR1121 GFSK，非本项目目标，但可参考）。

MEASURED:
  2.4G 四环境 RAM/Flash 未超限（SLAVE RAM 39.7% / Flash 27.3%）。

ASSUMPTIONS:
  915M 板 = ESP8285 + SX1276（CONFIRMED），GPIO 来自 Generic 900.json（TARGET_DERIVED）。

UNKNOWNS:
  U900-001 ~ U900-011（见 R900_HARDWARE_FACTS.md），A01/A04/A09 逐步升级。

KNOWN_ISSUES:
  工作树仍有 2 个未跟踪用户文档：tools/mavlink_stub/README.md、操作指南.md。
  它们不属于 2.4G 代码基线，未纳入本次冻结提交。

2400_REGRESSION: PASS

DO_NOT_CHANGE:
  phy_sx1281_flrc 后端行为 / frame_codec / arq / command_shell / radio_config /
  radio_stats / UART 透明路径（除非 CONTRACT_CHANGE_REQUEST）。

NEXT_AGENT_INPUT:
  → R900-A01 SX127xDriver 源码审计（见 r900-a01-sx1276-driver-audit.md）。
  审计对象含 SX127xDriver + FSKRadioLib/FSK_SX127x。PHY 审计完成前保持 OPEN。
```
