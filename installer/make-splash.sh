#!/usr/bin/env bash
# Draws the two splash screens of Mamba's installer, PICTs of 433 x 220
# pixels (the most the Installer shows), from the volume icon of assets/icon
# and the text below:
# - Splash.pict, in black and white, for every screen;
# - Splash-colour.pict, in the colours of the system palette, which the
#   Installer shows instead on screens of 16 colours or more.
# Needs ImageMagick 7 (magick) and Python 3.
#
# Usage: installer/make-splash.sh [OUTPUT-FOLDER]   (default: installer/)
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
out="${1:-$here}"
work="$(mktemp -d "${TMPDIR:-/tmp}/splash.XXXX")"
trap 'rm -rf "$work"' EXIT
font=Helvetica

# The text, the same on both screens.
text=(-font "$font-Bold" -pointsize 22 -annotate +126+38 'Mamba'
    -font "$font" -pointsize 12 -annotate +126+58 'SMB file sharing for the classic Macintosh'
    -pointsize 10 -annotate +126+72 '© 2026 Jonathan Pepin'
    -font "$font-Bold" -pointsize 11 -annotate +126+93 'Easy Install'
    -font "$font" -pointsize 11 -annotate +126+107 'Mamba for BlueSCSI Wi-Fi: Mamba, MacTCP,'
    -annotate +126+120 'EtherTalk, the DaynaPORT driver and Wi-Fi DA.'
    -font "$font-Bold" -annotate +126+139 'Custom Install'
    -font "$font" -annotate +126+153 'Mamba for other Ethernet cards, or any single item.'
    -font "$font-Bold" -annotate +14+176 'System 6:'
    -font "$font" -annotate +126+176 'first run the Installer in "NSI 1.4.5 for System 6".'
    -font "$font-Bold" -annotate +14+192 'System 7.0 to 7.5.2:'
    -font "$font" -annotate +126+192 'the Installer in "NSI 1.5.1 for System 7" is optional.'
    -annotate +14+210 'Only older software on your Macintosh is replaced.')

# Two rules: under the credit, as wide as the text beside the icon, and above
# the notes on System 6 and System 7, with the margins of the text. In black
# and white, one black pixel in two; in colour, the six colours above and a
# gray line below. ImageMagick draws no rectangle one pixel high: lines.
dotted="fill black"
for x in $(seq 126 2 420); do dotted+=" point $x,79"; done
for x in $(seq 14 2 418); do dotted+=" point $x,161"; done
rainbow="" x=126
for colour in '#66CC33' '#FFCC00' '#FF6600' '#DD0000' '#993399' '#0099CC'; do
    rainbow+=" fill $colour line $x,79 $((x + 48)),79"
    x=$((x + 49))
done
gray="fill #888888 line 14,161 418,161"

# The icon three times larger, pixel for pixel.
magick "$here/../assets/icon/mamba-32.png" -filter point -resize 300% "$work/logo.png"
python3 -I "$here/../scripts/make-icons.py" --colour-png "$work/logo-colour.png" 3

magick -size 433x220 xc:white +antialias -fill black \
    "$work/logo.png" -geometry +14+16 -composite -draw "$dotted" "${text[@]}" \
    -threshold 50% -type bilevel "$work/splash.png"
magick "$work/splash.png" -type bilevel "PICT:$out/Splash.pict"

# Every colour is in the system palette: the text stays black on white.
magick -size 433x220 xc:white +antialias \
    "$work/logo-colour.png" -geometry +14+16 -composite -draw "$rainbow $gray" \
    -fill black "${text[@]}" -type Palette "PICT:$out/Splash-colour.pict"
echo "$out/Splash.pict $out/Splash-colour.pict"
