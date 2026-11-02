#!/usr/bin/env bash
# Draws the splash screen of Mamba's installer, a 1-bit PICT of 433 x 220
# pixels (the most the Installer shows), from the 32 x 32 volume icon of
# assets/icon and the text below. Needs ImageMagick 7 (magick).
#
# Usage: installer/make-splash.sh [OUTPUT.pict]   (default: installer/Splash.pict)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="${1:-$here/Splash.pict}"
work="$(mktemp -d "${TMPDIR:-/tmp}/splash.XXXX")"
trap 'rm -rf "$work"' EXIT
font=Helvetica
# The icon three times larger, pixel for pixel.
magick "$here/../assets/icon/mamba-32.png" -filter point -resize 300% "$work/logo.png"
magick -size 433x220 xc:white +antialias -fill black \
    "$work/logo.png" -geometry +14+16 -composite \
    -font "$font-Bold" -pointsize 22 -annotate +126+38 'Mamba' \
    -font "$font" -pointsize 12 -annotate +126+58 'SMB file sharing for the classic Macintosh' \
    -font "$font-Bold" -pointsize 11 -annotate +126+86 'Easy Install' \
    -font "$font" -pointsize 11 -annotate +126+100 'Mamba for BlueSCSI Wi-Fi: Mamba, MacTCP,' \
    -annotate +126+113 'EtherTalk, the DaynaPORT driver and Wi-Fi.' \
    -font "$font-Bold" -annotate +126+134 'Custom Install' \
    -font "$font" -annotate +126+148 'Mamba for other Ethernet cards, or any single item.' \
    -font "$font-Bold" -annotate +14+176 'System 6:' \
    -font "$font" -annotate +72+176 'first open the Installer in the folder "NSI 1.4.5 for System 6".' \
    -font "$font-Bold" -annotate +14+192 'System 7:' \
    -font "$font" -annotate +72+192 'the one in "NSI 1.5.1 for System 7" is recommended, before or after.' \
    -annotate +14+210 'Nothing newer on your Macintosh is replaced.' \
    -threshold 50% -type bilevel "$work/splash.png"
magick "$work/splash.png" -type bilevel "PICT:$out"
echo "$out"
