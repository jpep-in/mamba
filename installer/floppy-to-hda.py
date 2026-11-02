# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes a raw HFS volume, such as a 1.4 MB floppy image, into the Apple_HFS
partition of a copy of a partitioned image, the rest of the partition zeroed:
the floppy becomes a SCSI disk that a BlueSCSI or Snow can attach. The
partition map and driver come from the template.

Usage: python3 -I installer/floppy-to-hda.py TEMPLATE.hda VOLUME.img OUTPUT.hda
"""
import struct
import sys

template, volume, out = sys.argv[1:4]
hda = bytearray(open(template, "rb").read())
vol = open(volume, "rb").read()
for block in range(1, 64):
    entry = hda[block * 512:(block + 1) * 512]
    if entry[:2] != b"PM":
        break
    start, count = struct.unpack_from(">LL", entry, 8)
    if entry[48:57] == b"Apple_HFS":
        if len(vol) > count * 512:
            sys.exit(f"{volume}: larger than the partition of {template}")
        hda[start * 512:(start + count) * 512] = vol + bytes(count * 512 - len(vol))
        open(out, "wb").write(hda)
        break
else:
    sys.exit(f"{template}: no Apple_HFS partition")
