#!/usr/bin/env python3
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Build Mamba's adopted icon assets with the Python standard library.

Run from any directory. With --check, report missing or stale assets
without writing files. The editable sources are the *-32.txt pixel matrices.
"""
import argparse
from pathlib import Path
import struct
import sys
import zlib

ROOT = Path(__file__).resolve().parent
SIZE = 32
ZOOM = 16
ICONS = (
    ("mamba", "Mamba: snake supporting a file tray"),
    ("mamba-extension", "Mamba extension: two Macintosh computers and a snake"),
)


def read_pixels(stem):
    filename = f"{stem}-32.txt"
    rows = (ROOT / filename).read_text(encoding="ascii").splitlines()
    if len(rows) != SIZE or any(len(row) != SIZE for row in rows):
        raise ValueError(f"{filename} must contain exactly 32 rows of 32 pixels")
    if any(set(row) - {".", "#"} for row in rows):
        raise ValueError(f"{filename} accepts only '#' (black) and '.' (white)")
    return rows


def pack_bitmap(rows):
    """Pack four bytes per row, top to bottom, MSB first, 1 = black."""
    return b"".join(
        int("".join("1" if pixel == "#" else "0" for pixel in row), 2).to_bytes(4, "big")
        for row in rows
    )


def png_chunk(kind, data):
    payload = kind + data
    return (struct.pack(">I", len(data)) + payload
            + struct.pack(">I", zlib.crc32(payload) & 0xFFFFFFFF))


def make_png(rows, scale):
    """Encode 1-bit grayscale PNG; repeat native pixels without interpolation."""
    width = SIZE * scale
    scanlines = []
    for row in rows:
        # PNG grayscale uses 0 = black, 1 = white, unlike the raw bitmap.
        bits = "".join(("0" if pixel == "#" else "1") * scale for pixel in row)
        scanline = b"\0" + int(bits, 2).to_bytes(width // 8, "big")
        scanlines.extend([scanline] * scale)
    header = struct.pack(">IIBBBBB", width, width, 1, 0, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", header)
            + png_chunk(b"IDAT", zlib.compress(b"".join(scanlines), 9))
            + png_chunk(b"IEND", b""))


def make_bmp(bitmap):
    """Encode uncompressed 1-bit BMP with black/white palette, bottom row first."""
    # A 32-pixel scanline already occupies the required multiple of four bytes.
    pixels = b"".join(
        bytes(value ^ 0xFF for value in bitmap[offset:offset + 4])
        for offset in range(124, -1, -4)
    )
    palette = b"\x00\x00\x00\x00\xff\xff\xff\x00"
    offset = 14 + 40 + len(palette)
    header = struct.pack("<2sIHHI", b"BM", offset + len(pixels), 0, 0, offset)
    dib = struct.pack("<IiiHHIIiiII", 40, SIZE, SIZE, 1, 1, 0,
                      len(pixels), 2835, 2835, 2, 2)
    return header + dib + palette + pixels


def svg_path(rows):
    """Trace horizontal marked runs on the native grid, without smoothing."""
    segments = []
    for y, row in enumerate(rows):
        x = 0
        while x < SIZE:
            if row[x] == ".":
                x += 1
                continue
            end = x + 1
            while end < SIZE and row[end] == "#":
                end += 1
            length = end - x
            segments.append(f"M{x} {y}h{length}v1h-{length}z")
            x = end
    return " ".join(segments)


def silhouette(rows):
    """Keep the outlines and enclosed white areas opaque over the desktop."""
    outside = set()
    pending = ([(x, y) for x in range(SIZE) for y in (0, SIZE - 1)]
               + [(x, y) for y in range(SIZE) for x in (0, SIZE - 1)])
    while pending:
        x, y = pending.pop()
        if not (0 <= x < SIZE and 0 <= y < SIZE):
            continue
        if (x, y) in outside or rows[y][x] == "#":
            continue
        outside.add((x, y))
        # Four-connected white pixels cannot cross a diagonal black outline.
        pending.extend(((x - 1, y), (x + 1, y), (x, y - 1), (x, y + 1)))
    return ["".join("." if (x, y) in outside else "#" for x in range(SIZE))
            for y in range(SIZE)]


def make_svg(rows, title):
    """Place the opaque icon over a fine 50% black/white desktop pattern."""
    white_path = svg_path(silhouette(rows))
    black_path = svg_path(rows)
    return (f'<svg xmlns="http://www.w3.org/2000/svg" width="128" height="128" '
            f'viewBox="0 0 {SIZE} {SIZE}" shape-rendering="crispEdges" '
            'role="img" aria-labelledby="title">\n'
            f'  <title id="title">{title}</title>\n'
            '  <defs>\n'
            '    <pattern id="desktop" patternUnits="userSpaceOnUse" width="0.5" height="0.5">\n'
            '      <rect width="0.5" height="0.5" fill="white"/>\n'
            '      <path d="M0 0h0.25v0.25H0z M0.25 0.25H0.5V0.5H0.25z" fill="black"/>\n'
            '    </pattern>\n'
            '  </defs>\n'
            f'  <rect width="{SIZE}" height="{SIZE}" fill="url(#desktop)"/>\n'
            f'  <path d="{white_path}" fill="white"/>\n'
            f'  <path d="{black_path}" fill="black"/>\n'
            '</svg>\n').encode("utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true",
                        help="check that generated assets match the pixel source")
    args = parser.parse_args()
    try:
        products = {}
        for stem, title in ICONS:
            rows = read_pixels(stem)
            bitmap = pack_bitmap(rows)
            products.update({
                f"{stem}.svg": make_svg(rows, title),
                f"{stem}-32.bits": bitmap,
                f"{stem}-32.bmp": make_bmp(bitmap),
                f"{stem}-32.png": make_png(rows, 1),
                f"{stem}-zoom.png": make_png(rows, ZOOM),
            })
        stale = []
        for name, data in products.items():
            path = ROOT / name
            matches = path.is_file() and path.read_bytes() == data
            if args.check:
                if not matches:
                    stale.append(name)
            elif not matches:
                path.write_bytes(data)
        if stale:
            for name in stale:
                print(f"{name}: missing or stale; run assets/icon/build.py", file=sys.stderr)
            return 1
    except (OSError, ValueError) as error:
        print(f"Icon asset build failed: {error}", file=sys.stderr)
        return 1
    action = "Checked" if args.check else "Built"
    print(f"{action} {len(products)} icon assets from {len(ICONS)} 32x32 sources (PNG zoom x{ZOOM}).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
