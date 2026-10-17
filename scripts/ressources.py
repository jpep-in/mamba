# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Liste les ressources d'un fichier MacBinary (type, id, taille, nom), d'après
la carte de la resource fork (IM I-128).

Usage : python3 -I scripts/ressources.py fichier.bin [TYPE...]
"""
import struct
import sys

raw = open(sys.argv[1], "rb").read()
dlen, rlen = struct.unpack_from(">ll", raw, 83)
rsrc = raw[128 + ((dlen + 127) // 128) * 128:][:rlen]
only = [t.encode("mac_roman").ljust(4) for t in sys.argv[2:]]
doff, moff = struct.unpack_from(">ll", rsrc)
tlist, nlist = struct.unpack_from(">hh", rsrc, moff + 24)
for t in range(struct.unpack_from(">h", rsrc, moff + tlist)[0] + 1):
    rtype, n, ref = struct.unpack_from(">4shh", rsrc, moff + tlist + 2 + 8 * t)
    if only and rtype not in only:
        continue
    for r in range(n + 1):
        rid, noff, attr = struct.unpack_from(">hhL", rsrc, moff + tlist + ref + 12 * r)
        size = struct.unpack_from(">l", rsrc, doff + (attr & 0xFFFFFF))[0]
        name = ""
        if noff != -1:
            p = moff + nlist + noff
            name = rsrc[p + 1:p + 1 + rsrc[p]].decode("mac_roman")
        print(f"{rtype.decode('mac_roman')} {rid:6} {size:7} {name}")
