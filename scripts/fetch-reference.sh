#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Clones a reference repository on demand, depth 1, into reference/.
# References are read-only study sources: never build them, modify them, or
# reuse their code without checking provenance and license.
# Without an argument, lists the catalog and what is already present locally.
# Adapted from scripts/fetch-reference.sh of Okapia (mac68k-rpi-circle).
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REF_DIR="${REPO_ROOT}/reference"

# name | url | sparse-checkout patterns, no cone (empty: whole repository) | why study it
CATALOG="$(cat <<'EOF'
libsmb2|https://github.com/sahlberg/libsmb2.git||Candidate SMB2/3 client (M4). LGPL-2.1 library, other licenses for some parts: read COPYING. Transport (lib/socket.c, lib/compat.h), allocation (lib/alloc.c), NTLMSSP and signing. Becomes the pinned submodule external/libsmb2 on integration, not before.
smb2fs|https://github.com/salass00/smb2fs.git||AmigaOS port of libsmb2 (GPL-2.0): comparison for a non-POSIX TCP stack, connection loss and mounting. Its minimum CPU is not established: it proves nothing about 68000 alignment.
macemu|https://github.com/cebix/macemu.git|/README.md /BasiliskII/|Basilisk II (GPL-2.0), BasiliskII/src/extfs.cpp: operations of an external file system under FSM 1.2. Conceptual reference and System 7.5+ path, not a System 6 path. Partial clone, without SheepShaver or cxmon.
executor|https://github.com/autc04/executor.git||Executor (ARDI), Toolbox reimplementation, MIT license. File Manager: VCB, FCB, working directories, low-memory globals and errors, to compare with Inside Macintosh and System 6.0.7 traces.
netatalk|https://github.com/Netatalk/netatalk.git|/COPYING /COPYRIGHT /README.md /include/ /libatalk/ /etc/|AFP server (GPL-2.0): CNID database (paths and IDs, a model for dirIDs), AppleDouble (libatalk/adouble), MacRoman/Unicode conversions. Large history: partial clone of the useful sources.
supermario|https://github.com/elliotnunn/supermario.git||Macintosh ROM sources (SuperMario dump of 9 February 1994). NO LICENSE, Apple code: read there how the File Manager routes to ToExtFS, the request queue and CmdDone to understand the behavior, never copy a line. Later than System 6: compare with IM IV and the traces.
mdns|https://github.com/mjansson/mdns.git||mDNS and DNS-SD in C by Mattias Jansson, public domain (Unlicense). Record decoding (mdns_string_extract, mdns_record_parse_*) adapted into src/net/discovery_packets.c, with its revision cited there; its socket code assumes BSD UDP and is not used.
EOF
)"

list() {
    printf 'Reference repositories (cloned on demand)\n\n'
    while IFS='|' read -r name url sparse why; do
        [ -n "${name:-}" ] || continue
        if [ -d "${REF_DIR}/${name}/.git" ]; then status="local"; else status="-"; fi
        printf '  %-12s %-6s %s\n' "$name" "$status" "$why"
    done <<< "$CATALOG"
    printf '\nUsage: %s <name>\n' "$(basename "$0")"
}

[ $# -eq 1 ] || { list; exit 0; }

want="$1"
entry="$(printf '%s\n' "$CATALOG" | grep "^${want}|" || true)"
[ -n "$entry" ] || { printf 'Unknown reference: %s\n\n' "$want" >&2; list >&2; exit 1; }

IFS='|' read -r name url sparse why <<< "$entry"
dest="${REF_DIR}/${name}"

if [ -d "${dest}/.git" ]; then
    printf '%s already present in %s (revision %s)\n' "$name" "$dest" "$(git -C "$dest" rev-parse HEAD)"
    exit 0
fi

mkdir -p "$REF_DIR"
printf 'Cloning %s\n  %s\n' "$name" "$why"

if [ -n "$sparse" ]; then
    # read splits the patterns without expanding them as shell globs.
    read -r -a patterns <<< "$sparse"
    git clone --depth 1 --filter=blob:none --sparse "$url" "$dest"
    git -C "$dest" sparse-checkout set --no-cone "${patterns[@]}"
else
    git clone --depth 1 "$url" "$dest"
fi

# The revision read must be quotable in the notes and the roadmap.
printf 'Done: %s (%s), revision %s\n' "$dest" "$(du -sh "$dest" | cut -f1)" "$(git -C "$dest" rev-parse HEAD)"
