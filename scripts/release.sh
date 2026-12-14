#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Release of Mamba (docs/en/contributing/release.md): builds from a clean
# main, runs the release tests, makes the two archives and the release notes,
# then tags, pushes and creates the GitHub release. Binaries never go into
# Git: they are only attached to the release.
#
# Usage: scripts/release.sh --check       build, test and package HEAD; publish nothing
#        scripts/release.sh X.Y.Z[d|a|b]  commit the version line and the notes, then
#                                         the same, then tag, push, create the release
# The release commit changes the MAMBA_VERSION line: scripts/release.sh 0.7.0
# publishes the final 0.7.0, tag v0.7.0; with a stage, the non-release number
# is 1: scripts/release.sh 0.7.1b publishes 0.7.1b1, tag v0.7.1b1.
# Prerequisites: the full installer configured (MAKEINSTALLER_TOOLS, installer-kit/),
# the test bench images (docs/en/contributing/test-bench.md), and for a release
# `gh auth login` done by the maintainer.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$REPO_ROOT"
B=build/retro68
NOTES_FR=docs/fr/release-notes.md
NOTES_EN=docs/en/release-notes.md

die() { echo "release: $*" >&2; exit 1; }

mode="${1:-}"
case "$mode" in
    --check) version="" ;;
    [0-9]*.[0-9].[0-9]|[0-9]*.[0-9].[0-9][dab]) version="$mode" ;;
    *) die "usage: scripts/release.sh --check | X.Y.Z[d|a|b]" ;;
esac
# Version published: the stage letter takes the non-release number 1.
case "$version" in *[dab]) release="${version}1" ;; *) release="$version" ;; esac

# Preconditions: main, clean, in step with origin; for a release, gh logged in
# and the tag free.
[ "$(git branch --show-current)" = main ] || die "not on main"
git diff --quiet HEAD && [ -z "$(git status --porcelain)" ] || die "working tree not clean"
pgrep -f snow-runner > /dev/null && die "an emulator is running"
if [ -n "$version" ]; then
    git fetch -q origin main
    [ "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" ] || die "main differs from origin/main"
    gh auth status > /dev/null 2>&1 || die "gh is not logged in: run gh auth login"
    git rev-parse -q --verify "refs/tags/v$release" > /dev/null && die "tag v$release exists"
    grep -q "^set(MAMBA_VERSION $version)$" CMakeLists.txt && die "MAMBA_VERSION is already $version: the release commit must change it"
    grep -q '^## Prochaine version$' "$NOTES_FR" || die "$NOTES_FR has no « ## Prochaine version » section"
    grep -q '^## Next version$' "$NOTES_EN" || die "$NOTES_EN has no « ## Next version » section"
fi

# Release commit: the version line changes, so the 'vers' non-release number is 1
# (.claude/rules/versioning.md); the notes section takes the version and date.
if [ -n "$version" ]; then
    sed -i '' "s/^set(MAMBA_VERSION .*)$/set(MAMBA_VERSION $version)/" CMakeLists.txt
    sed -i '' "s/^## Prochaine version$/## $release — $(LC_ALL=fr_FR.UTF-8 date '+%-d %B %Y')/" "$NOTES_FR"
    sed -i '' "s/^## Next version$/## $release — $(LC_ALL=en_US.UTF-8 date '+%-d %B %Y')/" "$NOTES_EN"
    python3 -I scripts/check-docs.py
    git commit -q -m "release: $release" -- CMakeLists.txt "$NOTES_FR" "$NOTES_EN"
    echo "release commit $(git rev-parse --short HEAD); on failure below, undo it with: git reset --hard HEAD~1"
fi

# Build: every target, the full installer included.
cmake --build "$B"
[ -f "$B/MambaInstaller.hda" ] && [ "$B/MambaInstaller.hda" -nt "$B/Mamba.bin" ] \
    || die "the full installer was not rebuilt: configure MAKEINSTALLER_TOOLS"
long="$(head -1 "$B/version.txt")"
short="${long%% *}"
case "$long" in *-dirty*) die "built from modified sources: $long" ;; esac
[ -z "$version" ] || [ "$short" = "$release" ] || die "built $short, expected $release"
OUT="build/release/$short"
rm -rf "$OUT" && mkdir -p "$OUT/tests" "$OUT/floppy" "$OUT/full"
echo "version $long"

# Release tests: each one must end with no failure.
run() {
    local name="$1"; shift
    echo "test $name"
    "$@" > "$OUT/tests/$name.log" 2>&1 || die "$name: exit code $? ($OUT/tests/$name.log)"
}
expect_summary() {
    LC_ALL=C grep -aq "^summary total: [0-9]* checks, 0 failures" "$OUT/tests/$1.log" \
        || die "$1: failures ($OUT/tests/$1.log)"
}
run host tests/host/run.sh
run matrix scripts/snow-matrix.sh
[ "$(grep -c 'code 0: .* 0 failures' "$OUT/tests/matrix.log")" = 6 ] || die "matrix: failures ($OUT/tests/matrix.log)"
run network-plus scripts/network-bench.sh
expect_summary network-plus
run production-plus env MAMBA_INIT="$B/Mamba.bin" scripts/network-bench.sh
expect_summary production-plus
run network-se30-701 env MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda \
    MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
expect_summary network-se30-701

# Archives: the distribution floppy alone, then the full installer and the
# "Mamba" file; the diagnostic tools (MambaTrace, MambaChooser, MambaTest) stay out.
cp "$B/Mamba.dsk" "$OUT/floppy/"
cp "$B"/{MambaInstaller.hda,Mamba.bin} "$OUT/full/"
cp LICENSE "$OUT/full/LICENSE.txt"
cat > "$OUT/full/README.txt" <<EOF
Mamba $long
SMB2/3 client for the classic Macintosh, System 6.
Source: https://github.com/jpep-in/mamba

MambaInstaller.hda   4 MB SCSI disk image "Mamba Installer": Apple's Installer
                     with Mamba, MacTCP, AppleTalk, EtherTalk, the DaynaPORT
                     driver and Wi-Fi DA. These components belong to their
                     owners (Apple, Dayna, Wi-Fi DA under its ISC license).
Mamba.bin            The "Mamba" file: extension and Chooser entry.

The .bin files are MacBinary: they keep both forks, type and creator.
Mamba: GPL-3.0-or-later (LICENSE.txt). Mamba is built on libsmb2,
Ronnie Sahlberg's SMB2/3 client library, LGPL-2.1:
https://github.com/sahlberg/libsmb2
EOF
floppy_zip="mamba-$short-floppy.zip"
full_zip="mamba-$short-installer-and-binaries.zip"
(cd "$OUT/floppy" && zip -q -X "../$floppy_zip" Mamba.dsk)
(cd "$OUT/full" && zip -q -X "../$full_zip" ./*)

# Release notes: the version's section of both pages, then the assets.
section() { awk -v h="$2" '$0 ~ "^## " {on = (index($0, h) == 4)} on && !/^## /' "$1"; }
{
    section "$NOTES_EN" "${release:-Next version}"
    echo; echo "---"; echo
    section "$NOTES_FR" "${release:-Prochaine version}"
    echo; echo "## Assets"; echo
    echo "| File | Content | SHA-256 |"
    echo "| --- | --- | --- |"
    echo "| \`$floppy_zip\` | \`Mamba.dsk\`, 800 KB distribution floppy | \`$(shasum -a 256 "$OUT/$floppy_zip" | cut -d' ' -f1)\` |"
    echo "| \`$full_zip\` | full installer \`MambaInstaller.hda\` and the \"Mamba\" file \`Mamba.bin\` | \`$(shasum -a 256 "$OUT/$full_zip" | cut -d' ' -f1)\` |"
    echo
    echo "Mamba is built on [libsmb2](https://github.com/sahlberg/libsmb2), Ronnie Sahlberg's SMB2/3 client library (LGPL-2.1), which implements the protocol; Mamba compiles it for the 68000 with a few patches."
    echo
    echo "Built from $long. Release tests: host tests, MambaTest matrix (Plus and SE/30, 6.0.8, 6.0.7, 7.0.1), network bench on the Plus (diagnostic and production profiles) and on the SE/30 under 7.0.1, all under Snow; see the release procedure for what is not covered."
} > "$OUT/notes.md"
[ -n "$(section "$NOTES_EN" "${release:-Next version}")" ] || die "empty release notes"
echo "archives and notes in $OUT"

[ -n "$version" ] || { echo "check done: nothing published"; exit 0; }

# Publication: tag the release commit, push it, create the release.
git tag -a "v$release" -m "Mamba $long"
git push -q origin main "v$release"
prerelease=()
case "$short" in *d[0-9]*|*a[0-9]*|*b[0-9]*) prerelease=(--prerelease) ;; esac
gh release create "v$release" "$OUT/$floppy_zip" "$OUT/$full_zip" \
    --title "Mamba $release" --notes-file "$OUT/notes.md" "${prerelease[@]}"
echo "released v$release"

# Back to development: the next builds carry stage d and count from 1 again.
# After a stage release they lead to the same x.y.z; after a final one, to the
# next fix, x.y.(z+1).
case "$version" in
    *[dab]) next="${version%[dab]}d" ;;
    *.9) next="" ;;
    *) next="${version%.*}.$(( ${version##*.} + 1 ))d" ;;
esac
[ -n "$next" ] || { echo "fix 9 reached: set MAMBA_VERSION by hand"; exit 0; }
sed -i '' "s/^set(MAMBA_VERSION .*)$/set(MAMBA_VERSION $next)/" CMakeLists.txt
git commit -q -m "version: $next after the release of $release" -- CMakeLists.txt
git push -q origin main
echo "main back to $next"
