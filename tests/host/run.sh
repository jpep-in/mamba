#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Pure tests on the host (portable C code of Mamba).
set -euo pipefail
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${REPO_ROOT}/build/host"
CFLAGS=(-std=c99 -O1 -g -Wall -Wextra -fsanitize=address,undefined)
mkdir -p "$OUT"
cc "${CFLAGS[@]}" -I "${REPO_ROOT}/src/memory" "${REPO_ROOT}/tests/host/test_block_allocator.c" \
    "${REPO_ROOT}/src/memory/block_allocator.c" -o "$OUT/test_block_allocator"
"$OUT/test_block_allocator"
cc "${CFLAGS[@]}" -I "${REPO_ROOT}/src/extension" "${REPO_ROOT}/tests/host/test_file_types.c" \
    "${REPO_ROOT}/src/extension/file_types.c" -o "$OUT/test_file_types"
"$OUT/test_file_types"
cc "${CFLAGS[@]}" -I "${REPO_ROOT}/src/extension" "${REPO_ROOT}/tests/host/test_mac_names.c" \
    "${REPO_ROOT}/src/extension/mac_names.c" -o "$OUT/test_mac_names"
"$OUT/test_mac_names"
cc "${CFLAGS[@]}" -I "${REPO_ROOT}/src/extension" "${REPO_ROOT}/tests/host/test_apple_double.c" \
    "${REPO_ROOT}/src/extension/apple_double.c" -o "$OUT/test_apple_double"
"$OUT/test_apple_double"
cc "${CFLAGS[@]}" -I "${REPO_ROOT}/src/net" "${REPO_ROOT}/tests/host/test_discovery.c" \
    "${REPO_ROOT}/src/net/discovery_packets.c" -o "$OUT/test_discovery"
"$OUT/test_discovery"
cc "${CFLAGS[@]}" -I "${REPO_ROOT}/src/clarice" "${REPO_ROOT}/tests/host/test_smb_format.c" \
    "${REPO_ROOT}/src/clarice/smb_format.c" -o "$OUT/test_smb_format"
"$OUT/test_smb_format"
