#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Prepares the patched copy of Snow v1.5.0 that snow-runner builds against
# (the [patch] section of Cargo.toml): a fresh clone of the pinned revision
# in build/snow-patched, with the patches of patches/snow applied. Stops on
# any mismatch: wrong revision, or a patch that does not apply.
#
# Usage: tools/snow-runner/prepare-snow.sh
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
DEST="${REPO_ROOT}/build/snow-patched"
URL=https://github.com/twvd/snow
TAG=v1.5.0
REV=317c188999dac854b3a8252d8a05adcaeeb3d589        # tag v1.5.0, as in Cargo.lock

rm -rf "$DEST"
git -c advice.detachedHead=false clone --quiet --depth 1 --branch "$TAG" "$URL" "$DEST"
got="$(git -C "$DEST" rev-parse HEAD)"
[ "$got" = "$REV" ] || { echo "Snow $TAG is $got, expected $REV" >&2; exit 1; }
for p in "${REPO_ROOT}"/patches/snow/*.patch; do
    git -C "$DEST" apply --check "$p" || { echo "Patch does not apply: $p" >&2; exit 1; }
    git -C "$DEST" apply "$p"
    echo "applied $(basename "$p")"
done
echo "Snow $TAG patched in $DEST"
