#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Tests purs sur l'hôte (code C portable de Mamba).
set -euo pipefail
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
OUT="${REPO_ROOT}/build/hote"
mkdir -p "$OUT"
cc -std=c99 -O1 -g -Wall -Wextra -fsanitize=address,undefined -I "${REPO_ROOT}/src/mactcp" \
    "${REPO_ROOT}/tests/hote/test_block.c" "${REPO_ROOT}/src/mactcp/MambaBlock.c" -o "$OUT/test_block"
"$OUT/test_block"
cc -std=c99 -O1 -g -Wall -Wextra -fsanitize=address,undefined -I "${REPO_ROOT}/src/mambatrace" \
    "${REPO_ROOT}/tests/hote/test_ext.c" "${REPO_ROOT}/src/mambatrace/MambaExt.c" -o "$OUT/test_ext"
"$OUT/test_ext"
