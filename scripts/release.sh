#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Release of Mamba (docs/en/contributing/release.md): builds from a clean
# main, runs the release tests, makes the two archives and the release notes,
# then tags, pushes and creates the GitHub release. Binaries never go into
# Git: they are only attached to the release.
#
# Usage: scripts/release.sh --check     build, test and package HEAD; publish nothing
#        scripts/release.sh X.Y.Z       commit the version and the notes, then the
#                                       same, then tag vX.Y.Z, push, create the release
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
    [0-9]*.[0-9]*.[0-9]*) version="$mode" ;;
    *) die "usage: scripts/release.sh --check | X.Y.Z" ;;
esac

# Preconditions: main, clean, in step with origin; for a release, gh logged in
# and the tag free.
[ "$(git branch --show-current)" = main ] || die "not on main"
git diff --quiet HEAD && [ -z "$(git status --porcelain)" ] || die "working tree not clean"
pgrep -f snow-runner > /dev/null && die "an emulator is running"
if [ -n "$version" ]; then
    git fetch -q origin main
    [ "$(git rev-parse HEAD)" = "$(git rev-parse origin/main)" ] || die "main differs from origin/main"
    gh auth status > /dev/null 2>&1 || die "gh is not logged in: run gh auth login"
    git rev-parse -q --verify "refs/tags/v$version" > /dev/null && die "tag v$version exists"
    grep -q '^## Prochaine version$' "$NOTES_FR" || die "$NOTES_FR has no « ## Prochaine version » section"
    grep -q '^## Next version$' "$NOTES_EN" || die "$NOTES_EN has no « ## Next version » section"
fi

# Release commit: the version line alone changes the 'vers' build number to 0
# (.claude/rules/versioning.md); the notes section takes the version and date.
if [ -n "$version" ]; then
    sed -i '' "s/^set(MAMBA_VERSION .*)$/set(MAMBA_VERSION $version)/" CMakeLists.txt
    sed -i '' "s/^## Prochaine version$/## $version — $(LC_ALL=fr_FR.UTF-8 date '+%-d %B %Y')/" "$NOTES_FR"
    sed -i '' "s/^## Next version$/## $version — $(LC_ALL=en_US.UTF-8 date '+%-d %B %Y')/" "$NOTES_EN"
    python3 -I scripts/check-docs.py
    git commit -q -m "release: $version" -- CMakeLists.txt "$NOTES_FR" "$NOTES_EN"
    echo "release commit $(git rev-parse --short HEAD); on failure below, undo it with: git reset --hard HEAD~1"
fi

# Build: every target, the full installer included.
cmake --build "$B"
[ -f "$B/MambaInstaller.hda" ] && [ "$B/MambaInstaller.hda" -nt "$B/Mamba.bin" ] \
    || die "the full installer was not rebuilt: configure MAKEINSTALLER_TOOLS"
long="$(head -1 "$B/version.txt")"
short="${long%% *}"
case "$long" in *-dirty*) die "built from modified sources: $long" ;; esac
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

# Archives: the distribution floppy alone, then the installer and every binary.
cp "$B/Mamba.dsk" "$OUT/floppy/"
cp "$B"/{MambaInstaller.hda,Mamba.bin,MambaTrace.bin,MambaChooser.bin,MambaTest.bin,MambaTest.dsk} "$OUT/full/"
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
MambaTrace.bin       Diagnostic extension: RAM volume, large trace log.
MambaChooser.bin     Chooser entry alone, to use with MambaTrace.
MambaTest.bin, .dsk  Diagnostic application of the test bench.

The .bin files are MacBinary: they keep both forks, type and creator.
Mamba: GPL-3.0-or-later (LICENSE.txt). libsmb2: LGPL-2.1.
EOF
floppy_zip="mamba-$short-floppy.zip"
full_zip="mamba-$short-installer-and-binaries.zip"
(cd "$OUT/floppy" && zip -q -X "../$floppy_zip" Mamba.dsk)
(cd "$OUT/full" && zip -q -X "../$full_zip" ./*)

# Release notes: the version's section of both pages, then the assets.
section() { awk -v h="$2" '$0 ~ "^## " {on = (index($0, h) == 4)} on && !/^## /' "$1"; }
{
    section "$NOTES_EN" "${version:-Next version}"
    echo; echo "---"; echo
    section "$NOTES_FR" "${version:-Prochaine version}"
    echo; echo "## Assets"; echo
    echo "| File | Content | SHA-256 |"
    echo "| --- | --- | --- |"
    echo "| \`$floppy_zip\` | \`Mamba.dsk\`, 800 KB distribution floppy | \`$(shasum -a 256 "$OUT/$floppy_zip" | cut -d' ' -f1)\` |"
    echo "| \`$full_zip\` | full installer \`MambaInstaller.hda\`, \`Mamba.bin\`, diagnostic extension, Chooser entry and MambaTest | \`$(shasum -a 256 "$OUT/$full_zip" | cut -d' ' -f1)\` |"
    echo
    echo "Built from $long. Release tests: host tests, MambaTest matrix (Plus and SE/30, 6.0.8, 6.0.7, 7.0.1), network bench on the Plus (diagnostic and production profiles) and on the SE/30 under 7.0.1, all under Snow; see the release procedure for what is not covered."
} > "$OUT/notes.md"
[ -n "$(section "$NOTES_EN" "${version:-Next version}")" ] || die "empty release notes"
echo "archives and notes in $OUT"

[ -n "$version" ] || { echo "check done: nothing published"; exit 0; }

# Publication: tag the release commit, push it, create the release.
git tag -a "v$version" -m "Mamba $version ($long)"
git push -q origin main "v$version"
prerelease=()
case "$short" in *d[0-9]*|*a[0-9]*|*b[0-9]*) prerelease=(--prerelease) ;; esac
gh release create "v$version" "$OUT/$floppy_zip" "$OUT/$full_zip" \
    --title "Mamba $version" --notes-file "$OUT/notes.md" "${prerelease[@]}"
echo "released v$version"
