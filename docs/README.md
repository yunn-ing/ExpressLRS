# BAYCKRC-FLRC-DATALINK 项目文档

项目基线文档。本目录是项目唯一权威基线，后续所有智能体（Agent）必须以本目录为准。

> ⚠️ **基线约束**：如果后续智能体的行为与本目录冲突，**必须先报告，不能自己改方向**。

## 文档索引

| 文件 | 内容 |
|------|------|
| [01-项目定义.md](01-项目定义.md) | 项目重新定义、产品需求冻结、串口/吞吐/FLRC 策略 |
| [02-硬件真值表.md](02-硬件真值表.md) | 硬件真值、GPIO 真值、UNKNOWN 清单（含存疑项） |
| [03-软件架构.md](03-软件架构.md) | 软件总体架构、代码目录冻结、层级规则 |
| [04-协议设计.md](04-协议设计.md) | RF Frame、CRC、TDD、ARQ、FIFO |
| [05-串口命令.md](05-串口命令.md) | 串口模式、命令集、Diagnostics |
| [06-测试路线.md](06-测试路线.md) | 测试总路线、测试设备、阶段测试 |
| [07-多智能体机制.md](07-多智能体机制.md) | 合作机制、母提示词、Agent 交接格式 |
| [08-开发顺序.md](08-开发顺序.md) | 开发执行顺序（冻结） |
| [agents/](agents/) | Agent 0~9 任务书 |

## 信息可信度标记约定

所有硬件/事实信息必须明确标注其可信度等级：

| 标记 | 含义 |
|------|------|
| `CONFIRMED` | 已由实物/资料明确 |
| `TARGET-DERIVED` | 来自能正常运行的固件 Target |
| `INFERRED` | 合理推断 |
| `UNKNOWN` | 还没有证据（**存疑**） |
| `MEASURED` | 我们自己实际测出来 |

> 凡标注 `UNKNOWN` 或 `TARGET-DERIVED` 的条目，都是**存疑项**，必须在开发对应阶段通过实测确认后，才能升级为 `MEASURED` / `CONFIRMED`。

## 当前存疑项速览（重要）

> ⚠️ **策略说明（无逻辑分析仪版）**：当前测试人员没有逻辑分析仪，因此本项目**不依赖逻辑分析仪作为开发前置条件**。UNKNOWN 硬件信息**不再阻塞开发**——通过「软件自观测 + 双机端到端验证」绕过。GPIO9/10 极性保持 UNKNOWN，所有 PA/LNA 切换经 ExpressLRS RFAMP HAL。详见 [06-测试路线.md](06-测试路线.md)。

以下条目目前**没有实测证据**，按「三阶段认证」逐步升级（TARGET-DERIVED → FUNCTIONALLY VERIFIED → ELECTRICALLY MEASURED），不能直接当作结论：

1. RFX2401C / RFX24C01 的最终准确型号（当前 HIGH CONFIDENCE，未 CONFIRMED）
2. RXEN / TXEN 的**有效电平**（HIGH 还是 LOW 有效）—— 软件推导为高电平有效，但需实测
3. RXEN / TXEN 切换所需的 guard time
4. Standby 状态下的 RXEN/TXEN 正确组合
5. PA 供电电压（3.3V 还是直接 VIN）
6. 3.3V LDO 型号及最大持续电流
7. BPF 型号及带宽
8. RF 匹配网络
9. SX1281 参考时钟具体结构
10. 最大持续 TX duty cycle 与 100mW 实际温升

完整清单见 [02-硬件真值表.md](02-硬件真值表.md)。
