# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Wraps a bare HFS volume (Infinite Mac images) in an Apple partition map,
for the SCSI disk of Snow, which requires a driver.

The Driver Descriptor Map, the map and the driver partition come from an
existing partitioned image (the template, for instance boot608.hda); the
Apple_HFS partition is resized to the volume.

Usage: python3 -I scripts/partition-image.py TEMPLATE VOLUME OUTPUT
"""
import struct
import sys

BLOCK = 512

model_path, volume_path, out_path = sys.argv[1:4]
model = open(model_path, "rb").read()
volume = open(volume_path, "rb").read()

if model[:2] != b"ER":
    sys.exit(f"{model_path}: no Driver Descriptor Map")
if volume[1024:1026] != b"BD":
    sys.exit(f"{volume_path}: not a bare HFS volume (no signature at offset 1024)")
if len(volume) % BLOCK:
    sys.exit(f"{volume_path}: size not a multiple of {BLOCK}")

# Apple_HFS entry of the template map: everything before it is kept.
hfs_index = hfs_start = None
for i in range(1, 64):
    entry = model[i * BLOCK:(i + 1) * BLOCK]
    if entry[:2] != b"PM":
        break
    start = struct.unpack(">I", entry[8:12])[0]
    if entry[48:80].split(b"\0")[0] == b"Apple_HFS":
        hfs_index, hfs_start = i, start
if hfs_index is None:
    sys.exit(f"{model_path}: no Apple_HFS partition")

blocks = len(volume) // BLOCK
head = bytearray(model[:hfs_start * BLOCK])
struct.pack_into(">I", head, 4, hfs_start + blocks)                     # sbBlkCount
entry = hfs_index * BLOCK
struct.pack_into(">I", head, entry + 12, blocks)                        # pmPartBlkCnt
struct.pack_into(">II", head, entry + 80, 0, blocks)                    # pmLgDataStart, pmDataCnt
open(out_path, "wb").write(bytes(head) + volume)
print(f"{out_path}: {hfs_start} blocks of map and driver, volume of {blocks} blocks")
