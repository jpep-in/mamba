# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Reconstruit les forks du volume Mamba à partir de la mémoire du Mac émulé et
vérifie les fichiers de ressources (en-tête et carte, IM I-128).

Les adresses des allocation blocks, de la table des nœuds et du chaînage des blocs sont
dans l'en-tête du journal (scripts/journal-mambatrace.py) ; elles sont
identiques d'un démarrage à l'autre du même banc. Vider ces zones avec
snow-runner --dump :
  --dump NŒUDS,1320  --dump BLOCS,100  --dump BLOCS_ALLOCATION,10000

Usage : python3 -I scripts/forks-mambatrace.py noeuds.bin chainage.bin allocation.bin [nom...]
Disposition (MambaTrace.c, mesurée avec la toolchain) : MambaNode 102 octets,
nom à 10, Finder Info à 42, dates à 74, forks à 82 (10 octets : eof, blocs,
premier bloc, contenu).
"""
import struct
import sys

NODE, FORK, BLOCK, IN_BLOCKS = 102, 10, 512, 4  # IN_BLOCKS : valeur de kInBlocks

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
    """Contrôles de cohérence d'un fichier de ressources (IM I-128)."""
    if len(data) < 16:
        return f"trop court ({len(data)} octets)"
    doff, moff, dlen, mlen = struct.unpack_from(">llll", data)
    problems = []
    if doff + dlen > len(data) or moff + mlen > len(data):
        problems.append(f"données {doff}+{dlen} ou carte {moff}+{mlen} hors du fork ({len(data)})")
        return "; ".join(problems)
    if data[moff:moff + 16] != data[:16]:
        problems.append("copie de l'en-tête dans la carte différente")
    tlist, nlist = struct.unpack_from(">hh", data, moff + 24)
    ntypes = struct.unpack_from(">h", data, moff + tlist)[0] + 1
    count = 0
    for t in range(ntypes):
        rtype, n, ref = struct.unpack_from(">4shh", data, moff + tlist + 2 + 8 * t)
        for r in range(n + 1):
            rid, name, attr_off = struct.unpack_from(">hhl", data, moff + tlist + ref + 12 * r)
            off = attr_off & 0xFFFFFF
            if off + 4 > dlen:
                problems.append(f"{rtype!r} {rid} : données à {off} hors zone ({dlen})")
                continue
            size = struct.unpack_from(">l", data, doff + off)[0]
            if off + 4 + size > dlen:
                problems.append(f"{rtype!r} {rid} : taille {size} hors zone")
            count += 1
    summary = f"{ntypes} types, {count} ressources, données {dlen}, carte {mlen}"
    return summary + ("" if not problems else " ; PROBLÈMES : " + " ; ".join(problems))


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
        print(f"{cnid:5} dossier {label!r} parent {parent}")
        continue
    data, deof = fork_bytes(node[82:82 + FORK])
    rsrc, reof = fork_bytes(node[82 + FORK:82 + 2 * FORK])
    print(f"{cnid:5} fichier {label!r} parent {parent} type {node[42:46]!r} données {deof} "
          f"ressources {reof}")
    if rsrc is not None and reof > 0:
        print("      ressources :", check_resources(rsrc))
