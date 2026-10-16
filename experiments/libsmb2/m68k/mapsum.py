# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Résume une carte d'édition de liens GNU ld par fichier objet conservé.

Usage : python3 -I mapsum.py mesure.map > tailles.tsv
Colonnes : code, noms MacsBug, données constantes, données, bss, autres.
Les sections de débogage, absentes de la ressource plate, sont ignorées.
Repris de la sonde de compilation du 16 octobre 2026.
"""
import collections
import re
import sys

text = open(sys.argv[1], encoding="utf-8", errors="replace").read()
body = text.split("Linker script and memory map", 1)[1]
full = re.compile(r"^\s(\S+)\s+0x[0-9a-f]+\s+0x([0-9a-f]+)\s+(\S+)$")
name_only = re.compile(r"^\s(\.\S+)$")
cont = re.compile(r"^\s+0x[0-9a-f]+\s+0x([0-9a-f]+)\s+(\S+)$")
rows = collections.defaultdict(collections.Counter)
pending = None


def kind(section):
    if section.endswith(".macsbug"):
        return "macsbug"
    for prefix, k in ((".text", "code"), (".rodata", "rodata"), (".data", "data"), (".bss", "bss")):
        if section.startswith(prefix):
            return k
    return "bss" if section == "COMMON" else "autre"


for line in body.splitlines():
    m = full.match(line)
    if m:
        section, size, obj = m.group(1), int(m.group(2), 16), m.group(3)
    else:
        m = name_only.match(line)
        if m:
            pending = m.group(1)
            continue
        m = cont.match(line)
        if not (m and pending):
            continue
        section, size, obj = pending, int(m.group(1), 16), m.group(2)
    pending = None
    # Débogage et commentaires ne sont pas chargés dans la ressource plate.
    if section.startswith((".debug", ".comment")):
        continue
    if size == 0 or not (obj.endswith(".o") or obj.endswith(")")):
        continue
    # Objet d'archive « libc.a(printf.o) » : rattacher à l'archive.
    name = obj.split("/")[-1]
    name = name.split("(")[0] if "(" in name else name[:-2]
    rows[name][kind(section)] += size

cols = ("code", "macsbug", "rodata", "data", "bss", "autre")
total = collections.Counter()
print("fichier\t" + "\t".join(cols))
for name in sorted(rows):
    r = rows[name]
    print(name + "\t" + "\t".join(str(r[c]) for c in cols))
    total.update(r)
print("TOTAL\t" + "\t".join(str(total[c]) for c in cols))
