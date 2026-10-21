#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Emulated comparison bench: AppleShare and Mamba on the same files, inside
# the Podman machine. Snow runs there (snow-runner built with --features tap)
# with its DaynaPORT card on the tap interface of run.sh start-emulated,
# where atalkd and Samba answer. The real Finder starts; the clicks given as
# options mount the AppleShare volume from the Chooser and open MambaTest,
# which in bench mode mounts the SMB share, times the same reads on both
# volumes, then shuts the Macintosh down.
# docs/en/notes/bn-04-appleshare-comparison.md.
#
# Usage: experiments/netatalk/snow-bench.sh [snow-runner options...]
# Variables: MAMBA_MACHINE (SE30 by default, or Plus), MAMBA_SECONDS (600),
# MAMBA_IMAGE (partitioned system image, the network image of NT-01 by
# default), MAMBA_HOST_IP (server address for MacTCP, 10.0.0.1 by default).
# Prerequisites: run.sh start-emulated, build/snow-runner-linux (see BN-04),
# build/snow/reseau/system608-reseau.hda and pram-reseau.bin (NT-01);
# for the SE/30, build/netatalk/pram-se30.bin (BN-04).
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${HERE}/../.." && pwd)"
RETRO68_ROOT="${RETRO68_ROOT:-${REPO_ROOT}/../Retro68-build/toolchain}"
NET="${REPO_ROOT}/build/snow/reseau"
OUT="${REPO_ROOT}/build/netatalk/emulated"
RUNNER="${REPO_ROOT}/build/snow-runner-linux/release/snow-runner"
ROMS="$HOME/Documents/MacEmulator/ROMs/Old_World_Mac_Roms"
ACCOUNT="${REPO_ROOT}/build/libsmb2/samba/test.env"

[ -x "$RUNNER" ] || { echo "Linux snow-runner missing: see BN-04" >&2; exit 1; }
podman ps --format '{{.Names}}' | grep -qx mamba-afp || { echo "Run run.sh start-emulated first." >&2; exit 1; }
cmake --build "${REPO_ROOT}/build/retro68" >/dev/null || { echo "Build failed" >&2; exit 1; }

# hfsutils keeps its current volume in $HOME/.hcwd: not in the home folder.
hfs() { HOME="$OUT" "${RETRO68_ROOT}/bin/$@"; }

rm -rf "$OUT/run"
mkdir -p "$OUT/run"
disk="$OUT/disk.hda"
cp "${MAMBA_IMAGE:-${NET}/system608-reseau.hda}" "$disk"
hfs hmount "$disk" >/dev/null
# System Folder by its name on the volume: "System Folder", or "Dossier
# Système" (MacRoman) on a French system.
sf=":$(hfs hls -1 ":" | grep -a -m1 -E '^(System Folder|Dossier Syst)')"
# Responder asks for the Macintosh name at boot on a system never named.
[ -n "${MAMBA_IMAGE:-}" ] || hfs hdel "${sf}:Responder" 2>/dev/null || true
# The Mamba Chooser extension of the image, if any, gives way to this build.
hfs hdel "${sf}:Mamba" 2>/dev/null || true
hfs hcopy -m "${REPO_ROOT}/build/retro68/Mamba.bin" "${sf}:"
hfs hcopy -m "${REPO_ROOT}/build/retro68/MambaTest.bin" ":"
printf '%s 7777 445\n' "${MAMBA_HOST_IP:-10.0.0.1}" > "$OUT/host.txt"
hfs hcopy -t "$OUT/host.txt" "${sf}:Mamba Host"
# Test account, user then password; never printed.
(. "$ACCOUNT" && printf '%s\n%s\n' "$MAMBA_SMB_USER" "$MAMBA_SMB_PASSWORD") > "$OUT/account.txt"
chmod 600 "$OUT/account.txt"
hfs hcopy -t "$OUT/account.txt" "${sf}:Mamba Account"
rm -f "$OUT/account.txt"
: > "$OUT/bench.txt"
hfs hcopy -t "$OUT/bench.txt" "${sf}:Mamba Bench"
hfs humount
# PRAM: AppleTalk on EtherTalk, $E0-$E3 (NT-01). On the Plus, 00 00 00 0A.
# The SE/30 ROM resets that PRAM (it comes from the Plus); its own PRAM,
# saved by a first run, holds 80 00 00 0A: without the high bit of $E0,
# EtherTalk fails at startup on the SE/30 (BN-04).
pram="${NET}/pram-reseau.bin"
[ "${MAMBA_MACHINE:-SE30}" = SE30 ] && pram="${REPO_ROOT}/build/netatalk/pram-se30.bin"
cp "$pram" "$OUT/run/pram.bin"

opts=(--rom "$ROMS/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM")
if [ "${MAMBA_MACHINE:-SE30}" = SE30 ]; then
    opts=(--rom "$ROMS/256KB ROMs/1988-09 - 97221136 - Mac II FDHD & IIx & IIcx.ROM"
          --model SE30 --video-rom "${REPO_ROOT}/build/snow/systemes/se30-video.rom")
fi
status=0
# Root in the machine for the tap interface; the repository and the ROMs
# are the host folders the machine shares.
podman run --rm --network host --cap-add NET_ADMIN --device /dev/net/tun --security-opt label=disable -e RUST_LOG \
    -v "${REPO_ROOT}:${REPO_ROOT}" -v "${ROMS}:${ROMS}:ro" docker.io/library/debian:bookworm-slim \
    "$RUNNER" "${opts[@]}" --hdd "0=$disk" --work-dir "$OUT/run" --pram "$OUT/run/pram.bin" \
    --ethernet 3 --tap snow0 --datetime "2026-10-21 12:00:00" --until MAMBA-END \
    --seconds "${MAMBA_SECONDS:-600}" --screenshot "$OUT/run/screen.png" "$@" || status=$?
printf '\n--- modem port ---\n'
tr '\r' '\n' < "$OUT/run/serie-a.log" | sed '/^$/d'
exit "$status"
