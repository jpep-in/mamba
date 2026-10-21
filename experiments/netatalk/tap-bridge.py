# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Container side of the EtherTalk bridge: attaches to the tap interface
atalk0 and exchanges its Ethernet frames on standard input and output, each
preceded by its length on two bytes, big-endian. The host side
(scripts/ethertalk-bridge.py) starts it through "podman exec -i".

Usage: python3 tap-bridge.py [INTERFACE]
"""
import fcntl
import os
import struct
import sys
import threading

TUNSETIFF = 0x400454CA
IFF_TAP = 0x0002
IFF_NO_PI = 0x1000

name = sys.argv[1] if len(sys.argv) > 1 else "atalk0"
tap = os.open("/dev/net/tun", os.O_RDWR)
fcntl.ioctl(tap, TUNSETIFF, struct.pack("16sH", name.encode(), IFF_TAP | IFF_NO_PI))
stdin = sys.stdin.buffer
stdout = sys.stdout.buffer


def read_exact(n):
    data = b""
    while len(data) < n:
        chunk = stdin.read(n - len(data))
        if not chunk:
            os._exit(0)
        data += chunk
    return data


def host_to_tap():
    while True:
        (length,) = struct.unpack(">H", read_exact(2))
        os.write(tap, read_exact(length))


threading.Thread(target=host_to_tap, daemon=True).start()
print(f"tap-bridge: {name} attached", file=sys.stderr, flush=True)
while True:
    frame = os.read(tap, 2048)
    stdout.write(struct.pack(">H", len(frame)) + frame)
    stdout.flush()
