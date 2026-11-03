#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Witness Samba of the test bench, in a Podman container built from
# scripts/samba/: SMB2 on 127.0.0.1:1445, NBNS and mDNS for the discovery
# bench. The test account is generated in build/samba/test.env, never
# committed.
#
# Usage: scripts/samba.sh start | stop
# Variable: MAMBA_SHARE_APPLICATION, a MacBinary application copied onto the
# "temoin" share (build/snow/applications/TeachText-1.2.bin by default; empty
# to do without).
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${HERE}/.." && pwd)"
BUILD="${REPO_ROOT}/build/samba"
NAME=mamba-samba-temoin
PORT=1445
# Discovery bench: NBNS (137) and mDNS (5353) of the container, over UDP.
NBNS_PORT=1137
MDNS_PORT=15353

start() {
    command -v podman >/dev/null || { echo "podman not found" >&2; exit 1; }
    podman info >/dev/null 2>&1 || { echo "Podman machine stopped: run \"podman machine start\"." >&2; exit 1; }
    mkdir -p "$BUILD"
    # Test account generated locally, never committed.
    if [ ! -f "${BUILD}/test.env" ]; then
        printf 'MAMBA_SMB_USER=mamba\nMAMBA_SMB_PASSWORD=%s\n' "$(LC_ALL=C tr -dc 'A-Za-z0-9' </dev/urandom | head -c 20)" \
            > "${BUILD}/test.env"
        chmod 600 "${BUILD}/test.env"
    fi
    podman build -q -t "$NAME" "${HERE}/samba" >/dev/null
    podman rm -f "$NAME" >/dev/null 2>&1 || true
    podman run -d --name "$NAME" --env-file "${BUILD}/test.env" \
        -p "127.0.0.1:${PORT}:445" -p "127.0.0.1:${NBNS_PORT}:137/udp" \
        -p "127.0.0.1:${MDNS_PORT}:5353/udp" "$NAME" >/dev/null
    # The user's application, outside Git, placed on the "temoin" share for
    # the Finder trials.
    local app="${MAMBA_SHARE_APPLICATION-${REPO_ROOT}/build/snow/applications/TeachText-1.2.bin}"
    if [ -n "$app" ] && [ -f "$app" ]; then
        sleep 1
        python3 -I "${HERE}/samba/share-application.py" "$app" "$NAME"
    fi
    printf 'Witness Samba: smb://mamba@127.0.0.1:%s/temoin\n' "$PORT"
}

case "${1:-}" in
    start) start ;;
    stop) podman rm -f "$NAME" >/dev/null && echo "Witness Samba stopped." ;;
    *) echo "Usage: $(basename "$0") start | stop" >&2; exit 1 ;;
esac
