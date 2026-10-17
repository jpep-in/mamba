# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Rebuilds the forks of the Mamba RAM volume from the memory of the emulated
Mac and checks the resource files (header and map, IM I-128).

The addresses of the allocation blocks, of the node table and of the block
chaining are in the trace log header (scripts/trace-log.py); they are the
same from one boot to the next on the same bench. Dump these areas with
snow-runner --dump:
  --dump NODES,1320  --dump CHAINING,100  --dump ALLOCATION_BLOCKS,10000

Usage: python3 -I scripts/ram-volume-forks.py nodes.bin chaining.bin allocation.bin [name...]
Layout (RamNode in src/extension/ram_volume/ram_volume_internal.h, measured
with the toolchain): 102 bytes, name at 10, Finder Info at 42, dates at 74,
forks at 82 (10 bytes: eof, blocks, first block, content).
"""
import struct
import sys

NODE, FORK, BLOCK, IN_BLOCKS = 102, 10, 512, 4  # IN_BLOCKS: value of kInBlocks

nodes_raw, next_raw, blocks = (open(p, "rb").read() for p in sys.argv[1:4])
wanted = [w.encode("mac_roman") for w in sys.argv[4:]] or None
chain = struct.unpack(f">{len(next_raw) // 2}h", next_raw)


def fork_bytes(fork):
    eof, blocks, first, content = struct.unpack_from(">lhhB", fork)
    if content != IN_BLOCKS:
        return None, eof
    out, b = bytearray(), first
    for _ in range(blocks):
        if b < 0:
            break
        out += blocks[b * BLOCK:(b + 1) * BLOCK]
        b = chain[b]
    return bytes(out[:eof]), eof


def check_resources(data):
    """Consistency checks of a resource file (IM I-128)."""
    if len(data) < 16:
        return f"too short ({len(data)} bytes)"
    doff, moff, dlen, mlen = struct.unpack_from(">llll", data)
    problems = []
    if doff + dlen > len(data) or moff + mlen > len(data):
        problems.append(f"data {doff}+{dlen} or map {moff}+{mlen} outside the fork ({len(data)})")
        return "; ".join(problems)
    if data[moff:moff + 16] != data[:16]:
        problems.append("header copy in the map differs")
    tlist, nlist = struct.unpack_from(">hh", data, moff + 24)
    ntypes = struct.unpack_from(">h", data, moff + tlist)[0] + 1
    count = 0
    for t in range(ntypes):
        rtype, n, ref = struct.unpack_from(">4shh", data, moff + tlist + 2 + 8 * t)
        for r in range(n + 1):
            rid, name, attr_off = struct.unpack_from(">hhl", data, moff + tlist + ref + 12 * r)
            off = attr_off & 0xFFFFFF
            if off + 4 > dlen:
                problems.append(f"{rtype!r} {rid}: data at {off} outside the area ({dlen})")
                continue
            size = struct.unpack_from(">l", data, doff + off)[0]
            if off + 4 + size > dlen:
                problems.append(f"{rtype!r} {rid}: size {size} outside the area")
            count += 1
    summary = f"{ntypes} types, {count} resources, data {dlen}, map {mlen}"
    return summary + ("" if not problems else "; PROBLEMS: " + "; ".join(problems))


for i in range(len(nodes_raw) // NODE):
    node = nodes_raw[i * NODE:(i + 1) * NODE]
    cnid, parent, is_dir = struct.unpack_from(">llB", node)
    if cnid == 0:
        continue
    name = node[11:11 + node[10]]
    if wanted and name not in wanted:
        continue
    label = name.decode("mac_roman")
    if is_dir:
        print(f"{cnid:5} folder {label!r} parent {parent}")
        continue
    data, deof = fork_bytes(node[82:82 + FORK])
    rsrc, reof = fork_bytes(node[82 + FORK:82 + 2 * FORK])
    print(f"{cnid:5} file {label!r} parent {parent} type {node[42:46]!r} data {deof} "
          f"resources {reof}")
    if rsrc is not None and reof > 0:
        print("      resources:", check_resources(rsrc))
