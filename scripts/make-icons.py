# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes Mamba's icon resources, with their masks, from the pixel source
of the volume icon, assets/icon/mamba-32.txt (32 rows of 32 characters, '#'
black, '.' white):

- volume_icon.h: the volume icon, returned by the .Mamba driver to the
  Finder through Control 21 and 22 (Inside Macintosh V-470);
- custom_icon_fork.h: the resource fork of the invisible "Icon\\r" file that
  the SMB volume serves at its root under System 7, with the 'ICN#', 'icl8'
  and 'icl4' -16455 (kCustomIconResource): the Finder of System 7 shows them
  as the volume's icon when the root folder has the kHasCustomIcon flag
  (Inside Macintosh: More Macintosh Toolbox, 1-122 for the fork's layout,
  9-24 for the custom icon);
- file_icon.r: the 'ICN#' 128 of the "Mamba" file's bundle, the same icon,
  shown by the Chooser and the Finder, and its colour versions 'icl8' 128
  and 'icl4' 128 from assets/icon/mamba-colour-32.txt, which the Finder of
  System 7 shows instead. The Chooser has no icon of its own for an RDEV
  file: it shows the file's bundle icon. A driver's volume icon has no
  colour version: it stays in black and white.

An 'ICN#' holds 128 bytes of image then 128 bytes of mask, four bytes per
row, top row first, high bit first, 1 = black. The mask is the icon's
silhouette: every pixel that the white pixels connected to the border cannot
reach, so that enclosed white areas stay opaque over the desktop. The colour
icons have no mask of their own: the Finder takes the 'ICN#' one. An 'icl8'
holds one index of the default 8-bit colour table per pixel, an 'icl4' one
index of the default 4-bit table per half byte, high half first (Inside
Macintosh: More Macintosh Toolbox, 9-23; Imaging With QuickDraw, 4-92).
The files are rewritten only when they change.

Usage: python3 -I scripts/make-icons.py volume_icon.h custom_icon_fork.h file_icon.r
       python3 -I scripts/make-icons.py --colour-png OUT.png SCALE
The second form writes the colour icon as a PNG, each pixel SCALE times
larger, transparent outside its mask: the picture of the colour splash
screen of the installer (installer/make-splash.sh)."""
import pathlib
import struct
import sys
import zlib

SIZE = 32
ASSETS = pathlib.Path(__file__).resolve().parent.parent / "assets" / "icon"


def read_pixels(stem):
    path = ASSETS / f"{stem}-32.txt"
    rows = path.read_text(encoding="ascii").splitlines()
    if len(rows) != SIZE or any(len(r) != SIZE or set(r) - {".", "#"} for r in rows):
        sys.exit(f"{path}: 32 rows of 32 '#' or '.' expected")
    return rows


# The colours of assets/icon/mamba-colour-32.txt: each one of the default 8-bit
# table, and its index in the default 4-bit table, chosen by hue rather than
# by distance (the nearest to the purple is a gray).
COLOURS = {".": (0xFFFFFF, 0), "#": (0x000000, 15), "l": (0xCCCCFF, 12), "c": (0xCCCCCC, 12),
           "G": (0x00AA00, 8), "t": (0x996633, 11), "r": (0xDD0000, 3), "g": (0x66CC33, 8),
           "y": (0xFFCC00, 1), "o": (0xFF6600, 2), "p": (0x993399, 5), "b": (0x0099CC, 7)}


def default_8bit():
    """The default 8-bit colour table: a 6 x 6 x 6 cube from white, then
    ramps of red, green, blue and gray, then black."""
    steps = [0xFF, 0xCC, 0x99, 0x66, 0x33, 0x00]
    table = [(r, g, b) for r in steps for g in steps for b in steps][:215]
    ramp = [0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11]
    table += [(v, 0, 0) for v in ramp] + [(0, v, 0) for v in ramp] + [(0, 0, v) for v in ramp]
    table += [(v, v, v) for v in ramp] + [(0, 0, 0)]
    return table


def read_colours(mono):
    """The colour source, checked against the 1-bit icon: a white pixel stays
    white or takes a colour, a black one stays black or takes a colour."""
    path = ASSETS / "mamba-colour-32.txt"
    rows = path.read_text(encoding="ascii").splitlines()
    if len(rows) != SIZE or any(len(r) != SIZE or set(r) - set(COLOURS) for r in rows):
        sys.exit(f"{path}: 32 rows of 32 characters among {''.join(COLOURS)} expected")
    for y in range(SIZE):
        for x in range(SIZE):
            if (mono[y][x], rows[y][x]) in ((".", "#"), ("#", ".")):
                sys.exit(f"{path}: row {y + 1}, column {x + 1} differs from mamba-32.txt")
    return rows


def colour_icons(rows):
    """'icl8' and 'icl4' data: the 8-bit index of each colour, and its 4-bit one."""
    rgb = lambda c: (c >> 16, c >> 8 & 0xFF, c & 0xFF)
    table8 = default_8bit()
    index8 = {k: table8.index(rgb(v)) for k, (v, _) in COLOURS.items()}
    index4 = {k: i for k, (_, i) in COLOURS.items()}
    icl8 = bytes(index8[ch] for row in rows for ch in row)
    icl4 = bytes(index4[row[x]] << 4 | index4[row[x + 1]] for row in rows for x in range(0, SIZE, 2))
    return icl8, icl4


def silhouette(rows):
    outside = set()
    pending = [(x, y) for x in range(SIZE) for y in (0, SIZE - 1)]
    pending += [(x, y) for y in range(SIZE) for x in (0, SIZE - 1)]
    while pending:
        x, y = pending.pop()
        if not (0 <= x < SIZE and 0 <= y < SIZE) or (x, y) in outside or rows[y][x] == "#":
            continue
        outside.add((x, y))
        pending += [(x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)]
    return ["".join("." if (x, y) in outside else "#" for x in range(SIZE)) for y in range(SIZE)]


def icn(rows):
    """'ICN#' data: image then mask."""
    pack = lambda rs: b"".join(int(r.replace("#", "1").replace(".", "0"), 2).to_bytes(4, "big")
                               for r in rs)
    return pack(rows) + pack(silhouette(rows))


def write_if_changed(path, text):
    path = pathlib.Path(path)
    if not path.is_file() or path.read_text(encoding="ascii") != text:
        path.write_text(text, encoding="ascii")


HEADER = """/* Copyright (C) 2026  Jonathan Pepin
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * {what}
 * Generated by scripts/make-icons.py from {source}: do not edit. */
"""

def write_colour_png(path, scale):
    """The colour icon as an RGBA PNG, transparent outside the 'ICN#' mask."""
    mono = read_pixels("mamba")
    colours, mask = read_colours(mono), silhouette(mono)
    rows = []
    for y in range(SIZE * scale):
        row = bytearray(b"\0")  # PNG filter: none
        for x in range(SIZE * scale):
            c = COLOURS[colours[y // scale][x // scale]][0]
            opaque = mask[y // scale][x // scale] == "#"
            row += bytes((c >> 16, c >> 8 & 0xFF, c & 0xFF, 255)) if opaque else bytes(4)
        rows.append(bytes(row))
    chunk = lambda kind, body: (struct.pack(">I", len(body)) + kind + body
                                + struct.pack(">I", zlib.crc32(kind + body)))
    side = SIZE * scale
    pathlib.Path(path).write_bytes(b"\x89PNG\r\n\x1a\n"
                                   + chunk(b"IHDR", struct.pack(">IIBBBBB", side, side, 8, 6, 0, 0, 0))
                                   + chunk(b"IDAT", zlib.compress(b"".join(rows))) + chunk(b"IEND", b""))


if sys.argv[1:2] == ["--colour-png"]:
    write_colour_png(sys.argv[2], int(sys.argv[3]))
    sys.exit(0)

volume_h, fork_h, file_r = sys.argv[1:4]

mono = read_pixels("mamba")
data = icn(mono)
icl8, icl4 = colour_icons(read_colours(mono))
lines = ",\n".join("    " + ", ".join(f"0x{b:02X}" for b in data[i:i + 16])
                   for i in range(0, len(data), 16))
write_if_changed(volume_h, HEADER.format(
    what="Mamba volume icon (ICN#: 128 bytes of image then 128 of mask).",
    source="assets/icon/mamba-32.txt")
    + "#ifndef MAMBA_VOLUME_ICON_H\n#define MAMBA_VOLUME_ICON_H\n\n"
    + "static const unsigned char kMambaIcon[256] = {\n" + lines + "\n};\n\n#endif\n")

def resource_fork(resources, ident):
    """A resource fork holding one resource of each type, all of ID ident:
    header, data at 256 (as the File Manager's own forks), then the map with
    its type list and reference lists; no names, no attributes."""
    data = b"".join(struct.pack(">I", len(body)) + body for _, body in resources)
    types = len(resources)
    type_list = struct.pack(">h", types - 1)
    refs, offset = b"", 0
    for i, (kind, body) in enumerate(resources):
        type_list += kind.encode("ascii") + struct.pack(">hh", 0, 2 + 8 * types + 12 * i)
        refs += struct.pack(">hhI", ident, -1, offset) + bytes(4)  # attributes 0: high byte
        offset += 4 + len(body)
    map_body = bytes(16 + 4 + 2 + 2) + struct.pack(">hh", 28, 28 + len(type_list) + len(refs))
    resource_map = map_body + type_list + refs
    header = struct.pack(">IIII", 256, 256 + len(data), len(data), len(resource_map))
    return header + bytes(240) + data + header + resource_map[16:]


def c_bytes(data):
    return ",\n".join("    " + ", ".join(f"0x{b:02X}" for b in data[i:i + 16])
                      for i in range(0, len(data), 16))


fork = resource_fork([("ICN#", data), ("icl8", icl8), ("icl4", icl4)], -16455)
write_if_changed(fork_h, HEADER.format(
    what="Resource fork of the \"Icon\\r\" file of the SMB volume: 'ICN#', 'icl8'\n"
         " * and 'icl4' -16455, the volume's colour icon under System 7.",
    source="assets/icon/mamba-32.txt and mamba-colour-32.txt")
    + "#ifndef MAMBA_CUSTOM_ICON_FORK_H\n#define MAMBA_CUSTOM_ICON_FORK_H\n\n"
    + f"enum {{ kCustomIconForkSize = {len(fork)} }};\n\n"
    + "static const unsigned char kCustomIconFork[kCustomIconForkSize] = {\n" + c_bytes(fork)
    + "\n};\n\n#endif\n")


def rez_data(kind, data):
    lines = "\n".join(f'\t$"{data[i:i + 16].hex().upper()}"' for i in range(0, len(data), 16))
    return f"data '{kind}' (128) {{\n" + lines + "\n};\n"


write_if_changed(file_r, HEADER.format(
    what="Icon of the \"Mamba\" file, through its bundle (ICN#: image then mask;\n"
         " * icl8 and icl4: colour versions, shown by the Finder of System 7).",
    source="assets/icon/mamba-32.txt and mamba-colour-32.txt")
    + rez_data("ICN#", data) + rez_data("icl8", icl8) + rez_data("icl4", icl4))
