# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Construit une image système plus grande à partir d'une image partitionnée :
volume HFS neuf (hfsutils), blocs de boot de l'original, fichiers de la
racine et du System Folder recopiés avec leurs deux forks (MacBinary), System
Folder béni, puis carte de partitions et driver de l'original
(scripts/image-partitionnee.py). L'original n'est pas modifié.

Usage : python3 -I scripts/agrandir-image.py ORIGINAL.hda SORTIE.hda TAILLE_MO
Variables : RETRO68_ROOT (hfsutils dans bin/).
"""
import os
import struct
import subprocess
import sys
import tempfile

src, out, megabytes = sys.argv[1], sys.argv[2], int(sys.argv[3])
root = os.environ.get("RETRO68_ROOT",
                      os.path.join(os.path.dirname(__file__), "..", "..", "Retro68-build", "toolchain"))
work = tempfile.mkdtemp(prefix="agrandir-", dir=os.path.dirname(os.path.abspath(out)))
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
volume = os.path.join(work, "ancien.hfs")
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
            print(f"ignoré (dossier ?) : {folder}{name}")
hfs("humount")

new = os.path.join(work, "nouveau.hfs")
open(new, "wb").truncate(megabytes * 1024 * 1024)
hfs("hformat", "-l", "System 6.0.8", new, capture=True)
with open(new, "r+b") as f:
    f.write(image[start * 512:start * 512 + 1024])          # blocs de boot
hfs("hmount", new, capture=True)
hfs("hmkdir", ":System Folder")
for folder, host in copies:
    hfs("hcopy", "-m", host, folder)
hfs("hattrib", "-b", ":System Folder")
hfs("humount")
subprocess.run([sys.executable, "-I", os.path.join(os.path.dirname(__file__), "image-partitionnee.py"),
                src, new, out], check=True)
print(f"{len(copies)} fichiers recopiés")
