#!/usr/bin/env python3
"""
BAYCKRC-FLRC-DATALINK 无线电链路 PC 测试工具 (Agent 7)

功能:
  prbs    <port>          向端口发送确定性 PRBS 字节流 (发送端)
  capture <port>          从端口读取并做 byte-perfect 校验 (接收端)
  bench   <tx> <rx>       双端口单向透明测试: tx 发 PRBS, rx 校验
  stat    <port>          发送 +++BFR 守卫进入命令模式, 读 AT+STAT?
  ping    <port>          时延探测 (需双向回环链路)
  selftest                校验 PRBS 生成器确定性 (无硬件)

依赖: pyserial (pip install pyserial)

示例:
  python radio_test.py prbs COM32 --n 1000000 --baud 115200
  python radio_test.py capture COM7 --n 1000000 --csv rx.csv
  python radio_test.py stat COM32
"""

import argparse
import csv
import sys
import time

try:
    import serial
except ImportError:
    sys.exit("缺少 pyserial，请先 `pip install pyserial`")


# ---------------------------------------------------------------- PRBS ----

class Prbs:
    """32-bit xorshift 伪随机字节生成器，两端同种子即同序列。"""

    def __init__(self, seed: int = 0x12345678):
        self.state = seed & 0xFFFFFFFF

    def next(self) -> int:
        x = self.state
        x ^= (x << 13) & 0xFFFFFFFF
        x ^= x >> 17
        x ^= (x << 5) & 0xFFFFFFFF
        self.state = x & 0xFFFFFFFF
        return self.state & 0xFF

    def stream(self, n: int):
        for _ in range(n):
            yield self.next()


# ------------------------------------------------------------- helpers ----

GUARD_MS = 0.5
ESC = b"+++BFR"


def open_port(port: str, baud: int, timeout: float = 1.0) -> serial.Serial:
    s = serial.Serial()
    s.port = port
    s.baudrate = baud
    s.bytesize = serial.EIGHTBITS
    s.parity = serial.PARITY_NONE
    s.stopbits = serial.STOPBITS_ONE
    s.timeout = timeout
    s.open()
    return s


def send_guarded(s: serial.Serial, cmd: str, timeout: float = 1.0) -> bytes:
    """发送守卫序列 + AT 命令，返回读完该命令响应后的累积字节。"""
    time.sleep(GUARD_MS)          # 前置静默
    s.write(ESC)
    s.flush()
    time.sleep(GUARD_MS)          # 尾随静默
    s.write(cmd.encode() + b"\r")
    s.flush()
    # 读响应直到超时
    out = bytearray()
    t0 = time.time()
    while time.time() - t0 < timeout:
        b = s.read(1)
        if b:
            out += b
            t0 = time.time()       # 有字节就重置超时
        else:
            break
    return bytes(out)


def fmt_bps(nbytes: int, secs: float) -> str:
    if secs <= 0:
        return "0 B/s"
    bps = nbytes * 8 / secs
    if bps >= 1e6:
        return f"{bps / 1e6:.2f} Mbps"
    if bps >= 1e3:
        return f"{bps / 1e3:.2f} kbps"
    return f"{bps:.1f} bps"


def report_csv(path, rows):
    if not path:
        return
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=list(rows[0].keys()))
        w.writeheader()
        w.writerows(rows)


# ------------------------------------------------------------- commands ----

def cmd_prbs(args):
    s = open_port(args.port, args.baud)
    prbs = Prbs()
    t0 = time.time()
    sent = 0
    chunk = bytearray(256)
    for i in range(0, args.n, 256):
        chunk.clear()
        for _ in range(min(256, args.n - i)):
            chunk.append(prbs.next())
        s.write(chunk)
        sent += len(chunk)
    s.flush()
    dt = time.time() - t0
    print(f"TX_BYTES={sent}")
    print(f"DURATION={dt:.3f}s")
    print(f"THROUGHPUT={fmt_bps(sent, dt)}")
    report_csv(args.csv, [{"event": "tx", "bytes": sent, "duration": f"{dt:.3f}", "throughput": fmt_bps(sent, dt)}])
    s.close()


def cmd_capture(args):
    s = open_port(args.port, args.baud, timeout=1.0)
    prbs = Prbs()
    t0 = time.time()
    got = 0
    errors = 0
    timeout_events = 0
    while got < args.n:
        b = s.read(1)
        if not b:
            timeout_events += 1
            if timeout_events > args.timeout_limit:
                print(f"ERR: 超时中断，已收 {got}/{args.n}")
                break
            continue
        timeout_events = 0
        got += 1
        if b[0] != prbs.next():
            errors += 1
    dt = time.time() - t0
    good = got - errors
    print(f"RX_BYTES={got}")
    print(f"ERRORS={errors}")
    print(f"GOODPUT={good} bytes ({100.0 * good / max(got, 1):.3f}%)")
    print(f"DURATION={dt:.3f}s")
    print(f"THROUGHPUT={fmt_bps(got, dt)}")
    report_csv(args.csv, [{"event": "rx", "bytes": got, "errors": errors, "goodput": good, "duration": f"{dt:.3f}"}])
    s.close()


def cmd_bench(args):
    tx = open_port(args.txport, args.baud)
    rx = open_port(args.rxport, args.baud, timeout=1.0)
    prbs_tx = Prbs()
    prbs_rx = Prbs()
    t0 = time.time()
    sent = 0
    got = 0
    errors = 0
    chunk = bytearray(256)
    done = False
    while not done:
        # 发一块
        chunk.clear()
        for _ in range(256):
            if sent >= args.n:
                done = True
                break
            chunk.append(prbs_tx.next())
            sent += 1
        if chunk:
            tx.write(chunk)
        # 收一块（非阻塞读，避免等满）
        while rx.in_waiting and got < args.n:
            b = rx.read(1)
            if b:
                got += 1
                if b[0] != prbs_rx.next():
                    errors += 1
        if done:
            break
        time.sleep(0.001)
    tx.flush()
    # 收尾：读剩余
    t_deadline = time.time() + 2.0
    while got < args.n and time.time() < t_deadline:
        b = rx.read(1)
        if b:
            got += 1
            if b[0] != prbs_rx.next():
                errors += 1
    dt = time.time() - t0
    good = got - errors
    print(f"TX_BYTES={sent}")
    print(f"RX_BYTES={got}")
    print(f"ERRORS={errors}")
    print(f"GOODPUT={good} bytes ({100.0 * good / max(got, 1):.3f}%)")
    print(f"DURATION={dt:.3f}s")
    print(f"THROUGHPUT={fmt_bps(got, dt)}")
    report_csv(args.csv, [{"event": "bench", "tx_bytes": sent, "rx_bytes": got, "errors": errors, "goodput": good, "duration": f"{dt:.3f}"}])
    tx.close()
    rx.close()


def cmd_stat(args):
    s = open_port(args.port, args.baud, timeout=0.5)
    s.reset_input_buffer()  # 丢弃启动 banner 等残留
    out = send_guarded(s, "AT+STAT?", timeout=2.0)
    text = out.decode(errors="replace")
    print("---- AT+STAT? ----")
    print(text.strip())
    # 退出命令模式，避免后续数据测试被当成命令解析
    s.write(b"ATO\r")
    s.flush()
    time.sleep(0.2)
    s.reset_input_buffer()
    s.close()


def cmd_ping(args):
    s = open_port(args.port, args.baud, timeout=1.0)
    print("PING 需要双向回环链路 (当前固件先单向 MASTER→SLAVE，可能无回包)")
    rtts = []
    for i in range(args.count):
        t0 = time.time()
        s.write(b"PING" + bytes([i & 0xFF]))
        s.flush()
        echo = s.read(4)
        if echo:
            rtts.append((time.time() - t0) * 1000.0)
        else:
            print(f"  seq={i} timeout")
    if rtts:
        rtts.sort()
        avg = sum(rtts) / len(rtts)
        p95 = rtts[int(len(rtts) * 0.95)]
        print(f"RTT_AVG={avg:.3f}ms")
        print(f"RTT_P95={p95:.3f}ms")
        print(f"RTT_COUNT={len(rtts)}")
    s.close()


def cmd_selftest(args):
    a = Prbs()
    b = Prbs()
    n = args.n
    ok = all(a.next() == b.next() for _ in range(n))
    print(f"PRBS 确定性: {'PASS' if ok else 'FAIL'} ({n} bytes)")
    # 打印前 16 字节便于核对
    c = Prbs()
    print("前 16 字节:", " ".join(f"{c.next():02X}" for _ in range(16)))
    sys.exit(0 if ok else 1)


def cmd_bidir(args):
    """双向同时传输: A 发 seed1、B 发 seed2，各自收对端并做 byte-perfect 校验。"""
    a = open_port(args.aport, args.baud)
    b = open_port(args.bport, args.baud, timeout=1.0)

    # A 发 seed1，B 发 seed2；A 收到的是 B 发的(seed2)，B 收到的是 A 发的(seed1)
    prbs_a_tx = Prbs(0x11111111)
    prbs_b_tx = Prbs(0x22222222)
    prbs_a_rx = Prbs(0x22222222)
    prbs_b_rx = Prbs(0x11111111)

    n = args.n
    a_tx = b_tx = a_rx = b_rx = a_err = b_err = 0

    # 注入限速：对称 TDD 每方向吞吐 ~46 kbps，全速灌会撑爆 1024B txFifo 导致丢字节
    rate = args.rate
    chunk = args.chunk

    t0 = time.time()
    next_a_tx = next_b_tx = t0

    while a_tx < n or b_tx < n:
        now = time.time()
        if a_tx < n and now >= next_a_tx:
            m = min(chunk, n - a_tx)
            buf = bytearray()
            for _ in range(m):
                buf.append(prbs_a_tx.next())
            a.write(buf)
            a_tx += m
            next_a_tx = now + m / rate
        if b_tx < n and now >= next_b_tx:
            m = min(chunk, n - b_tx)
            buf = bytearray()
            for _ in range(m):
                buf.append(prbs_b_tx.next())
            b.write(buf)
            b_tx += m
            next_b_tx = now + m / rate
        while a.in_waiting and a_rx < n:
            c = a.read(1)
            if c:
                a_rx += 1
                if c[0] != prbs_a_rx.next():
                    a_err += 1
        while b.in_waiting and b_rx < n:
            c = b.read(1)
            if c:
                b_rx += 1
                if c[0] != prbs_b_rx.next():
                    b_err += 1
        time.sleep(0.0005)

    a.flush()
    b.flush()
    # 收尾：发完后继续读，直到收满或超时
    t_deadline = time.time() + max(5.0, n / rate * 2.0)
    while (a_rx < n or b_rx < n) and time.time() < t_deadline:
        while a.in_waiting and a_rx < n:
            c = a.read(1)
            if c:
                a_rx += 1
                if c[0] != prbs_a_rx.next():
                    a_err += 1
        while b.in_waiting and b_rx < n:
            c = b.read(1)
            if c:
                b_rx += 1
                if c[0] != prbs_b_rx.next():
                    b_err += 1
        time.sleep(0.001)

    dt = time.time() - t0
    print(f"DIR A->B (下行 MASTER→SLAVE): TX={a_tx} RX={b_rx} ERR={b_err} GOODPUT={100.0 * (b_rx - b_err) / max(b_rx, 1):.3f}%")
    print(f"DIR B->A (上行 SLAVE→MASTER): TX={b_tx} RX={a_rx} ERR={a_err} GOODPUT={100.0 * (a_rx - a_err) / max(a_rx, 1):.3f}%")
    print(f"THROUGHPUT_A2B={fmt_bps(b_rx, dt)}")
    print(f"THROUGHPUT_B2A={fmt_bps(a_rx, dt)}")
    print(f"DURATION={dt:.3f}s")
    report_csv(args.csv, [{"event": "bidir", "a_tx": a_tx, "b_rx": b_rx, "b_err": b_err, "b_tx": b_tx, "a_rx": a_rx, "a_err": a_err, "duration": f"{dt:.3f}"}])
    a.close()
    b.close()


# --------------------------------------------------------------- main ----

def main():
    p = argparse.ArgumentParser(description="BAYCKRC-FLRC-DATALINK 链路测试工具")
    sub = p.add_subparsers(dest="cmd", required=True)

    for name in ("prbs", "capture", "stat", "ping"):
        sp = sub.add_parser(name)
        sp.add_argument("port")
        sp.add_argument("--baud", type=int, default=115200)
        sp.add_argument("--csv")
        if name in ("prbs", "capture"):
            sp.add_argument("--n", type=int, default=1000000)
        if name == "capture":
            sp.add_argument("--timeout-limit", type=int, default=5, help="连续空读 N 次判定超时")
        if name == "ping":
            sp.add_argument("--count", type=int, default=10)

    sp = sub.add_parser("bench")
    sp.add_argument("txport")
    sp.add_argument("rxport")
    sp.add_argument("--baud", type=int, default=115200)
    sp.add_argument("--n", type=int, default=1000000)
    sp.add_argument("--csv")

    sp = sub.add_parser("selftest")
    sp.add_argument("--n", type=int, default=1000000)

    sp = sub.add_parser("bidir")
    sp.add_argument("aport")
    sp.add_argument("bport")
    sp.add_argument("--baud", type=int, default=115200)
    sp.add_argument("--n", type=int, default=1000000)
    sp.add_argument("--rate", type=int, default=5000, help="每方向注入速率 B/s（对称 TDD 下勿超 ~46k）")
    sp.add_argument("--chunk", type=int, default=48, help="每块字节数")
    sp.add_argument("--csv")

    args = p.parse_args()
    {
        "prbs": cmd_prbs,
        "capture": cmd_capture,
        "bench": cmd_bench,
        "stat": cmd_stat,
        "ping": cmd_ping,
        "selftest": cmd_selftest,
        "bidir": cmd_bidir,
    }[args.cmd](args)


if __name__ == "__main__":
    main()
