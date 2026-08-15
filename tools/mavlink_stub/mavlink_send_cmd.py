#!/usr/bin/env python3
"""
mavlink_send_cmd.py
从当前电脑（B 板 / SLAVE 侧）主动发送 MAVLink 命令，通过透明 RF 链路到达 A 板侧，
并打印收到的应答/遥测。用于验证「当前电脑 → B 板 → RF → A 板 → 对端」这条命令通道。

用法:
  python -u tools/mavlink_stub/mavlink_send_cmd.py --port COM32 --baud 115200

对端（A 板侧，另一台电脑）需有应答方:
  - 跑 mavlink_stub.py（模拟飞控），或
  - 接真实 PX4 飞控。

发送的命令:
  PING, PARAM_REQUEST_LIST, PARAM_REQUEST_READ, COMMAND_LONG(REQUEST_AUTOPILOT_CAPABILITIES)
"""

import os
os.environ.setdefault("MAVLINK20", "1")

import argparse
import sys
import time

try:
    from pymavlink import mavutil
except ImportError:
    print("ERROR: 缺少 pymavlink，请 `python -m pip install pymavlink pyserial`", file=sys.stderr)
    raise SystemExit(2)


def parse_args():
    p = argparse.ArgumentParser(description="从当前电脑发 MAVLink 命令验证透明链路")
    p.add_argument("--port", default="COM32", help="当前电脑上 B 板的串口 (default: COM32)")
    p.add_argument("--baud", type=int, default=115200)
    p.add_argument("--target-sysid", type=int, default=1, help="对端飞控 sysid (default: 1)")
    p.add_argument("--target-compid", type=int, default=1, help="对端飞控 compid (default: 1)")
    p.add_argument("--duration", type=float, default=8.0, help="监听应答时长 s (default: 8)")
    return p.parse_args()


def main():
    args = parse_args()
    tgt_sys = args.target_sysid
    tgt_comp = args.target_compid

    print(f"[OPEN] {args.port} @ {args.baud} 8N1, MAVLink2, 我方 sysid=255 compid=190")
    m = mavutil.mavlink_connection(
        args.port, baud=args.baud, source_system=255, source_component=190
    )

    # 等对端链路稳定
    time.sleep(1.0)

    print(f"[TX] PING (target_system={tgt_sys})")
    m.mav.ping_send(int(time.time() * 1e6), 1, tgt_sys, tgt_comp)

    time.sleep(0.5)
    print(f"[TX] PARAM_REQUEST_LIST (target_system={tgt_sys})")
    m.mav.param_request_list_send(tgt_sys, tgt_comp)

    time.sleep(0.5)
    print(f"[TX] PARAM_REQUEST_READ TEST_FLOAT")
    m.mav.param_request_read_send(tgt_sys, tgt_comp, b"TEST_FLOAT", -1)

    time.sleep(0.5)
    req_msg = getattr(mavutil.mavlink, "MAV_CMD_REQUEST_MESSAGE", 512)
    autopilot_version_msgid = getattr(mavutil.mavlink, "MAVLINK_MSG_ID_AUTOPILOT_VERSION", 148)
    print(f"[TX] COMMAND_LONG REQUEST_MESSAGE(AUTOPILOT_VERSION)")
    m.mav.command_long_send(
        tgt_sys, tgt_comp,
        req_msg, 0,
        autopilot_version_msgid, 0, 0, 0, 0, 0, 0,
    )

    print(f"[RX] 监听 {args.duration}s ...")
    t0 = time.time()
    seen = {}
    while time.time() - t0 < args.duration:
        msg = m.recv_match(blocking=False)
        if msg is not None and msg.get_type() != "BAD_DATA":
            t = msg.get_type()
            seen[t] = seen.get(t, 0) + 1
            # 只对首次出现的类型打印详情
            if seen[t] == 1:
                src = msg.get_srcSystem()
                extra = ""
                if t == "PING":
                    extra = f"seq={msg.seq}"
                elif t == "PARAM_VALUE":
                    extra = f"{msg.param_id}={msg.param_value:.4f}"
                elif t == "COMMAND_ACK":
                    extra = f"command={msg.command} result={msg.result}"
                print(f"  RX {t:16s} sysid={src} {extra}")
        time.sleep(0.001)

    print("--- 应答统计 ---")
    if not seen:
        print("  未收到任何应答。请确认 A 板侧对端有 stub/飞控在跑，且两端波特率都是 115200。")
    else:
        for t, n in sorted(seen.items()):
            print(f"  {t:16s} x{n}")
    m.close()


if __name__ == "__main__":
    main()
