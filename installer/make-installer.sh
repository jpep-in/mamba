#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds Mamba's full installer into build/installer/: the script and the disk
# "Mamba Installer.hda" from installer/kit.yaml. Apple's two Network Software
# Installer floppies go into folders of that disk, "NSI 1.4.5 for System 6"
# and "NSI 1.5.1 for System 7", each Installer running from its folder.
# Mamba.bin comes from the build (build/retro68), every other source from
# installer-kit/, which Git ignores; docs/en/contributing/build.md lists its files.
#
# Usage: MAKEINSTALLER_TOOLS=<build folder of retro68_makeinstaller> installer/make-installer.sh
# Variables: BUILD (build/retro68 by default), OUT (build/installer by default),
# RETRO68_ROOT (its hfsutils; ../Retro68-build/toolchain by default).
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
tools="${MAKEINSTALLER_TOOLS:?set MAKEINSTALLER_TOOLS to the build folder of retro68_makeinstaller}"
kit="$root/installer-kit"
build="${BUILD:-$root/build/retro68}"
out="${OUT:-$root/build/installer}"
export PATH="${RETRO68_ROOT:-$root/../Retro68-build/toolchain}/bin:$PATH"
mkdir -p "$out"
sources=(--sources "$build" --sources "$kit" --sources "$root/installer")
"$tools/InstallerScript" "$root/installer/kit.yaml" -o "$out/Mamba Installer Script.bin" "${sources[@]}"
"$tools/MakeInstaller" "$root/installer/kit.yaml" --installer "$kit/Installer 4.0.3.bin" \
    --script "$out/Mamba Installer Script.bin" -o "$out/Mamba Installer.hda" --size 4M \
    --driver-from "$kit/driver-template.hda" "${sources[@]}"
# NSI 1.5.1's script bears the floppy's name, which its source folder takes.
python3 -I "$root/installer/add-nsi-folder.py" "$kit/Network Software Installer 1.4.5.img" \
    "$out/Mamba Installer.hda" "NSI 1.4.5 for System 6"
python3 -I "$root/installer/add-nsi-folder.py" "$kit/Network Software Installer 1.5.1.img" \
    "$out/Mamba Installer.hda" "NSI 1.5.1 for System 7" --rename "NSI 1.5.1 Script"
ls -l "$out"
