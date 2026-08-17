# R900_REGRESSION_PLAN（2.4G 冻结与回归计划）

> 2.4G 是 FROZEN / REGRESSION REFERENCE。任何改公共代码的 900 Agent 都必须保证 2400_REGRESSION=PASS。

---

## 1. 冻结步骤（R900-A00 先做）

1. 确认当前真实 HEAD：
   ```bash
   git status
   git rev-parse HEAD
   git log --oneline -5
   ```
2. 确认当前 2.4G 基线真实可用：跑第 2 节回归，全 PASS。
3. 打 tag + 建 archive 分支：
   ```bash
   git tag bayckrc-2400-stable-v1
   git branch archive/bayckrc-2400-stable
   ```
4. 记录 `2400_BASELINE_COMMIT`（真实 commit，不猜）。

> 当前工作树有【未提交】的 PHY 解耦改动（main.cpp 修改 + src/src/custom_radio/phy/ 新增）。
> R900-A00 必须先决定：这套 PHY 解耦是作为 2.4G 基线的一部分提交，还是作为 900 项目的第一步。
> 未提交的改动不应在"冻结"后遗留，否则回归基线不干净。

## 2. 2.4G 回归基线（必须全 PASS）

### PC 单测（6 个）
```bash
export PATH="/c/develop/MinGW/w64devkit/bin:$PATH"
cd src/src/custom_radio/link
gcc -o test_arq test_arq.c arq.c frame_codec.c && ./test_arq.exe
gcc -o test_frame_codec test_frame_codec.c frame_codec.c && ./test_frame_codec.exe
# 另有 buffer/config/io/diag 目录下各自 test_*.c
```

### 固件编译（4 环境）
```bash
cd src
pio run -e BAYCKRC_FLRC_RADIO_TX -e BAYCKRC_FLRC_RADIO_RX -e BAYCKRC_FLRC_RADIO_MASTER -e BAYCKRC_FLRC_RADIO_SLAVE
```

## 3. 2400_REGRESSION 判定

| Agent 是否改了公共层 | 字段 |
|---------------------|------|
| 只改 900 后端（board/phy/driver），未动公共层 | NOT_REQUIRED |
| 改了 Frame/ARQ/UART/Config/Diag/APP/Build common flags | 必须 PASS |
| 回归 FAIL | 代码不得合并 |

公共层清单（改动即触发强制回归）：
buffer/byte_fifo, link/frame_codec, link/arq, io/command_shell,
config/radio_config, diag/radio_stats, main.cpp 的 UART/Command 路径,
custom_radio.ini 的 build 公共段, phy/radio_phy.h 接口。

## 4. 合并原则

```text
900 功能 PASS + 2400 回归 PASS → 允许 Merge
否则 → 不允许 Merge
```
