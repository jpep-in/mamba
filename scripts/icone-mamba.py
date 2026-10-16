# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Dessine l'icône originale du volume Mamba (ICN# 32×32 : image et masque).

Boîtier de disque marqué d'un petit serpent, relié par un câble à une ligne
réseau. Dessin propre à Mamba, sans reprise d'icône Apple.

Usage :
  python3 -I scripts/icone-mamba.py src/mambatrace/MambaIcon.h [apercu.png]
"""
import math
import struct
import sys
import zlib

W = H = 32
icon = [[0] * W for _ in range(H)]
mask = [[0] * W for _ in range(H)]


def setp(img, x, y, v=1):
    if 0 <= x < W and 0 <= y < H:
        img[y][x] = v


# Boîtier de disque : rectangle aux coins arrondis, biseau en bas et à droite.
X0, Y0, X1, Y1 = 2, 6, 29, 20
for y in range(Y0, Y1 + 1):
    for x in range(X0, X1 + 1):
        if (x in (X0, X1)) and (y in (Y0, Y1)):
            continue
        setp(mask, x, y)
        if x in (X0, X1) or y in (Y0, Y1):
            setp(icon, x, y)
for x in range(X0 + 1, X1):
    setp(icon, x, Y1 - 1)          # biseau inférieur
for y in range(Y0 + 1, Y1):
    setp(icon, X1 - 1, y)          # biseau droit
# Fente du lecteur et voyant.
for x in range(X0 + 4, X1 - 8):
    setp(icon, x, Y1 - 4)
for x in (X1 - 6, X1 - 5):
    setp(icon, x, Y1 - 4)

# Serpent : ondulation fine au-dessus de la fente, tête à droite.
for x in range(X0 + 4, X1 - 6):
    y = 11 + round(1.8 * math.sin((x - X0 - 4) * 2 * math.pi / 9.0))
    setp(icon, x, y)
hx = X1 - 6
hy = 11 + round(1.8 * math.sin((hx - X0 - 4) * 2 * math.pi / 9.0))
for dx, dy in ((0, 0), (1, -1), (2, -1), (1, 0), (2, 0), (3, 0), (1, 1), (2, 1)):
    setp(icon, hx + dx, hy + dy)

# Câble et ligne réseau.
for y in range(Y1 + 1, 26):
    for x in (15, 16):
        setp(icon, x, y)
        setp(mask, x, y)
for x in range(5, 27):
    for y in (26, 27):
        setp(icon, x, y)
        setp(mask, x, y)
for x, y in ((4, 25), (4, 26), (4, 27), (4, 28), (27, 25), (27, 26), (27, 27), (27, 28)):
    setp(icon, x, y)
    setp(mask, x, y)


def rows(img):
    out = []
    for y in range(H):
        v = 0
        for x in range(W):
            v = (v << 1) | img[y][x]
        out.append(v)
    return out


def c_bytes(vals):
    bs = b"".join(struct.pack(">I", v) for v in vals)
    return ",\n".join(
        "    " + ", ".join(f"0x{b:02X}" for b in bs[i:i + 16]) for i in range(0, len(bs), 16)
    )


header = f"""/*
 * Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * Icône du volume Mamba (ICN# : 128 octets d'image puis 128 de masque).
 * Fichier généré par scripts/icone-mamba.py : ne pas modifier à la main.
 */
#ifndef MAMBA_ICON_H
#define MAMBA_ICON_H

static const unsigned char kMambaIcon[256] = {{
{c_bytes(rows(icon))},
{c_bytes(rows(mask))}
}};

#endif
"""
open(sys.argv[1], "w", encoding="utf-8").write(header)

if len(sys.argv) > 2:
    # Aperçu agrandi ×8 : noir sur blanc, masque en gris clair.
    S = 8
    raw = b""
    for y in range(H * S):
        raw += b"\0"
        for x in range(W * S):
            px, py = x // S, y // S
            if icon[py][px]:
                raw += b"\x00\x00\x00"
            elif mask[py][px]:
                raw += b"\xff\xff\xff"
            else:
                raw += b"\xc0\xc0\xc0"

    def chunk(kind, data):
        c = struct.pack(">I", len(data)) + kind + data
        return c + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)

    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W * S, H * S, 8, 2, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b"")
    open(sys.argv[2], "wb").write(png)
