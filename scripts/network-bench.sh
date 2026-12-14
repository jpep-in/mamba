#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Network bench: starts the test servers on the host (scripts/test-servers.py),
# the witness Samba and a relay to it, runs MambaTest under Snow with the
# DaynaPORT card, then stops servers and relay whatever happens.
#
# Usage: scripts/network-bench.sh [snow-runner options...]
# Variables: MAMBA_MACHINE (Plus by default, SE30, LC or LC475), MAMBA_NETWORK_IMAGE,
# MAMBA_NETWORK_PRAM, MAMBA_HOST_IP (host address as seen by Snow's NAT),
# MAMBA_NO_SAMBA=1 to leave Samba stopped, MAMBA_FINDER=1 for a test in the
# real Finder, MAMBA_INIT=build/retro68/Mamba.bin for the production profile
# (MambaTrace.bin, the diagnostic profile, by default).
# Another SMB server of the host (macOS file sharing): MAMBA_NO_SAMBA=1,
# MAMBA_SMB_PORT (445), MAMBA_SMB_ACCOUNT (file defining MAMBA_SMB_USER and
# MAMBA_SMB_PASSWORD, never committed) and MAMBA_SHARE (share mounted in
# connect mode, with MAMBA_FINDER=1). MAMBA_CHOOSER=1: real Finder and the
# Mamba Chooser entry instead of MambaTest.
# Prerequisites outside Git (docs/en/notes/nt-01-mactcp-under-snow.md): build/snow/reseau/system608-reseau.hda,
# build/snow/reseau/pram-reseau.bin, and for the SE/30 build/snow/systemes/se30-video.rom.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
N="${REPO_ROOT}/build/snow/reseau"
IMAGE="${MAMBA_NETWORK_IMAGE:-$N/system608-reseau.hda}"
PRAM_TEMPLATE="${MAMBA_NETWORK_PRAM:-$N/pram-reseau.bin}"
HOST="${MAMBA_HOST_IP:-$(ipconfig getifaddr en0 2>/dev/null || ipconfig getifaddr en1)}"
BASE=7777
RELAY=1446
RUN="$N/run"
ROMS="$HOME/Documents/MacEmulator/ROMs/Old_World_Mac_Roms"

[ -f "$IMAGE" ] || { echo "Network image missing: $IMAGE" >&2; exit 1; }
[ -f "$PRAM_TEMPLATE" ] || { echo "Network PRAM missing: $PRAM_TEMPLATE" >&2; exit 1; }
mkdir -p "$RUN"
pids=()
stop_servers() {
    for p in "${pids[@]+"${pids[@]}"}"; do kill "$p" 2>/dev/null || true; done
}
trap stop_servers EXIT

python3 -I "${REPO_ROOT}/scripts/test-servers.py" 0.0.0.0 "$BASE" > "$RUN/servers.log" 2>&1 &
pids+=($!)
smb=""
if [ "${MAMBA_NO_SAMBA:-0}" != 1 ]; then
    podman info >/dev/null 2>&1 || podman machine start >/dev/null
    podman ps --format '{{.Names}}' | grep -qx mamba-samba-temoin ||
        "${REPO_ROOT}/scripts/samba.sh" start >/dev/null
    # Relay limited to the test run: it makes Samba reachable from the local network.
    python3 -I "${REPO_ROOT}/scripts/tcp-relay.py" "$HOST" "$RELAY" 127.0.0.1 1445 > "$RUN/relay.log" 2>&1 &
    pids+=($!)
    # nmbd of the witness Samba, for MambaTest's discovery test (port 1137).
    python3 -I "${REPO_ROOT}/scripts/udp-relay.py" "$HOST" 1137 127.0.0.1 1137 > "$RUN/udp-relay.log" 2>&1 &
    pids+=($!)
    smb=" $RELAY"
elif [ -n "${MAMBA_SMB_PORT:-}" ]; then
    smb=" $MAMBA_SMB_PORT"
fi
sleep 1

cp "$PRAM_TEMPLATE" "$RUN/pram.bin"
opts=(--ethernet 3 --pram "$RUN/pram.bin")
if [ "${MAMBA_MACHINE:-Plus}" = SE30 ]; then
    export MAMBA_ROM="$ROMS/256KB ROMs/1988-09 - 97221136 - Mac II FDHD & IIx & IIcx.ROM"
    opts+=(--model SE30 --video-rom "${REPO_ROOT}/build/snow/systemes/se30-video.rom")
elif [ "${MAMBA_MACHINE:-Plus}" = LC ]; then
    # Macintosh LC: built-in colour video, no video ROM to give.
    export MAMBA_ROM="$ROMS/512KB ROMs/1990-10 - 350EACF0 - Mac LC.ROM"
    opts+=(--model LC)
elif [ "${MAMBA_MACHINE:-Plus}" = LC475 ]; then
    # Macintosh LC 475: Apple Ethernet LC Twisted-Pair card in the PDS slot,
    # whose driver Open Transport provides, in place of the DaynaPORT.
    export MAMBA_ROM="$ROMS/1MB ROMs/1993-10 - FF7439EE - LC475,575,Quadra 605,Performa 475,476,575,577,578.ROM"
    opts=(--pds-ethernet --pram "$RUN/pram.bin" --model LC475)
fi
status=0
# Samba test account (build/samba/test.env, never committed): user,
# then password, on the throwaway disk copy.
if [ -n "$smb" ]; then
    . "${MAMBA_SMB_ACCOUNT:-${REPO_ROOT}/build/samba/test.env}"
    printf '%s\n%s\n' "$MAMBA_SMB_USER" "$MAMBA_SMB_PASSWORD" > "$RUN/account.txt"
    chmod 600 "$RUN/account.txt"
    export MAMBA_ACCOUNT="$RUN/account.txt"
fi
# MAMBA_FINDER=1: real Finder, MambaTest at the root in connect mode ("Mamba
# Connect" file); the clicks come from the options given to the bench.
app="${REPO_ROOT}/build/retro68/MambaTest.bin"
extensions="${MAMBA_INIT:-${REPO_ROOT}/build/retro68/MambaTrace.bin}"
# MAMBA_CHOOSER=1: real Finder and the "Mamba" Chooser entry, without
# MambaTest; the connection is typed in the Chooser by the bench's clicks.
if [ "${MAMBA_CHOOSER:-0}" = 1 ]; then
    # Mamba.bin already holds the Chooser entry (one RDEV file); the
    # diagnostic MambaTrace.bin needs MambaChooser.bin beside it.
    case ",$extensions," in
        */Mamba.bin,*) ;;
        *) extensions="$extensions,${REPO_ROOT}/build/retro68/MambaChooser.bin" ;;
    esac
    app=--finder
elif [ "${MAMBA_FINDER:-0}" = 1 ]; then
    export MAMBA_APPLICATIONS="$app${MAMBA_APPLICATIONS:+,$MAMBA_APPLICATIONS}" MAMBA_CONNECT=1
    app=--finder
fi
MAMBA_HOST="$HOST $BASE$smb" MAMBA_SYSTEM="$IMAGE" \
    MAMBA_EXTENSIONS="$extensions" MAMBA_SECONDS="${MAMBA_SECONDS:-180}" \
    "${REPO_ROOT}/scripts/snow-bench.sh" "$app" "${opts[@]}" "$@" || status=$?
printf '\n--- host servers ---\n'
cat "$RUN/servers.log"
[ -f "$RUN/relay.log" ] && { printf -- '--- relay ---\n'; cat "$RUN/relay.log"; }
exit "$status"
