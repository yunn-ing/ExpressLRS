#!/usr/bin/env python3
"""
mavlink_stub.py
A small MAVLink 2 autopilot/vehicle stub for testing a transparent serial radio link.

Typical Windows topology:

    QGroundControl
        |
      COM32
        |
    Radio A (MASTER)
        ))))  FLRC transparent link  ((((
    Radio B (SLAVE)
        |
      COM7
        |
    mavlink_stub.py

Important:
- QGC opens COM32.
- This script opens the OTHER radio port (COM7, the SLAVE side).
- Both radios must be in transparent DATA/LINK mode at the same UART baud (115200).
- The radio firmware must NOT parse MAVLink.

Implemented test-facing MAVLink features:
- HEARTBEAT / basic telemetry streaming
- PARAM_REQUEST_LIST / PARAM_REQUEST_READ / PARAM_SET / PARAM_VALUE
- COMMAND_LONG -> COMMAND_ACK
- Basic AUTOPILOT_VERSION response
- Mission upload/download/clear using MISSION_* / MISSION_ITEM_INT
- PING reply
- Simple SET_MODE handling

This is a protocol test stub, not a PX4 flight controller emulator.
"""

import os

# Force MAVLink 2 before importing pymavlink.
os.environ.setdefault("MAVLINK20", "1")

import argparse
import math
import signal
import sys
import time
from collections import OrderedDict, deque
from dataclasses import dataclass
from typing import Dict, Optional

try:
    from pymavlink import mavutil
except ImportError:
    print(
        "ERROR: pymavlink is not installed.\n"
        "Install it with:\n"
        "  py -m pip install pymavlink pyserial",
        file=sys.stderr,
    )
    raise SystemExit(2)


def now_us() -> int:
    return int(time.time() * 1_000_000)


def monotonic_ms(start_monotonic: float) -> int:
    return int((time.monotonic() - start_monotonic) * 1000) & 0xFFFFFFFF


def decode_param_id(value) -> str:
    if isinstance(value, bytes):
        value = value.split(b"\x00", 1)[0].decode("ascii", errors="ignore")
    else:
        value = str(value).split("\x00", 1)[0]
    return value.strip()


@dataclass
class MissionItem:
    seq: int
    frame: int
    command: int
    current: int
    autocontinue: int
    param1: float
    param2: float
    param3: float
    param4: float
    x: int
    y: int
    z: float
    mission_type: int = 0


class MavlinkStub:
    def __init__(
        self,
        port: str,
        baud: int,
        sysid: int,
        compid: int,
        autopilot_name: str,
        param_rate_hz: float,
        quiet: bool,
    ):
        self.port_name = port
        self.baud = baud
        self.sysid = sysid
        self.compid = compid
        self.param_rate_hz = max(1.0, param_rate_hz)
        self.quiet = quiet
        self.running = True
        self.start_monotonic = time.monotonic()

        if autopilot_name == "px4":
            self.autopilot = mavutil.mavlink.MAV_AUTOPILOT_PX4
        else:
            self.autopilot = mavutil.mavlink.MAV_AUTOPILOT_GENERIC

        self.vehicle_type = mavutil.mavlink.MAV_TYPE_QUADROTOR
        self.system_status = mavutil.mavlink.MAV_STATE_STANDBY
        self.armed = False
        self.custom_mode = 0

        # Static test location: roughly Beijing; it only exists to give QGC
        # valid-looking position telemetry.
        self.lat_deg = 39.9042
        self.lon_deg = 116.4074
        self.alt_m = 50.0
        self.heading_deg = 90.0

        # A deliberately small parameter table. It is enough to verify the
        # standard parameter microservice without pretending to be full PX4.
        self.params = OrderedDict([
            ("MAV_SYS_ID",      [float(sysid), mavutil.mavlink.MAV_PARAM_TYPE_INT32]),
            ("TEST_FLOAT",      [1.2345,       mavutil.mavlink.MAV_PARAM_TYPE_REAL32]),
            ("TEST_INT",        [42.0,         mavutil.mavlink.MAV_PARAM_TYPE_INT32]),
            ("RADIO_RATE",      [115200.0,     mavutil.mavlink.MAV_PARAM_TYPE_INT32]),
            ("LINK_PROFILE",    [0.0,          mavutil.mavlink.MAV_PARAM_TYPE_INT32]),
            ("SIM_BAT_V",       [16.2,         mavutil.mavlink.MAV_PARAM_TYPE_REAL32]),
            ("SIM_LAT",         [self.lat_deg, mavutil.mavlink.MAV_PARAM_TYPE_REAL32]),
            ("SIM_LON",         [self.lon_deg, mavutil.mavlink.MAV_PARAM_TYPE_REAL32]),
            ("SIM_ALT",         [self.alt_m,   mavutil.mavlink.MAV_PARAM_TYPE_REAL32]),
            ("SIM_HEADING",     [self.heading_deg, mavutil.mavlink.MAV_PARAM_TYPE_REAL32]),
        ])
        self.param_names = list(self.params.keys())
        self.param_queue = deque()
        self.next_param_send = 0.0

        self.mission: Dict[int, MissionItem] = {}
        self.mission_upload_expected = 0
        self.mission_upload_type = getattr(
            mavutil.mavlink, "MAV_MISSION_TYPE_MISSION", 0
        )
        self.mission_upload_from_sys = 255
        self.mission_upload_from_comp = 0

        self.stats = {
            "rx_messages": 0,
            "tx_heartbeat": 0,
            "tx_telemetry": 0,
            "param_requests": 0,
            "param_sets": 0,
            "commands": 0,
            "mission_uploads": 0,
            "mission_downloads": 0,
            "parse_errors": 0,
        }

        print(f"[OPEN] {port} @ {baud} 8N1, MAVLink2, SYSID={sysid}, COMPID={compid}")
        self.master = mavutil.mavlink_connection(
            port,
            baud=baud,
            source_system=sysid,
            source_component=compid,
            autoreconnect=True,
        )
        print("[READY] MAVLink stub running. Press Ctrl+C to stop.")

    def log(self, text: str):
        if not self.quiet:
            print(text, flush=True)

    def base_mode(self) -> int:
        mode = mavutil.mavlink.MAV_MODE_FLAG_CUSTOM_MODE_ENABLED
        if self.armed:
            mode |= mavutil.mavlink.MAV_MODE_FLAG_SAFETY_ARMED
        return mode

    # ---------- TX helpers ----------

    def send_heartbeat(self):
        self.master.mav.heartbeat_send(
            self.vehicle_type,
            self.autopilot,
            self.base_mode(),
            self.custom_mode,
            self.system_status,
            3,
        )
        self.stats["tx_heartbeat"] += 1

    def send_sys_status(self):
        # Keep fields intentionally simple. voltage_battery is in mV,
        # current_battery in cA, battery_remaining in %.
        self.master.mav.sys_status_send(
            0,       # onboard_control_sensors_present
            0,       # onboard_control_sensors_enabled
            0,       # onboard_control_sensors_health
            100,     # load: 10.0%
            16200,   # battery mV
            120,     # current cA = 1.2 A
            85,      # battery remaining %
            0,       # drop_rate_comm
            0,       # errors_comm
            0, 0, 0, 0,
        )
        self.stats["tx_telemetry"] += 1

    def send_attitude(self):
        t_ms = monotonic_ms(self.start_monotonic)
        phase = (time.monotonic() - self.start_monotonic) * 0.25
        roll = math.radians(2.0) * math.sin(phase)
        pitch = math.radians(1.0) * math.cos(phase)
        yaw = math.radians(self.heading_deg)
        self.master.mav.attitude_send(
            t_ms,
            roll,
            pitch,
            yaw,
            0.0,
            0.0,
            0.0,
        )
        self.stats["tx_telemetry"] += 1

    def send_gps(self):
        lat = int(self.lat_deg * 1e7)
        lon = int(self.lon_deg * 1e7)
        alt_mm = int(self.alt_m * 1000)
        cog = int((self.heading_deg % 360.0) * 100)
        self.master.mav.gps_raw_int_send(
            now_us(),
            3,          # 3D fix
            lat,
            lon,
            alt_mm,
            80,         # eph cm-ish legacy field
            120,        # epv
            0,          # velocity cm/s
            cog,
            14,         # satellites
        )
        self.stats["tx_telemetry"] += 1

    def send_global_position(self):
        t_ms = monotonic_ms(self.start_monotonic)
        lat = int(self.lat_deg * 1e7)
        lon = int(self.lon_deg * 1e7)
        alt_mm = int(self.alt_m * 1000)
        rel_alt_mm = int(10.0 * 1000)
        hdg = int((self.heading_deg % 360.0) * 100)
        self.master.mav.global_position_int_send(
            t_ms,
            lat,
            lon,
            alt_mm,
            rel_alt_mm,
            0, 0, 0,
            hdg,
        )
        self.stats["tx_telemetry"] += 1

    def send_vfr_hud(self):
        self.master.mav.vfr_hud_send(
            0.0,                    # airspeed
            0.0,                    # groundspeed
            int(self.heading_deg),  # heading
            0,                      # throttle
            self.alt_m,
            0.0,                    # climb
        )
        self.stats["tx_telemetry"] += 1

    def send_autopilot_version(self):
        caps = 0
        for name in (
            "MAV_PROTOCOL_CAPABILITY_PARAM_FLOAT",
            "MAV_PROTOCOL_CAPABILITY_MISSION_FLOAT",
            "MAV_PROTOCOL_CAPABILITY_MISSION_INT",
            "MAV_PROTOCOL_CAPABILITY_COMMAND_INT",
            "MAV_PROTOCOL_CAPABILITY_MAVLINK2",
        ):
            caps |= int(getattr(mavutil.mavlink, name, 0))

        try:
            self.master.mav.autopilot_version_send(
                caps,
                0x01000000,   # flight_sw_version
                0,
                0,
                0,
                bytes(8),
                bytes(8),
                bytes(8),
                0,
                0,
                0x4252464C52430001,  # arbitrary test UID
            )
            self.log("[TX] AUTOPILOT_VERSION")
        except (TypeError, AttributeError) as exc:
            self.log(f"[WARN] AUTOPILOT_VERSION not sent: {exc}")

    def send_command_ack(self, command: int, result: int):
        # command_ack_send has MAVLink2 extension fields in newer dialects;
        # the two core arguments remain command and result.
        self.master.mav.command_ack_send(command, result)

    # ---------- Parameter protocol ----------

    def queue_all_params(self):
        self.param_queue.clear()
        for index in range(len(self.param_names)):
            self.param_queue.append(index)
        self.next_param_send = time.monotonic()

    def send_param_by_index(self, index: int):
        if not (0 <= index < len(self.param_names)):
            return
        name = self.param_names[index]
        value, ptype = self.params[name]
        self.master.mav.param_value_send(
            name.encode("ascii"),
            float(value),
            int(ptype),
            len(self.param_names),
            index,
        )

    def service_param_queue(self):
        if not self.param_queue:
            return
        now = time.monotonic()
        if now < self.next_param_send:
            return
        index = self.param_queue.popleft()
        self.send_param_by_index(index)
        self.next_param_send = now + 1.0 / self.param_rate_hz

    def handle_param_request_read(self, msg):
        self.stats["param_requests"] += 1
        index = int(msg.param_index)
        if 0 <= index < len(self.param_names):
            self.send_param_by_index(index)
            return

        name = decode_param_id(msg.param_id)
        if name in self.params:
            self.send_param_by_index(self.param_names.index(name))
        else:
            self.log(f"[PARAM] unknown request: {name!r}")

    def handle_param_set(self, msg):
        self.stats["param_sets"] += 1
        name = decode_param_id(msg.param_id)
        if name not in self.params:
            self.log(f"[PARAM] SET unknown: {name!r}")
            return

        old_type = self.params[name][1]
        value = float(msg.param_value)

        if old_type in (
            mavutil.mavlink.MAV_PARAM_TYPE_INT8,
            mavutil.mavlink.MAV_PARAM_TYPE_UINT8,
            mavutil.mavlink.MAV_PARAM_TYPE_INT16,
            mavutil.mavlink.MAV_PARAM_TYPE_UINT16,
            mavutil.mavlink.MAV_PARAM_TYPE_INT32,
            mavutil.mavlink.MAV_PARAM_TYPE_UINT32,
        ):
            value = float(int(round(value)))

        self.params[name][0] = value

        if name == "MAV_SYS_ID":
            # Do not change the active MAVLink source-system ID at runtime;
            # this parameter is only a protocol exercise.
            pass
        elif name == "SIM_LAT":
            self.lat_deg = value
        elif name == "SIM_LON":
            self.lon_deg = value
        elif name == "SIM_ALT":
            self.alt_m = value
        elif name == "SIM_HEADING":
            self.heading_deg = value % 360.0

        self.send_param_by_index(self.param_names.index(name))
        self.log(f"[PARAM] {name} <- {value}")

    # ---------- Mission protocol ----------

    def send_mission_count(self, target_system: int, target_component: int):
        count = len(self.mission)
        # mission_type is a MAVLink2 extension in common.xml, so the
        # three core fields work across pymavlink versions.
        self.master.mav.mission_count_send(
            target_system,
            target_component,
            count,
        )

    def request_mission_item(self, seq: int):
        self.master.mav.mission_request_int_send(
            self.mission_upload_from_sys,
            self.mission_upload_from_comp,
            seq,
        )

    def send_mission_ack(self, target_system: int, target_component: int, result: int):
        self.master.mav.mission_ack_send(
            target_system,
            target_component,
            result,
        )

    def handle_mission_count(self, msg):
        count = int(msg.count)
        self.mission_upload_expected = count
        self.mission_upload_type = int(
            getattr(msg, "mission_type", getattr(mavutil.mavlink, "MAV_MISSION_TYPE_MISSION", 0))
        )
        self.mission_upload_from_sys = int(msg.get_srcSystem())
        self.mission_upload_from_comp = int(msg.get_srcComponent())
        self.mission = {}

        self.log(f"[MISSION] upload start: count={count}")

        if count == 0:
            self.send_mission_ack(
                self.mission_upload_from_sys,
                self.mission_upload_from_comp,
                mavutil.mavlink.MAV_MISSION_ACCEPTED,
            )
            self.stats["mission_uploads"] += 1
        else:
            self.request_mission_item(0)

    def handle_mission_item_int(self, msg):
        seq = int(msg.seq)
        item = MissionItem(
            seq=seq,
            frame=int(msg.frame),
            command=int(msg.command),
            current=int(msg.current),
            autocontinue=int(msg.autocontinue),
            param1=float(msg.param1),
            param2=float(msg.param2),
            param3=float(msg.param3),
            param4=float(msg.param4),
            x=int(msg.x),
            y=int(msg.y),
            z=float(msg.z),
            mission_type=int(
                getattr(msg, "mission_type", getattr(mavutil.mavlink, "MAV_MISSION_TYPE_MISSION", 0))
            ),
        )
        self.mission[seq] = item
        self.log(f"[MISSION] RX item {seq}/{self.mission_upload_expected - 1}")

        next_seq = seq + 1
        if len(self.mission) >= self.mission_upload_expected:
            self.send_mission_ack(
                int(msg.get_srcSystem()),
                int(msg.get_srcComponent()),
                mavutil.mavlink.MAV_MISSION_ACCEPTED,
            )
            self.stats["mission_uploads"] += 1
            self.log(f"[MISSION] upload complete: {len(self.mission)} items")
        elif next_seq < self.mission_upload_expected:
            self.request_mission_item(next_seq)

    def handle_mission_request_list(self, msg):
        self.stats["mission_downloads"] += 1
        self.send_mission_count(
            int(msg.get_srcSystem()),
            int(msg.get_srcComponent()),
        )
        self.log(f"[MISSION] download requested: {len(self.mission)} items")

    def handle_mission_request_int(self, msg):
        seq = int(msg.seq)
        item = self.mission.get(seq)
        if item is None:
            self.log(f"[MISSION] requested missing item seq={seq}")
            return

        self.master.mav.mission_item_int_send(
            int(msg.get_srcSystem()),
            int(msg.get_srcComponent()),
            item.seq,
            item.frame,
            item.command,
            item.current,
            item.autocontinue,
            item.param1,
            item.param2,
            item.param3,
            item.param4,
            item.x,
            item.y,
            item.z,
        )

    def handle_mission_clear_all(self, msg):
        self.mission.clear()
        self.send_mission_ack(
            int(msg.get_srcSystem()),
            int(msg.get_srcComponent()),
            mavutil.mavlink.MAV_MISSION_ACCEPTED,
        )
        self.log("[MISSION] cleared")

    # ---------- Incoming message dispatcher ----------

    def message_for_us(self, msg) -> bool:
        target_system = getattr(msg, "target_system", 0)
        target_component = getattr(msg, "target_component", 0)

        if target_system not in (0, self.sysid):
            return False
        if target_component not in (0, self.compid):
            # 0 is MAV_COMP_ID_ALL in addressed services.
            return False
        return True

    def handle_command_long(self, msg):
        if not self.message_for_us(msg):
            return

        self.stats["commands"] += 1
        cmd = int(msg.command)
        self.log(f"[CMD] COMMAND_LONG id={cmd}")

        cmd_request_message = getattr(
            mavutil.mavlink, "MAV_CMD_REQUEST_MESSAGE", 512
        )
        cmd_request_caps = getattr(
            mavutil.mavlink, "MAV_CMD_REQUEST_AUTOPILOT_CAPABILITIES", 520
        )
        cmd_arm = getattr(
            mavutil.mavlink, "MAV_CMD_COMPONENT_ARM_DISARM", 400
        )

        if cmd in (cmd_request_message, cmd_request_caps):
            if cmd == cmd_request_caps:
                self.send_autopilot_version()
                self.send_command_ack(cmd, mavutil.mavlink.MAV_RESULT_ACCEPTED)
                return

            requested_msgid = int(round(float(msg.param1)))
            if requested_msgid == getattr(
                mavutil.mavlink, "MAVLINK_MSG_ID_AUTOPILOT_VERSION", 148
            ):
                self.send_autopilot_version()
                self.send_command_ack(cmd, mavutil.mavlink.MAV_RESULT_ACCEPTED)
            else:
                self.send_command_ack(cmd, mavutil.mavlink.MAV_RESULT_UNSUPPORTED)
            return

        if cmd == cmd_arm:
            self.armed = float(msg.param1) > 0.5
            self.system_status = (
                mavutil.mavlink.MAV_STATE_ACTIVE
                if self.armed
                else mavutil.mavlink.MAV_STATE_STANDBY
            )
            self.send_command_ack(cmd, mavutil.mavlink.MAV_RESULT_ACCEPTED)
            self.log(f"[CMD] simulated armed={self.armed}")
            return

        # For radio-link validation we ACK arbitrary COMMAND_LONG messages.
        # This exercises COMMAND -> COMMAND_ACK through the transparent link.
        self.send_command_ack(cmd, mavutil.mavlink.MAV_RESULT_ACCEPTED)

    def handle_ping(self, msg):
        target_system = int(getattr(msg, "target_system", 0))
        if target_system not in (0, self.sysid):
            return
        self.master.mav.ping_send(
            int(msg.time_usec),
            int(msg.seq),
            int(msg.get_srcSystem()),
            int(msg.get_srcComponent()),
        )

    def handle_message(self, msg):
        if msg is None:
            return

        msg_type = msg.get_type()
        if msg_type == "BAD_DATA":
            self.stats["parse_errors"] += 1
            return

        self.stats["rx_messages"] += 1

        if msg_type == "PARAM_REQUEST_LIST" and self.message_for_us(msg):
            self.stats["param_requests"] += 1
            self.log("[PARAM] request list")
            self.queue_all_params()

        elif msg_type == "PARAM_REQUEST_READ" and self.message_for_us(msg):
            self.handle_param_request_read(msg)

        elif msg_type == "PARAM_SET" and self.message_for_us(msg):
            self.handle_param_set(msg)

        elif msg_type == "COMMAND_LONG":
            self.handle_command_long(msg)

        elif msg_type == "MISSION_COUNT" and self.message_for_us(msg):
            self.handle_mission_count(msg)

        elif msg_type == "MISSION_ITEM_INT" and self.message_for_us(msg):
            self.handle_mission_item_int(msg)

        elif msg_type == "MISSION_REQUEST_LIST" and self.message_for_us(msg):
            self.handle_mission_request_list(msg)

        elif msg_type == "MISSION_REQUEST_INT" and self.message_for_us(msg):
            self.handle_mission_request_int(msg)

        elif msg_type == "MISSION_CLEAR_ALL" and self.message_for_us(msg):
            self.handle_mission_clear_all(msg)

        elif msg_type == "SET_MODE" and self.message_for_us(msg):
            self.custom_mode = int(msg.custom_mode)
            self.log(f"[MODE] custom_mode={self.custom_mode}")

        elif msg_type == "PING":
            self.handle_ping(msg)

        elif msg_type == "HEARTBEAT":
            # QGC itself may emit heartbeats. No reply is required beyond our
            # own periodic heartbeat.
            pass

    # ---------- Main loop ----------

    def print_stats(self):
        elapsed = time.monotonic() - self.start_monotonic
        print(
            "\n--- mavlink_stub statistics ---\n"
            f"uptime_s          : {elapsed:.1f}\n"
            f"rx_messages       : {self.stats['rx_messages']}\n"
            f"parse_errors      : {self.stats['parse_errors']}\n"
            f"tx_heartbeat      : {self.stats['tx_heartbeat']}\n"
            f"tx_telemetry      : {self.stats['tx_telemetry']}\n"
            f"param_requests    : {self.stats['param_requests']}\n"
            f"param_sets        : {self.stats['param_sets']}\n"
            f"commands          : {self.stats['commands']}\n"
            f"mission_uploads   : {self.stats['mission_uploads']}\n"
            f"mission_downloads : {self.stats['mission_downloads']}\n"
            f"mission_items     : {len(self.mission)}\n",
            flush=True,
        )

    def run(self):
        next_hb = 0.0
        next_sys = 0.0
        next_att = 0.0
        next_gps = 0.0
        next_pos = 0.0
        next_hud = 0.0
        next_stats = time.monotonic() + 30.0

        while self.running:
            now = time.monotonic()

            # Periodic streams. Rates are intentionally modest so this stub
            # tests the radio link without instantly saturating it.
            if now >= next_hb:
                self.send_heartbeat()
                next_hb = now + 1.0

            if now >= next_sys:
                self.send_sys_status()
                next_sys = now + 1.0

            if now >= next_att:
                self.send_attitude()
                next_att = now + 0.2      # 5 Hz

            if now >= next_gps:
                self.send_gps()
                next_gps = now + 0.5      # 2 Hz

            if now >= next_pos:
                self.send_global_position()
                next_pos = now + 0.2      # 5 Hz

            if now >= next_hud:
                self.send_vfr_hud()
                next_hud = now + 0.5      # 2 Hz

            self.service_param_queue()

            # Drain every currently available incoming MAVLink message.
            drained = 0
            while drained < 100:
                msg = self.master.recv_match(blocking=False)
                if msg is None:
                    break
                self.handle_message(msg)
                drained += 1

            if now >= next_stats:
                self.print_stats()
                next_stats = now + 30.0

            time.sleep(0.001)

        self.print_stats()


def parse_args():
    parser = argparse.ArgumentParser(
        description="MAVLink 2 autopilot stub for transparent serial-radio testing."
    )
    parser.add_argument(
        "--port",
        default="COM7",
        help="Serial port connected to Radio B / air-side radio (default: COM7).",
    )
    parser.add_argument(
        "--baud",
        type=int,
        default=115200,
        help="Application UART baud rate (default: 115200).",
    )
    parser.add_argument(
        "--sysid",
        type=int,
        default=1,
        help="Simulated vehicle MAVLink system id (default: 1).",
    )
    parser.add_argument(
        "--compid",
        type=int,
        default=1,
        help="Simulated autopilot component id (default: 1).",
    )
    parser.add_argument(
        "--autopilot",
        choices=("generic", "px4"),
        default="px4",
        help="Heartbeat autopilot type. 'px4' exercises QGC's PX4 path; this is still not a full PX4 emulator.",
    )
    parser.add_argument(
        "--param-rate",
        type=float,
        default=10.0,
        help="PARAM_VALUE pacing rate in messages/s (default: 10).",
    )
    parser.add_argument(
        "--quiet",
        action="store_true",
        help="Reduce per-message console logs.",
    )
    return parser.parse_args()


def main():
    args = parse_args()
    stub = MavlinkStub(
        port=args.port,
        baud=args.baud,
        sysid=args.sysid,
        compid=args.compid,
        autopilot_name=args.autopilot,
        param_rate_hz=args.param_rate,
        quiet=args.quiet,
    )

    def stop_handler(_signum, _frame):
        print("\n[STOP] stopping...")
        stub.running = False

    signal.signal(signal.SIGINT, stop_handler)
    if hasattr(signal, "SIGTERM"):
        signal.signal(signal.SIGTERM, stop_handler)

    try:
        stub.run()
    except KeyboardInterrupt:
        stub.running = False
    finally:
        try:
            stub.master.close()
        except Exception:
            pass


if __name__ == "__main__":
    main()
