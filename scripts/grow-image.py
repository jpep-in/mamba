# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Builds a larger system image from a partitioned one: new HFS volume
(hfsutils), boot blocks of the original, files of the root and of the System
Folder copied with both forks (MacBinary), System Folder blessed, then the
partition map and driver of the original (scripts/partition-image.py). The
original is not modified.

Usage: python3 -I scripts/grow-image.py ORIGINAL.hda OUTPUT.hda SIZE_MB
Variables: RETRO68_ROOT (hfsutils in bin/).
"""
import os
import struct
import subprocess
import sys
import tempfile

src, out, megabytes = sys.argv[1], sys.argv[2], int(sys.argv[3])
root = os.environ.get("RETRO68_ROOT",
                      os.path.join(os.path.dirname(__file__), "..", "..", "Retro68-build", "toolchain"))
work = tempfile.mkdtemp(prefix="grow-image-", dir=os.path.dirname(os.path.abspath(out)))
env = dict(os.environ, HOME=work)


def hfs(*args, capture=False):
    r = subprocess.run([os.path.join(root, "bin", args[0]), *args[1:]], env=env, check=True,
                       capture_output=capture)
    return r.stdout.decode("mac_roman") if capture else None


image = open(src, "rb").read()
start = None
for i in range(1, 64):
    entry = image[i * 512:(i + 1) * 512]
    if entry[:2] != b"PM":
        break
    if entry[48:80].split(b"\0")[0] == b"Apple_HFS":
        start = struct.unpack(">I", entry[8:12])[0]
volume = os.path.join(work, "old.hfs")
open(volume, "wb").write(image[start * 512:])

copies = []
hfs("hmount", volume, capture=True)
for folder in (":", ":System Folder:"):
    for name in hfs("hls", "-1a", folder, capture=True).splitlines():
        if not name or (folder == ":" and name in ("System Folder", "Desktop")):
            continue
        host = os.path.join(work, f"f{len(copies)}.bin")
        try:
            hfs("hcopy", "-m", folder + name, host)
            copies.append((folder, host))
        except subprocess.CalledProcessError:
            print(f"skipped (folder?): {folder}{name}")
hfs("humount")

new = os.path.join(work, "new.hfs")
open(new, "wb").truncate(megabytes * 1024 * 1024)
hfs("hformat", "-l", "System 6.0.8", new, capture=True)
with open(new, "r+b") as f:
    f.write(image[start * 512:start * 512 + 1024])          # boot blocks
hfs("hmount", new, capture=True)
hfs("hmkdir", ":System Folder")
for folder, host in copies:
    hfs("hcopy", "-m", host, folder)
hfs("hattrib", "-b", ":System Folder")
hfs("humount")
subprocess.run([sys.executable, "-I", os.path.join(os.path.dirname(__file__), "partition-image.py"),
                src, new, out], check=True)
print(f"{len(copies)} files copied")
