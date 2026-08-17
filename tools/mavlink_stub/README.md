# MAVLink Stub 操作文档(模拟飞控)

> 用途:无真实飞控时,用 PC 模拟一个 MAVLink 飞控,验证「A 板(MASTER)→ 无线 → B 板(SLAVE)→ QGC」整条透明链路。

## 1. 硬件部署(已确认)

```text
┌──────────┬────────────────────────┬────────┬─────────────────────────────────────────────┐
│   角色   │          板子          │ COM 口 │                  命令/操作                  │
├──────────┼────────────────────────┼────────┼─────────────────────────────────────────────┤
│ 模拟飞控 │ A 板(MASTER,天空端)   │ COM32  │ 跑 mavlink_stub.py(见下)                   │
├──────────┼────────────────────────┼────────┼─────────────────────────────────────────────┤
│ 地面站   │ B 板(SLAVE,地面端)    │ COM22  │ QGC → Comm Links → Serial → COM22 / 115200 │
└──────────┴────────────────────────┴────────┴─────────────────────────────────────────────┘
```

- A 板 = MASTER(天空端),接模拟飞控(stub)。
- B 板 = SLAVE(地面端),接 QGC。
- 两块板子都已烧录,处于透明 DATA/LINK 模式,应用 UART 波特率 115200。

## 2. 前置检查(重要)

跑 stub 前必须确认端口不被占用,否则会 `PermissionError`:

- **COM22 空闲**:QGC 没在占用 COM22(先在 QGC 里断开/删掉那条 Serial link)。
- **COM32 空闲**:没有别的进程(串口助手/另一个 stub)占着 COM32。

## 3. 启动步骤

### 第 1 步:启动模拟飞控(stub,接 A 板 COM32)

```bash
cd C:\github\ExpressLRS
python -u tools/mavlink_stub/mavlink_stub.py --port COM32 --baud 115200
```

stub 会持续发 HEARTBEAT + 遥测(ATTITUDE 1Hz / GPS 2Hz / VFR_HUD 2Hz)。

### 第 2 步:启动 QGC 连地面端(B 板 COM22)

1. 启动 QGC。
2. `Application Settings → Comm Links → Add`。
3. 类型 `Serial`,端口 `COM22`,波特率 `115200`。
4. Connect。

### 第 3 步:验证

QGC 里应出现 **sysid=1 的载具**,姿态在动(ATTITUDE),GPS/VFR_HUD 遥测在更新。这证明 stub → A 板 → 无线 → B 板 → QGC 整条链路双向透明。

## 4. 可选参数

| 参数 | 默认 | 说明 |
| --- | --- | --- |
| `--port` | (必填) | 串口,接 A 板就是 `COM32` |
| `--baud` | 115200 | 应用 UART 波特率 |
| `--sysid` | 1 | 模拟飞控系统 ID |
| `--compid` | 1 | 模拟飞控组件 ID(autopilot=1) |
| `--autopilot` | px4 | `px4` 走 QGC 的 PX4 路径;`generic` 走通用路径 |
| `--param-rate` | 10 | PARAM_VALUE 发送速率(msg/s) |
| `--quiet` | off | 减少控制台日志 |

示例:

```bash
# 标准 PX4 载具
python -u tools/mavlink_stub/mavlink_stub.py --port COM32 --baud 115200

# 指定 sysid + 静默
python -u tools/mavlink_stub/mavlink_stub.py --port COM32 --baud 115200 --sysid 2 --quiet
```

## 5. 停止

- stub 窗口按 `Ctrl+C`(SIGINT/SIGTERM 都会优雅关闭串口)。
- QGC 里断开 Serial link,再删掉,避免下次占用 COM22。

## 6. 常见问题

| 现象 | 原因/解决 |
| --- | --- |
| `PermissionError: could not open port 'COM32'` | COM32 被占用;关掉占用的进程 |
| QGC 看不到载具 | 确认 QGC 连的是 COM22、波特率 115200;确认 A/B 板都在 DATA/LINK 模式 |
| 载具出现但姿态不动 | 确认没加 `--quiet` 前的日志正常;查 stub 控制台是否在持续打印 |
