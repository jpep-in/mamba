#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Matrice d'essais MambaTest sous Snow : Plus et SE/30, System 6.0.8 (base),
# 6.0.7 et 7.0.1, AppleShare présent. Affiche le bilan de chaque case ; les
# rapports complets restent dans build/snow/matrice/.
#
# Prérequis (hors Git) : build/snow/systemes/system6.0.7.hda et system7.0.1.hda,
# produits par scripts/image-partitionnee.py à partir des images d'Infinite Mac,
# et build/snow/systemes/se30-video.rom. Variables : MAMBA_ROM_PLUS, MAMBA_ROM_SE30.
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
ROMS="$HOME/Documents/MacEmulator/ROMs/Old_World_Mac_Roms"
ROM_PLUS="${MAMBA_ROM_PLUS:-$ROMS/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM}"
ROM_SE30="${MAMBA_ROM_SE30:-$ROMS/256KB ROMs/1988-09 - 97221136 - Mac II FDHD & IIx & IIcx.ROM}"
SYS="${REPO_ROOT}/build/snow/systemes"
OUT="${REPO_ROOT}/build/snow/matrice"
mkdir -p "$OUT"

declare -A image=(
    [6.0.8]="/Applications/Mini vMac/boot608.hda"
    [6.0.7]="$SYS/system6.0.7.hda"
    [7.0.1]="$SYS/system7.0.1.hda"
)
status=0
for machine in Plus SE30; do
    for version in 6.0.8 6.0.7 7.0.1; do
        log="$OUT/${machine}-${version}.log"
        opts=()
        rom="$ROM_PLUS"
        if [ "$machine" = SE30 ]; then
            rom="$ROM_SE30"
            opts=(--model SE30 --video-rom "$SYS/se30-video.rom")
        fi
        MAMBA_ROM="$rom" MAMBA_SYSTEM="${image[$version]}" \
            MAMBA_EXTENSIONS="${REPO_ROOT}/build/retro68/MambaTrace.bin" MAMBA_SECONDS=120 \
            "${REPO_ROOT}/scripts/banc-snow.sh" "${REPO_ROOT}/build/retro68/MambaTest.bin" \
            "${opts[@]}" > "$log" 2>&1
        code=$?
        [ "$code" = 0 ] || status=1
        bilan="$(LC_ALL=C grep -a -m1 '^bilan' "$log" || echo 'pas de bilan')"
        printf '%-5s %-6s code %s : %s\n' "$machine" "$version" "$code" "$bilan"
        LC_ALL=C grep -a '^ECHEC' "$log" | sed 's/^/      /'
    done
done
exit "$status"
