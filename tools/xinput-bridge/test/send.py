#!/usr/bin/env python3
"""Mini-Lumen: scripted publisher for the Lumen XInput bridge protocol.

Listens on UDP 127.0.0.1:<port> (default 47600) for LXS1 subscribe packets
from bridge DLL instances, keeps a subscriber list (5 s expiry, like Lumen) and
pushes LXI1 state packets (28 bytes, LE) to every subscriber at ~60 Hz.

Timeline (slot 0), starting once --wait-subs subscribers are present:
  0.0-1.5s  connected, idle
  1.5-3.0s  A pressed                   buttons=0x1000
  3.0-4.5s  left stick right+UP          lx=16000 ly=+30000 (XInput: +Y is up)
  4.5-6.0s  RT fully pulled + LT half    rt=255 lt=128
  6.0-7.5s  Guide + B                    buttons=0x2400 (Guide only via ordinal 100)
  7.5s      connected=0 packet            -> DEVICE_NOT_CONNECTED
  8.5-9.5s  reconnect, idle, then stop sending entirely
            -> receivers time out ~3 s after the last packet
"""
import argparse
import socket
import struct
import time

FMT = "<4sBBHBBhhhhI6s"
assert struct.calcsize(FMT) == 28
SUB_TIMEOUT = 5.0


def pkt(index, connected, buttons=0, lt=0, rt=0, lx=0, ly=0, rx=0, ry=0, seq=0):
    return struct.pack(FMT, b"LXI1", index, connected, buttons, lt, rt, lx, ly, rx, ry, seq & 0xFFFFFFFF, b"\0" * 6)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", type=int, default=47600)
    ap.add_argument("--slot", type=int, default=0)
    ap.add_argument("--wait-subs", type=int, default=1, help="subscribers to wait for before starting")
    ap.add_argument("--wait-timeout", type=float, default=20.0)
    a = ap.parse_args()

    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind(("127.0.0.1", a.port))
    sock.setblocking(False)
    subs = {}  # (ip, port) -> last_seen
    seq = 0

    def service():
        while True:
            try:
                data, addr = sock.recvfrom(64)
            except (BlockingIOError, ConnectionResetError):
                break
            if addr[0] == "127.0.0.1" and len(data) >= 8 and data[:4] == b"LXS1" and data[4] >= 1:
                if addr not in subs:
                    print(f"[send.py] subscriber {addr[1]} ({len(subs) + 1} total)", flush=True)
                subs[addr] = time.monotonic()
        now = time.monotonic()
        for addr in [k for k, t in subs.items() if now - t > SUB_TIMEOUT]:
            print(f"[send.py] subscriber {addr[1]} expired", flush=True)
            del subs[addr]

    def push(data):
        for addr in list(subs):
            try:
                sock.sendto(data, addr)
            except OSError:
                pass

    end = time.monotonic() + a.wait_timeout
    while len(subs) < a.wait_subs and time.monotonic() < end:
        service()
        time.sleep(0.02)
    print(f"[send.py] starting with {len(subs)} subscriber(s)", flush=True)

    # Junk that must be ignored: bad magic, bad size, bad index
    push(b"XXXX" + pkt(0, 1, buttons=0xFFFF)[4:])
    push(pkt(0, 1, buttons=0xFFFF)[:27])
    push(pkt(7, 1, buttons=0xFFFF))

    def run(duration, label, connected=1, send=True, **state):
        nonlocal seq
        print(f"[send.py] {label}", flush=True)
        stop = time.monotonic() + duration
        while time.monotonic() < stop:
            service()
            if send:
                seq += 1
                push(pkt(a.slot, connected, seq=seq, **state))
            time.sleep(1 / 60)

    run(1.5, "idle")
    run(1.5, "press A", buttons=0x1000)
    run(1.5, "left stick right+up", lx=16000, ly=30000)
    run(1.5, "RT full, LT half", lt=128, rt=255)
    run(1.5, "Guide + B", buttons=0x2400)
    seq += 1
    push(pkt(a.slot, 0, seq=seq))
    run(1.0, "disconnect (connected=0)", send=False)
    run(1.0, "reconnect idle, then stop sending (expect timeout ~3s later)")
    print(f"[send.py] stopped ({len(subs)} subscriber(s) live)", flush=True)


if __name__ == "__main__":
    main()
