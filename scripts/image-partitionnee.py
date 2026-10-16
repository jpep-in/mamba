# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Enveloppe un volume HFS nu (images d'Infinite Mac) dans une carte de partitions
Apple, pour le disque SCSI de Snow, qui exige un driver.

Le Driver Descriptor Map, la carte et la partition du driver sont repris d'une
image partitionnée existante (le modèle, par exemple boot608.hda) ; la partition
Apple_HFS est redimensionnée au volume.

Usage : python3 -I scripts/image-partitionnee.py MODELE VOLUME SORTIE
"""
import struct
import sys

BLOCK = 512

model_path, volume_path, out_path = sys.argv[1:4]
model = open(model_path, "rb").read()
volume = open(volume_path, "rb").read()

if model[:2] != b"ER":
    sys.exit(f"{model_path} : pas de Driver Descriptor Map")
if volume[1024:1026] != b"BD":
    sys.exit(f"{volume_path} : pas un volume HFS nu (signature absente à l'offset 1024)")
if len(volume) % BLOCK:
    sys.exit(f"{volume_path} : taille non multiple de {BLOCK}")

# Entrée Apple_HFS de la carte du modèle : tout ce qui la précède est conservé.
hfs_index = hfs_start = None
for i in range(1, 64):
    entry = model[i * BLOCK:(i + 1) * BLOCK]
    if entry[:2] != b"PM":
        break
    start = struct.unpack(">I", entry[8:12])[0]
    if entry[48:80].split(b"\0")[0] == b"Apple_HFS":
        hfs_index, hfs_start = i, start
if hfs_index is None:
    sys.exit(f"{model_path} : aucune partition Apple_HFS")

blocks = len(volume) // BLOCK
head = bytearray(model[:hfs_start * BLOCK])
struct.pack_into(">I", head, 4, hfs_start + blocks)                     # sbBlkCount
entry = hfs_index * BLOCK
struct.pack_into(">I", head, entry + 12, blocks)                        # pmPartBlkCnt
struct.pack_into(">II", head, entry + 80, 0, blocks)                    # pmLgDataStart, pmDataCnt
open(out_path, "wb").write(bytes(head) + volume)
print(f"{out_path} : {hfs_start} blocs de carte et driver, volume de {blocks} blocs")
