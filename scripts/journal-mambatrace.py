# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Décode le journal de MambaTrace vidé par snow-runner --dump-deref 3F2,-4,LONGUEUR.

Usage : python3 -I scripts/journal-mambatrace.py memoire-deref-0003F2.bin
Format : src/mambatrace/MambaTrace.h (gros-boutiste, alignement 68000).
"""
import struct
import sys

# Noms usuels, d'après l'octet bas du trap ; $A060 avec selector dans D0.
TRAPS = {
    0x00: "Open", 0x01: "Close", 0x02: "Read", 0x03: "Write", 0x07: "GetVolInfo",
    0x08: "Create", 0x09: "Delete", 0x0A: "OpenRF", 0x0B: "Rename", 0x0C: "GetFileInfo",
    0x0D: "SetFileInfo", 0x0E: "UnmountVol", 0x0F: "MountVol", 0x10: "Allocate",
    0x11: "GetEOF", 0x12: "SetEOF", 0x13: "FlushVol", 0x14: "GetVol", 0x15: "SetVol",
    0x17: "Eject", 0x18: "GetFPos", 0x35: "Offline", 0x41: "SetFilLock",
    0x42: "RstFilLock", 0x43: "SetFilType", 0x44: "SetFPos", 0x45: "FlushFile",
}
SELECTORS = {
    1: "OpenWD", 2: "CloseWD", 5: "CatMove", 6: "DirCreate", 7: "GetWDInfo",
    8: "GetFCBInfo", 9: "GetCatInfo", 10: "SetCatInfo", 11: "SetVInfo", 48: "GetVolParms",
}
HEADER = struct.Struct(">llhhhhhhhhlllhhh")  # … next, smb_ready, capacity, memory_volume
ENTRY = struct.Struct(">Hhlllhhhhh16s")

data = open(sys.argv[1], "rb").read()
(magic, old_hook, count, lost, drive, boot_mount, driver, deferred, released, queued, alloc_blocks, nodes,
 next_, smb_ready, capacity, memory_volume) = HEADER.unpack_from(data, 0)
if magic != 0x4D425452:
    sys.exit(f"signature absente : {magic:08X}")
print(f"ancien hook {old_hook & 0xFFFFFFFF:08X} ; drive {drive} ; driver {driver} ; "
      f"montage au démarrage {boot_mount} ; {count} entrées, {lost} perdues ; "
      f"{deferred} CmdDone différés, {released} hors file, {queued} remis en FSQueue ; "
      f"client SMB réservé {smb_ready} ; volume en mémoire {memory_volume} ; "
      f"allocation blocks ${alloc_blocks & 0xFFFFFF:06X}, nœuds ${nodes & 0xFFFFFF:06X}, blocs ${next_ & 0xFFFFFF:06X}")
MAX = capacity or 400                           # kMambaTraceMax de l'extension
for i in range(min(count, (len(data) - HEADER.size) // ENTRY.size)):
    k = ((lost & 0xFFFF) + i) % MAX             # la plus ancienne entrée gardée d'abord
    seq, trap, d0, ret, pb, qtype, iores, vref, ref, answer, name = ENTRY.unpack_from(
        data, HEADER.size + k * ENTRY.size)
    low = trap & 0xFF
    what = SELECTORS.get(d0, f"selector {d0}") if low == 0x60 else TRAPS.get(low, "?")
    reply = "transmis" if answer == 1 else str(answer)
    print(f"{seq:3} {trap & 0xFFFF:04X} {what:12} d0={d0:<4} vref={vref:<4} ref={ref:<4} "
          f"nom={name.split(b'\\0')[0].decode('mac_roman'):<16} réponse={reply:<8} "
          f"retour={ret & 0xFFFFFFFF:08X}")
