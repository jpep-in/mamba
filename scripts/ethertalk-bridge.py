# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""EtherTalk bridge between a host interface (Wi-Fi en0) and the tap
interface of the Netatalk container (experiments/netatalk). The Podman
machine only has a NAT IP link: AppleTalk frames (802.2 SNAP, DDP and AARP)
are read and written here through BPF, and carried to the container by
"podman exec -i ... tap-bridge.py", each frame preceded by its length on two
bytes. Only AppleTalk frames go through, in both directions; the container
node uses the Ethernet address of the host interface. Enable it only for a
test run.

BPF needs root: run with sudo; podman (PODMAN, the path of the podman
command, since sudo resets PATH) is started as SUDO_USER.

Usage: sudo python3 -I scripts/ethertalk-bridge.py INTERFACE CONTAINER [PODMAN]
"""
import ctypes
import fcntl
import os
import socket
import struct
import subprocess
import sys
import threading
import time

BIOCSBLEN = 0xC0044266
BIOCSETF = 0x80104267
BIOCPROMISC = 0x20004269
BIOCSETIF = 0x8020426C
BIOCIMMEDIATE = 0x80044270
BIOCSHDRCMPLT = 0x80044275
BIOCSSEESENT = 0x80044277
BUFFER = 32768


def bpf_insn(code, jt, jf, k):
    return struct.pack("HBBI", code, jt, jf, k)


# 802.3 frame (length field <= 1500), LLC AA AA 03, then SNAP 08 00 07 80 9B
# (DDP) or 00 00 00 80 F3 (AARP).
FILTER = b"".join([
    bpf_insn(0x28, 0, 0, 12),              # ldh [12]
    bpf_insn(0x25, 10, 0, 1500),           # jgt 1500 -> drop
    bpf_insn(0x28, 0, 0, 14),              # ldh [14]
    bpf_insn(0x15, 0, 8, 0xAAAA),          # jne AAAA -> drop
    bpf_insn(0x20, 0, 0, 16),              # ld [16]: 03 + OUI
    bpf_insn(0x15, 0, 2, 0x03080007),      # Apple OUI?
    bpf_insn(0x28, 0, 0, 20),              # ldh [20]
    bpf_insn(0x15, 3, 4, 0x809B),          # DDP -> accept
    bpf_insn(0x15, 0, 3, 0x03000000),      # null OUI?
    bpf_insn(0x28, 0, 0, 20),              # ldh [20]
    bpf_insn(0x15, 0, 1, 0x80F3),          # AARP -> accept
    bpf_insn(0x06, 0, 0, 0xFFFF),          # accept
    bpf_insn(0x06, 0, 0, 0),               # drop
])


def is_appletalk(frame):
    if len(frame) < 22 or struct.unpack(">H", frame[12:14])[0] > 1500 or frame[14:17] != b"\xaa\xaa\x03":
        return False
    return frame[17:22] in (b"\x08\x00\x07\x80\x9b", b"\x00\x00\x00\x80\xf3")


def open_bpf(interface):
    for i in range(256):
        try:
            fd = os.open(f"/dev/bpf{i}", os.O_RDWR)
        except OSError:
            continue
        fcntl.ioctl(fd, BIOCSBLEN, struct.pack("I", BUFFER))
        fcntl.ioctl(fd, BIOCSETIF, struct.pack("16s16x", interface.encode()))
        fcntl.ioctl(fd, BIOCIMMEDIATE, struct.pack("I", 1))
        fcntl.ioctl(fd, BIOCSHDRCMPLT, struct.pack("I", 1))
        # Frames written here are not read back: no loop to the container.
        fcntl.ioctl(fd, BIOCSSEESENT, struct.pack("I", 0))
        fcntl.ioctl(fd, BIOCPROMISC)
        program = ctypes.create_string_buffer(FILTER, len(FILTER))
        fcntl.ioctl(fd, BIOCSETF, struct.pack("IxxxxQ", len(FILTER) // 8, ctypes.addressof(program)))
        return fd
    sys.exit("No free /dev/bpf device (run with sudo)")


# A Wi-Fi interface drops multicast frames for groups it has not joined, even
# with BPF in promiscuous mode: join the AppleTalk broadcast address of
# Phase 2 (Inside AppleTalk, second edition, chapter 2) for the bridge.
SIOCADDMULTI = 0x80206931
SIOCDELMULTI = 0x80206932
APPLETALK_BROADCAST = bytes.fromhex("090007ffffff")


def multicast(interface, request):
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        # struct ifreq: name, then a sockaddr of family AF_UNSPEC holding
        # the Ethernet address.
        sockaddr = struct.pack("BB14s", 16, socket.AF_UNSPEC, APPLETALK_BROADCAST)
        fcntl.ioctl(s, request, struct.pack("16s16s", interface.encode(), sockaddr))


def main():
    if len(sys.argv) not in (3, 4):
        sys.exit(__doc__)
    interface, container = sys.argv[1], sys.argv[2]
    podman_path = sys.argv[3] if len(sys.argv) == 4 else "podman"
    bpf = open_bpf(interface)
    multicast(interface, SIOCADDMULTI)
    try:
        bridge(interface, container, podman_path, bpf)
    finally:
        multicast(interface, SIOCDELMULTI)


def bridge(interface, container, podman_path, bpf):
    podman = [podman_path, "exec", "-i", container, "python3", "/usr/local/bin/tap-bridge.py"]
    user = os.environ.get("SUDO_USER")
    if user:
        podman = ["sudo", "-u", user, "-H", "--"] + podman
    child = subprocess.Popen(podman, stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0)
    counts = {"to_container": 0, "to_network": 0}

    def network_to_container():
        while True:
            data = os.read(bpf, BUFFER)
            off = 0
            while off + 18 <= len(data):
                caplen, datalen, hdrlen = struct.unpack_from("IIH", data, off + 8)
                frame = data[off + hdrlen:off + hdrlen + caplen]
                if caplen == datalen and is_appletalk(frame):
                    child.stdin.write(struct.pack(">H", len(frame)) + frame)
                    counts["to_container"] += 1
                off += (hdrlen + caplen + 3) & ~3

    def report():
        while True:
            time.sleep(10)
            print(f"ethertalk-bridge: {counts['to_container']} frames in, "
                  f"{counts['to_network']} frames out", flush=True)

    threading.Thread(target=network_to_container, daemon=True).start()
    threading.Thread(target=report, daemon=True).start()
    out = child.stdout
    while True:
        head = out.read(2)
        if len(head) < 2:
            break
        (length,) = struct.unpack(">H", head)
        frame = b""
        while len(frame) < length:
            chunk = out.read(length - len(frame))
            if not chunk:
                sys.exit("tap-bridge stopped")
            frame += chunk
        if is_appletalk(frame):
            os.write(bpf, frame.ljust(60, b"\0"))
            counts["to_network"] += 1
    sys.exit(f"tap-bridge stopped, status {child.wait()}")


if __name__ == "__main__":
    main()
