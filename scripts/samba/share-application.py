#!/usr/bin/env python3
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Copies a MacBinary application into the "temoin" share of the running
witness Samba, as macOS would store it: data fork in the file, Finder Info in
the AFP_AfpInfo stream, resource fork in the AFP_Resource stream.

The application comes from the user's own disk images (build/snow/applications,
outside Git); nothing of it enters the repository or the container image.

Usage: share-application.py application.bin container
"""
import struct
import subprocess
import sys


def read_macbinary(path):
    data = open(path, "rb").read()
    if len(data) < 128 or data[0] != 0 or not 1 <= data[1] <= 63:
        sys.exit(f"{path}: not a MacBinary file")
    name = data[2:2 + data[1]].decode("mac_roman")
    type_creator = data[65:73]
    flags = data[73] & ~0x01                     # fInited cleared: Mamba places icons
    data_len, rsrc_len = struct.unpack(">II", data[83:91])
    rsrc_start = 128 + (data_len + 127) // 128 * 128
    return (name, type_creator, flags, data[128:128 + data_len],
            data[rsrc_start:rsrc_start + rsrc_len])


def afp_info(type_creator, flags):
    # 60 bytes: "AFP\0", version 1.0, reserved, backup date, then the Finder
    # Info (32 bytes) and the ProDOS fields, as in entrypoint.sh.
    finder_info = type_creator + bytes([flags, 0]) + bytes(22)
    return b"AFP\0" + bytes.fromhex("000001000000000080000000") + finder_info + bytes(12)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    name, type_creator, flags, data, rsrc = read_macbinary(sys.argv[1])
    container = sys.argv[2]
    if "/" in name or ":" in name:
        sys.exit(f"unexpected name: {name}")
    path = f"/srv/temoin/{name}"
    info = afp_info(type_creator, flags)
    assert len(info) == 60
    # streams_xattr keeps each stream in an extended attribute followed by a NUL.
    script = ('cat > "$1" && setfattr -n "user.DosStream.AFP_AfpInfo:\\$DATA" -v "$2" "$1"'
              ' && setfattr -n "user.DosStream.AFP_Resource:\\$DATA" -v "$3" "$1"')
    subprocess.run(["podman", "exec", "-i", container, "sh", "-c", script, "sh", path,
                    "0x" + (info + b"\0").hex(), "0x" + (rsrc + b"\0").hex()],
                   input=data, check=True)
    print(f"application on the share: {name} ({len(data)} + {len(rsrc)} bytes)")


if __name__ == "__main__":
    main()
