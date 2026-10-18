# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Decodes the MambaTrace trace log dumped by snow-runner --dump-deref 3F2,-4,LENGTH.

Usage: python3 -I scripts/trace-log.py memoire-deref-0003F2.bin
Format: MambaTraceLog in src/extension/mamba_api.h (big-endian, 68000 alignment).
"""
import struct
import sys

# Usual names, from the low byte of the trap; $A060 with the selector in D0.
TRAPS = {
    0x00: "Open", 0x01: "Close", 0x02: "Read", 0x03: "Write", 0x07: "GetVolInfo",
    0x08: "Create", 0x09: "Delete", 0x0A: "OpenRF", 0x0B: "Rename", 0x0C: "GetFileInfo",
    0x0D: "SetFileInfo", 0x0E: "UnmountVol", 0x0F: "MountVol", 0x10: "Allocate",
    0x11: "GetEOF", 0x12: "SetEOF", 0x13: "FlushVol", 0x14: "GetVol", 0x15: "SetVol",
    0x17: "Eject", 0x18: "GetFPos", 0x35: "Offline", 0x41: "SetFilLock",
    0x42: "RstFilLock", 0x43: "SetFilType", 0x44: "SetFPos", 0x45: "FlushFile",
}
SELECTORS = {
    1: "OpenWD", 2: "CloseWD", 3: "SetDir", 5: "CatMove", 6: "DirCreate", 7: "GetWDInfo",
    8: "GetFCBInfo", 9: "GetCatInfo", 10: "SetCatInfo", 11: "SetVInfo", 48: "GetVolParms",
}
HEADER = struct.Struct(">llhhhhhhhhlllhhh")  # … next, smb_ready, capacity, memory_volume
ENTRY = struct.Struct(">Hhlllhhhhh16s")

data = open(sys.argv[1], "rb").read()
(magic, old_hook, count, lost, drive, boot_mount, driver, deferred, released, queued, alloc_blocks, nodes,
 next_, smb_ready, capacity, memory_volume) = HEADER.unpack_from(data, 0)
if magic != 0x4D425452:
    sys.exit(f"signature missing: {magic:08X}")
print(f"old hook {old_hook & 0xFFFFFFFF:08X}; drive {drive}; driver {driver}; "
      f"boot mount {boot_mount}; {count} entries, {lost} lost; "
      f"{deferred} deferred CmdDone, {released} off the queue, {queued} put in FSQueue; "
      f"SMB client reserved {smb_ready}; RAM volume {memory_volume}; "
      f"allocation blocks ${alloc_blocks & 0xFFFFFF:06X}, nodes ${nodes & 0xFFFFFF:06X}, chaining ${next_ & 0xFFFFFF:06X}")
MAX = capacity or 400                           # kMambaTraceMax of the extension
for i in range(min(count, (len(data) - HEADER.size) // ENTRY.size)):
    k = ((lost & 0xFFFF) + i) % MAX             # the oldest entry kept first
    seq, trap, d0, ret, pb, qtype, iores, vref, ref, answer, name = ENTRY.unpack_from(
        data, HEADER.size + k * ENTRY.size)
    low = trap & 0xFF
    what = SELECTORS.get(d0, f"selector {d0}") if low == 0x60 else TRAPS.get(low, "?")
    reply = "passed" if answer == 1 else str(answer)
    print(f"{seq:3} {trap & 0xFFFF:04X} {what:12} d0={d0:<4} vref={vref:<4} ref={ref:<4} "
          f"name={name.split(b'\\0')[0].decode('mac_roman'):<16} answer={reply:<8} "
          f"return={ret & 0xFFFFFFFF:08X}")
