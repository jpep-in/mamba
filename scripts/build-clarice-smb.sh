#!/bin/sh
# Build the `smb` command for Clarice as a CLX module (prototype).
#
# Usage: CLARICE_DIR=/path/to/Clarice scripts/build-clarice-smb.sh
#
# CLARICE_DIR is a checkout of https://github.com/ClariceFromClarisWorks/Clarice
# kept outside this repository: its scripts/pack-command.py packs the module
# and checks the imports against that checkout's src/clx-imports.inc.
# RETRO68_BIN names the Retro68 toolchain bin directory; by default the
# m68k-apple-macos-gcc found in PATH.
set -eu

root=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
: "${CLARICE_DIR:?set CLARICE_DIR to a Clarice checkout}"
packer="$CLARICE_DIR/scripts/pack-command.py"
[ -f "$packer" ] || { echo "missing $packer" >&2; exit 1; }

if [ -n "${RETRO68_BIN:-}" ]; then
    gcc="$RETRO68_BIN/m68k-apple-macos-gcc"
    ld="$RETRO68_BIN/m68k-apple-macos-ld"
else
    gcc=$(command -v m68k-apple-macos-gcc)
    ld=$(command -v m68k-apple-macos-ld)
fi

out="$root/build/clarice"
mkdir -p "$out"

# Same flags and partial link as Clarice's own CLX builds (scripts/build-rsrc.sh
# there): 68000 code, unused sections dropped, libgcc for 32-bit arithmetic.
objects=""
for source in "$root"/src/clarice/*.c; do
    object="$out/$(basename "$source" .c).o"
    "$gcc" -m68000 -Os -ffunction-sections -fdata-sections \
        -Wall -Wextra -Wno-multichar -Werror=implicit-function-declaration \
        -I "$root/src/extension" -c "$source" -o "$object"
    objects="$objects $object"
done
# shellcheck disable=SC2086 # one word per object file
"$ld" -r --gc-sections -u clarice_main $objects \
    "$("$gcc" -print-libgcc-file-name)" -o "$out/linked.o"

# Runtime 1.9 is the Core of Clarice 0.9.1 (README, hexdump example).
python3 -I "$packer" "$out/linked.o" "$out/smb.clx" --runtime 1.9
echo "built $out/smb.clx"
