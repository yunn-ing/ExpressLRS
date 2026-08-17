# R900-A08：MAVLink / QGC（MAVLink Transparency Integration Engineer）

> 前置：A07 PASS。不得解析或改写 MAVLink，Radio 保持 binary transparent。

## 任务

复用现有 `tools/mavlink_stub/`（mavlink_stub.py / mavlink_send_cmd.py），不改 QGC 产品代码。

对 QGC 来说，915M 最终仍然只是「115200 transparent serial stream」。

## 测试拓扑

```text
MAVLink Stub / PX4
       ↓ UART
915M MASTER
       ↓ RF
915M SLAVE
       ↓ UART
QGroundControl
```

## 验证

```text
HEARTBEAT / ATTITUDE / GPS / PARAM / PING / COMMAND_LONG / COMMAND_ACK / MISSION
```

最终 QGC：Vehicle visible、SYSID 正确、Telemetry live、Command 双向、Mission 双向。

之后接真实 PX4：姿态/GPS/参数/命令双向正常。

## 记录

goodput / RTT average / RTT p95 / timeouts / retries / RSSI / FIFO highwater。

## HANDOFF

2400_REGRESSION = NOT_REQUIRED（未改固件公共代码；仅用现有 stub 工具）。
