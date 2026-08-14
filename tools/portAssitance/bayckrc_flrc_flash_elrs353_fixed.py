#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
BAYCKRC_FLRC_RADIO UART flasher for ExpressLRS 3.5.3 / ESP8285.

Workflow:
  app UART -> BAYCKRC:BOOT353\n -> ACK
  -> ESP.rebootIntoUartDownloadMode()
  -> verify ROM bootloader with esptool
  -> write firmware.bin at 0x0
  -> soft reset

Important:
  The ESP8266/ESP8285 ROM downloader uses the chip's ROM UART path.
  If your application calls Serial.swap() and the TTL adapter is wired only
  to the swapped pins, the application may receive BOOT353 but the ROM loader
  may not be reachable on the same wires.
"""

from __future__ import annotations

import argparse
import shutil
import subprocess
import sys
import time
from pathlib import Path

import serial
from serial import SerialException
from serial.tools import list_ports

MAGIC = b"BAYCKRC:BOOT353\n"
ACK = b"BAYCKRC:BOOT353:OK"
DEFAULT_APP_BAUD = 115200
DEFAULT_FLASH_BAUD = 460800

EXIT_OK = 0
EXIT_NOT_IN_ROM = 1
EXIT_ERROR = 2


class ToolError(RuntimeError):
    pass


def eprint(*args, **kwargs):
    print(*args, file=sys.stderr, **kwargs)


def serial_ports():
    return sorted(list_ports.comports(), key=lambda p: p.device.lower())


def describe_port(p):
    vidpid = ""
    if p.vid is not None and p.pid is not None:
        vidpid = f"{p.vid:04X}:{p.pid:04X}"
    desc = p.description or ""
    hwid = p.hwid or ""
    return f"{p.device:<12} {vidpid:<10} {desc} {hwid}".rstrip()


def check_port_openable(port: str, baud: int = DEFAULT_APP_BAUD):
    """
    Distinguish "port missing/cannot open" from "valid port but chip not in ROM".
    """
    s = serial.Serial()
    s.port = port
    s.baudrate = baud
    s.timeout = 0.1
    s.write_timeout = 0.5
    s.rtscts = False
    s.dsrdtr = False
    try:
        s.dtr = False
        s.rts = False
        s.open()
        s.dtr = False
        s.rts = False
    except (SerialException, OSError) as exc:
        try:
            s.close()
        except Exception:
            pass
        raise ToolError(f"无法打开串口 {port}: {exc}") from exc
    finally:
        if s.is_open:
            s.close()


def esptool_base(port: str, baud: int, before: str, after: str):
    return [
        sys.executable, "-m", "esptool",
        "--chip", "esp8266",
        "--port", port,
        "--baud", str(baud),
        "--before", before,
        "--after", after,
    ]


def run_cmd(cmd, cwd=None, capture=False):
    printable = subprocess.list2cmdline([str(x) for x in cmd])
    print(f"[RUN] {printable}")
    try:
        return subprocess.run(
            [str(x) for x in cmd],
            cwd=str(cwd) if cwd else None,
            text=True,
            capture_output=capture,
            check=False,
        )
    except FileNotFoundError as exc:
        raise ToolError(f"命令不存在: {cmd[0]}") from exc


def probe_rom(port: str, baud: int = 115200, quiet: bool = False) -> bool:
    """
    Return True only when esptool can actually sync with the ESP8266/ESP8285 ROM.
    Port-open errors are ToolError, not a simple [NO].
    """
    check_port_openable(port, baud)

    cmd = esptool_base(port, baud, "no_reset", "no_reset")
    # A probe must not leave a flasher stub running.
    cmd += ["--no-stub", "flash_id"]

    proc = run_cmd(cmd, capture=True)
    output = (proc.stdout or "") + (proc.stderr or "")

    if proc.returncode == 0:
        if not quiet:
            print(f"[ROM] {port}: YES")
            lines = [
                x for x in output.splitlines()
                if "Chip is" in x
                or "MAC:" in x
                or "Manufacturer:" in x
                or "Device:" in x
                or "Detected flash size:" in x
            ]
            for line in lines:
                print(f"      {line.strip()}")
        return True

    if not quiet:
        print(f"[ROM] {port}: NO")
    return False


def read_until_ack(s: serial.Serial, timeout_s: float) -> tuple[bool, bytes]:
    deadline = time.monotonic() + timeout_s
    buf = bytearray()
    while time.monotonic() < deadline:
        chunk = s.read(max(1, s.in_waiting))
        if chunk:
            buf.extend(chunk)
            if ACK in buf:
                return True, bytes(buf)
            if len(buf) > 8192:
                del buf[:-4096]
        else:
            time.sleep(0.01)
    return False, bytes(buf)


def send_boot_command(
    port: str,
    app_baud: int,
    ack_timeout: float = 1.2,
    rom_wait: float = 0.45,
    allow_already_rom: bool = True,
) -> bool:
    """
    Preferred automatic path:
      1) Send the controlled ASCII application magic command first.
      2) If ACK arrives, verify the ROM with esptool after reboot.
      3) If ACK does not arrive, optionally probe as a fallback in case the
         device was already in ROM.

    This ordering intentionally avoids sending esptool's binary SYNC sequence
    into a normally-running application before trying BOOT353.
    """
    try:
        s = serial.Serial()
        s.port = port
        s.baudrate = app_baud
        s.timeout = 0.03
        s.write_timeout = 0.5
        s.rtscts = False
        s.dsrdtr = False
        s.dtr = False
        s.rts = False
        s.open()
        s.dtr = False
        s.rts = False
    except (SerialException, OSError) as exc:
        raise ToolError(f"无法打开 {port} @ {app_baud}: {exc}") from exc

    try:
        s.reset_input_buffer()
        print(f"[BOOT] {port} @ {app_baud}: send {MAGIC!r}")
        s.write(MAGIC)
        s.flush()
        got_ack, received = read_until_ack(s, ack_timeout)
    finally:
        s.close()

    if not got_ack:
        if received:
            preview = received[-160:].decode("utf-8", errors="replace")
            eprint(f"[INFO] 未收到 Boot353 ACK，末尾收到: {preview!r}")
        else:
            eprint("[INFO] 未收到 BAYCKRC:BOOT353:OK")

        if allow_already_rom:
            print("[INFO] 尝试确认设备是否本来就已经在 ROM Bootloader...")
            if probe_rom(port, 115200, quiet=True):
                print("[ROM] 设备已在 ROM Bootloader。")
                return True

        eprint("[FAIL] 应用未确认 Boot353，且无法同步 ROM Bootloader。")
        return False

    print("[ACK] 应用固件已确认 Boot353 命令。")
    time.sleep(rom_wait)

    # ACK is not enough. Confirm the ROM is actually reachable.
    if probe_rom(port, 115200, quiet=True):
        print("[ROM] ESP8285 ROM Bootloader 已实际同步成功。")
        return True

    eprint(
        "[FAIL] 已收到 ACK，但 esptool 无法同步 ROM Bootloader。\n"
        "       优先检查：TTL 是否接 ESP8285 ROM UART0 默认引脚；"
        "应用是否调用了 Serial.swap()；以及 TX/RX/GND 接线。"
    )
    return False


def ensure_rom(port: str, app_baud: int, manual_boot: bool) -> bool:
    if manual_boot:
        # In manual mode the user claims the device is already in ROM.
        if probe_rom(port, 115200, quiet=True):
            print("[ROM] 手动 Bootloader 状态已确认。")
            return True
        eprint(
            "[NO] --manual-boot 已指定，但当前仍无法同步 ROM。\n"
            "     请确认 GPIO0 在复位/上电时为低，然后重试。"
        )
        return False

    # Automatic mode must NOT probe first. esptool SYNC is binary traffic
    # and could be consumed by a running business protocol.
    return send_boot_command(port, app_baud, allow_already_rom=True)


def flash_firmware(
    port: str,
    firmware: Path,
    app_baud: int,
    flash_baud: int,
    address: int,
    manual_boot: bool,
    erase_all: bool,
) -> int:
    if not firmware.is_file():
        raise ToolError(f"固件不存在: {firmware}")

    if not ensure_rom(port, app_baud, manual_boot):
        return EXIT_NOT_IN_ROM

    cmd = esptool_base(port, flash_baud, "no_reset", "soft_reset")
    cmd += ["write_flash"]
    if erase_all:
        cmd += ["--erase-all"]
    cmd += [hex(address), str(firmware)]

    proc = run_cmd(cmd)
    if proc.returncode != 0:
        eprint(f"[FAIL] esptool 烧录失败，exit={proc.returncode}")
        return EXIT_ERROR

    print("[OK] 烧录完成，已请求 soft reset。")
    return EXIT_OK


def build_firmware(project_dir: Path, env_name: str) -> Path:
    project_dir = project_dir.resolve()
    if not project_dir.is_dir():
        raise ToolError(f"项目目录不存在: {project_dir}")

    pio = shutil.which("pio") or shutil.which("platformio")
    if not pio:
        raise ToolError("找不到 pio/platformio，请先安装 PlatformIO Core 或加入 PATH")

    proc = run_cmd([pio, "run", "-e", env_name], cwd=project_dir)
    if proc.returncode != 0:
        raise ToolError(f"PlatformIO 编译失败，exit={proc.returncode}")

    fw = project_dir / ".pio" / "build" / env_name / "firmware.bin"
    if not fw.is_file():
        raise ToolError(f"编译成功但找不到固件: {fw}")

    print(f"[BUILD] firmware: {fw}")
    return fw


def cmd_ports(_args) -> int:
    ports = serial_ports()
    if not ports:
        print("未发现串口。")
        return EXIT_NOT_IN_ROM
    for p in ports:
        print(describe_port(p))
    return EXIT_OK


def cmd_probe(args) -> int:
    return EXIT_OK if probe_rom(args.port, args.baud) else EXIT_NOT_IN_ROM


def cmd_enter(args) -> int:
    return EXIT_OK if send_boot_command(
        args.port, args.app_baud, args.ack_timeout, args.rom_wait
    ) else EXIT_NOT_IN_ROM


def cmd_flash(args) -> int:
    return flash_firmware(
        args.port,
        Path(args.file),
        args.app_baud,
        args.flash_baud,
        int(args.address, 0),
        args.manual_boot,
        args.erase_all,
    )


def cmd_build_flash(args) -> int:
    fw = build_firmware(Path(args.project_dir), args.env)
    return flash_firmware(
        args.port,
        fw,
        args.app_baud,
        args.flash_baud,
        int(args.address, 0),
        args.manual_boot,
        args.erase_all,
    )


def cmd_monitor(args) -> int:
    check_port_openable(args.port, args.baud)
    print(f"[MON] {args.port} @ {args.baud}, Ctrl+C 退出")
    try:
        with serial.Serial(args.port, args.baud, timeout=0.1) as s:
            try:
                s.dtr = False
                s.rts = False
            except Exception:
                pass
            while True:
                data = s.read(max(1, s.in_waiting))
                if not data:
                    continue
                if args.hex:
                    print(data.hex(" "), flush=True)
                else:
                    sys.stdout.write(data.decode("utf-8", errors="replace"))
                    sys.stdout.flush()
    except KeyboardInterrupt:
        print("\n[MON] stopped")
        return EXIT_OK
    except (SerialException, OSError) as exc:
        raise ToolError(f"串口监视失败: {exc}") from exc


def add_port_arg(p):
    p.add_argument("-p", "--port", required=True, help="串口，例如 COM7 或 /dev/ttyUSB0")


def add_flash_args(p):
    add_port_arg(p)
    p.add_argument("--app-baud", type=int, default=DEFAULT_APP_BAUD,
                   help=f"自研固件业务 UART 波特率，默认 {DEFAULT_APP_BAUD}")
    p.add_argument("--flash-baud", type=int, default=DEFAULT_FLASH_BAUD,
                   help=f"esptool 烧录波特率，默认 {DEFAULT_FLASH_BAUD}")
    p.add_argument("--address", default="0x0",
                   help="firmware.bin 烧录地址，ESP8285/ELRS 3.5.3 默认 0x0")
    p.add_argument("--manual-boot", action="store_true",
                   help="不发送 Boot353，要求设备已经手动进入 ROM Bootloader")
    p.add_argument("--erase-all", action="store_true",
                   help="烧录前整片擦除（开发迭代通常不需要）")


def build_parser():
    parser = argparse.ArgumentParser(
        description="BAYCKRC_FLRC_RADIO UART flasher (ExpressLRS 3.5.3 / ESP8285)"
    )
    sub = parser.add_subparsers(dest="command", required=True)

    p = sub.add_parser("ports", help="列出串口")
    p.set_defaults(func=cmd_ports)

    p = sub.add_parser("probe", help="实际探测 ESP8285 ROM Bootloader")
    add_port_arg(p)
    p.add_argument("-b", "--baud", type=int, default=115200,
                   help="ROM 探测波特率，默认 115200")
    p.set_defaults(func=cmd_probe)

    p = sub.add_parser("enter", help="发送 Boot353，并验证 ROM 确实可达")
    add_port_arg(p)
    p.add_argument("--app-baud", type=int, default=DEFAULT_APP_BAUD)
    p.add_argument("--ack-timeout", type=float, default=1.2)
    p.add_argument("--rom-wait", type=float, default=0.45)
    p.set_defaults(func=cmd_enter)

    p = sub.add_parser("flash", help="自动/手动进入 ROM 后烧 firmware.bin")
    add_flash_args(p)
    p.add_argument("-f", "--file", required=True, help="firmware.bin")
    p.set_defaults(func=cmd_flash)

    p = sub.add_parser("build-flash", help="PlatformIO 编译后立即烧录")
    add_flash_args(p)
    p.add_argument("-d", "--project-dir", required=True, help="PlatformIO 项目目录")
    p.add_argument("-e", "--env", required=True, help="PlatformIO 环境名")
    p.set_defaults(func=cmd_build_flash)

    p = sub.add_parser("monitor", help="串口监视")
    add_port_arg(p)
    p.add_argument("-b", "--baud", type=int, default=DEFAULT_APP_BAUD)
    p.add_argument("--hex", action="store_true", help="按十六进制打印")
    p.set_defaults(func=cmd_monitor)

    return parser


def main() -> int:
    parser = build_parser()
    args = parser.parse_args()
    try:
        return int(args.func(args))
    except ToolError as exc:
        eprint(f"[ERROR] {exc}")
        return EXIT_ERROR
    except KeyboardInterrupt:
        eprint("\n[STOP] 用户中断")
        return 130


if __name__ == "__main__":
    raise SystemExit(main())
