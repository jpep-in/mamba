#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# System 6 bench under Snow: installs a Mamba application as the startup
# application of a copy of the base image, boots the emulated Macintosh
# without a window and prints what the application writes on the modem port.
#
# Usage: scripts/snow-bench.sh [application.bin | --finder] [snow-runner options...]
# --finder keeps the real Finder and waits for no marker: the run lasts
# MAMBA_SECONDS seconds (60 by default).
# Variables: MAMBA_ROM, MAMBA_SYSTEM (original partitioned SCSI image, see
# scripts/partition-image.py), MAMBA_APPLICATIONS, MAMBA_EXTENSIONS, MAMBA_REMOVE,
# MAMBA_HOST, MAMBA_ACCOUNT, MAMBA_SHARE, MAMBA_DISCOVERY, MAMBA_CONNECT, MAMBA_LOOP, MAMBA_DATETIME (clock of the
# emulated Macintosh, fixed by default), RETRO68_ROOT. SE/30: MAMBA_ROM on
# the 97221136 ROM and the --model SE30 option.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RETRO68_ROOT="${RETRO68_ROOT:-${REPO_ROOT}/../Retro68-build/toolchain}"
MAMBA_ROM="${MAMBA_ROM:-$HOME/Documents/MacEmulator/ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM}"
MAMBA_SYSTEM="${MAMBA_SYSTEM:-/Applications/Mini vMac/boot608.hda}"
SNOW="${REPO_ROOT}/build/snow"
RUNNER="${REPO_ROOT}/build/snow-runner/release/snow-runner"
APP="${1:-${REPO_ROOT}/build/retro68/MambaTest.bin}"
[ $# -gt 0 ] && shift
FINDER=0
[ "$APP" = "--finder" ] && FINDER=1

[ -x "$RUNNER" ] || { echo "snow-runner missing: see tools/snow-runner/README.md" >&2; exit 1; }
# Default application: rebuilt on every run so that a stale binary never runs.
if [ "$FINDER" = 1 ] || [ "$APP" = "${REPO_ROOT}/build/retro68/MambaTest.bin" ]; then
    cmake --build "${REPO_ROOT}/build/retro68" >/dev/null || { echo "Build failed" >&2; exit 1; }
fi
[ "$FINDER" = 1 ] || [ -f "$APP" ] || { echo "Application missing: $APP (cmake --build build/retro68)" >&2; exit 1; }

# hfsutils keeps its current volume in $HOME/.hcwd: not in the home folder.
hfs() { HOME="$SNOW" "${RETRO68_ROOT}/bin/$@"; }

mkdir -p "${SNOW}/base" "${SNOW}/bench"

# Base image, one per system: the original image without Responder, which
# stops the boot asking for the Macintosh name, nor the System 6 printer
# drivers the bench never uses (the 2 MB System 6.0.8 image has no room
# left for MambaTest and MambaTrace otherwise). The original is never
# modified; delete the base image for it to be derived again.
system_name="$(basename "${MAMBA_SYSTEM%.*}")"
[ "$system_name" = boot608 ] && system_name=system608
base="${SNOW}/base/${system_name}-mamba.img"
if [ ! -f "$base" ]; then
    cp "$MAMBA_SYSTEM" "$base"
    hfs hmount "$base" >/dev/null
    for f in Responder LaserWriter "Personal LaserWriter SC" "LQ ImageWriter" \
             "LQ AppleTalk ImageWriter"; do
        hfs hdel ":System Folder:$f" 2>/dev/null || true
    done
    hfs humount
fi

# Bench disk: the application replaces the Finder, which System 6 launches at boot.
disk="${SNOW}/bench/disk.img"
cp "$base" "$disk"
hfs hmount "$disk" >/dev/null
if [ "$FINDER" = 0 ]; then
    hfs hrename ":System Folder:Finder" ":System Folder:Finder.orig"
    hfs hcopy -m "$APP" ":System Folder:Finder"
fi
# MAMBA_APPLICATIONS: MacBinary applications copied to the root, separated by ",".
IFS=',' read -r -a applications <<< "${MAMBA_APPLICATIONS:-}"
for f in "${applications[@]}"; do
    [ -n "$f" ] || continue
    hfs hcopy -m "$f" ":"
    echo "application: $(basename "$f")"
done
# MAMBA_EXTENSIONS: MacBinary extensions copied to the System Folder (System 6)
# or to its Extensions folder (System 7), separated by ",".
ext_dir=":System Folder:"
# hls returns 0 even for a missing path: test the System Folder listing.
hfs hls -1 ":System Folder:" | grep -qx Extensions && ext_dir=":System Folder:Extensions:"
IFS=',' read -r -a extensions <<< "${MAMBA_EXTENSIONS:-}"
for f in "${extensions[@]}"; do
    [ -n "$f" ] || continue
    hfs hcopy -m "$f" "$ext_dir"
    echo "extension: $(basename "$f") in $ext_dir"
done
# MAMBA_HOST: "address echo_port [smb_port]" of the host servers for the
# network tests, left in the "Mamba Host" text file of the System Folder.
if [ -n "${MAMBA_HOST:-}" ]; then
    printf '%s\n' "$MAMBA_HOST" > "${SNOW}/bench/mamba-host.txt"
    hfs hcopy -t "${SNOW}/bench/mamba-host.txt" ":System Folder:Mamba Host"; echo "host: $MAMBA_HOST"
fi
# MAMBA_ACCOUNT: text file (user, password) left as "Mamba Account" in the
# System Folder; its content is never printed.
if [ -n "${MAMBA_ACCOUNT:-}" ]; then
    hfs hcopy -t "$MAMBA_ACCOUNT" ":System Folder:Mamba Account"; echo "test account copied"
fi
# MAMBA_SHARE: share mounted in connect mode, left as "Mamba Share".
if [ -n "${MAMBA_SHARE:-}" ]; then
    printf '%s\n' "$MAMBA_SHARE" > "${SNOW}/bench/mamba-share.txt"
    hfs hcopy -t "${SNOW}/bench/mamba-share.txt" ":System Folder:Mamba Share"; echo "share: $MAMBA_SHARE"
fi
# MAMBA_DISCOVERY: explicit discovery targets for the Chooser, "a.b.c.d port
# mdns|nbns" separated by ",", left as "Mamba Discovery" (under Snow the
# subnet of the emulated Mac is the NAT's and holds no server).
if [ -n "${MAMBA_DISCOVERY:-}" ]; then
    printf '%s\n' "${MAMBA_DISCOVERY//,/$'\n'}" > "${SNOW}/bench/mamba-discovery.txt"
    hfs hcopy -t "${SNOW}/bench/mamba-discovery.txt" ":System Folder:Mamba Discovery"; echo "discovery: $MAMBA_DISCOVERY"
fi
# MAMBA_CONNECT=1: "Mamba Connect" file, MambaTest in connect-only mode.
if [ "${MAMBA_CONNECT:-0}" = 1 ]; then
    : > "${SNOW}/bench/mamba-connect.txt"
    hfs hcopy -t "${SNOW}/bench/mamba-connect.txt" ":System Folder:Mamba Connect"; echo "connect mode"
fi
# MAMBA_LOOP=N: "Mamba Loop" file, MambaTest connects and disconnects N times.
if [ -n "${MAMBA_LOOP:-}" ]; then
    printf '%s\n' "$MAMBA_LOOP" > "${SNOW}/bench/mamba-loop.txt"
    hfs hcopy -t "${SNOW}/bench/mamba-loop.txt" ":System Folder:Mamba Loop"; echo "connect loop: $MAMBA_LOOP"
fi
# MAMBA_REMOVE: System Folder files removed from this copy, separated by ",".
IFS=',' read -r -a remove <<< "${MAMBA_REMOVE:-}"
for f in "${remove[@]}"; do
    [ -n "$f" ] || continue
    hfs hdel ":System Folder:$f"
    echo "removed: $f"
done
hfs humount

run="${SNOW}/bench/run"
rm -rf "$run"
status=0
marker=(--until MAMBA-END)
[ "$FINDER" = 1 ] && marker=()
"$RUNNER" --rom "$MAMBA_ROM" --hdd "0=$disk" --work-dir "$run" \
    --datetime "${MAMBA_DATETIME:-2026-10-16 12:00:00}" ${marker[@]+"${marker[@]}"} --seconds "${MAMBA_SECONDS:-60}" \
    --screenshot "${run}/screen.png" --traps "${run}/traps.txt" "$@" || status=$?
# serie-a.log: name chosen by snow-runner for the modem port.
printf '\n--- modem port (%s) ---\n' "${run}/serie-a.log"
tr '\r' '\n' < "${run}/serie-a.log" | sed '/^$/d'
exit "$status"
