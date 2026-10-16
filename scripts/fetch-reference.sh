#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Clone à la demande un dépôt de référence, en profondeur 1, dans reference/.
# Les références sont des sources d'étude en lecture seule : ne jamais les compiler,
# les modifier, ni en reprendre du code sans vérifier provenance et licence.
# Sans argument, liste le catalogue et ce qui est déjà présent localement.
# Adapté de scripts/fetch-reference.sh d'Okapia (mac68k-rpi-circle).
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
REF_DIR="${REPO_ROOT}/reference"

# nom | url | motifs sparse-checkout, sans cône (vide : dépôt entier) | motif d'étude
CATALOG="$(cat <<'EOF'
libsmb2|https://github.com/sahlberg/libsmb2.git||Client SMB2/3 candidat (M4). Bibliothèque LGPL-2.1, autres licences pour certaines parties : lire COPYING. Transport (lib/socket.c, lib/compat.h), allocation (lib/alloc.c), NTLMSSP et signature. Deviendra le sous-module external/libsmb2, épinglé, à son intégration et pas avant.
smb2fs|https://github.com/salass00/smb2fs.git||Port AmigaOS de libsmb2 (GPL-2.0) : comparateur pour l'adaptation à une pile TCP non POSIX, les pertes de connexion et le montage. Son CPU minimal n'est pas établi : il ne prouve rien sur l'alignement 68000.
macemu|https://github.com/cebix/macemu.git|/README.md /BasiliskII/|Basilisk II (GPL-2.0), BasiliskII/src/extfs.cpp : opérations d'un système de fichiers externe sous FSM 1.2. Référence conceptuelle et piste System 7.5+, pas une voie System 6. Clonage partiel, sans SheepShaver ni cxmon.
executor|https://github.com/autc04/executor.git||Executor (ARDI), réimplémentation de la Toolbox, licence MIT. File Manager : VCB, FCB, working directories, globales basses et erreurs, à confronter à Inside Macintosh et aux traces sous System 6.0.7.
netatalk|https://github.com/Netatalk/netatalk.git|/COPYING /COPYRIGHT /README.md /include/ /libatalk/ /etc/|Serveur AFP (GPL-2.0) : base CNID (chemins et identifiants, modèle pour les dirID), AppleDouble (libatalk/adouble), conversions MacRoman/Unicode. Historique volumineux : clonage partiel des sources utiles.
supermario|https://github.com/elliotnunn/supermario.git||Sources ROM Macintosh (dump SuperMario du 9 février 1994). AUCUNE LICENCE, code Apple : y lire l'aiguillage du File Manager vers ToExtFS, la file des requêtes et la fin de commande pour comprendre le comportement, ne jamais en copier une ligne. Postérieur à System 6 : confronter à IM IV et aux traces.
EOF
)"

list() {
    printf 'Dépôts de référence (clonés à la demande)\n\n'
    while IFS='|' read -r name url sparse why; do
        [ -n "${name:-}" ] || continue
        if [ -d "${REF_DIR}/${name}/.git" ]; then status="local"; else status="-"; fi
        printf '  %-12s %-6s %s\n' "$name" "$status" "$why"
    done <<< "$CATALOG"
    printf '\nUsage : %s <nom>\n' "$(basename "$0")"
}

[ $# -eq 1 ] || { list; exit 0; }

want="$1"
entry="$(printf '%s\n' "$CATALOG" | grep "^${want}|" || true)"
[ -n "$entry" ] || { printf 'Référence inconnue : %s\n\n' "$want" >&2; list >&2; exit 1; }

IFS='|' read -r name url sparse why <<< "$entry"
dest="${REF_DIR}/${name}"

if [ -d "${dest}/.git" ]; then
    printf '%s déjà présent dans %s (révision %s)\n' "$name" "$dest" "$(git -C "$dest" rev-parse HEAD)"
    exit 0
fi

mkdir -p "$REF_DIR"
printf 'Clonage de %s\n  %s\n' "$name" "$why"

if [ -n "$sparse" ]; then
    # read découpe les motifs sans les développer comme des globs du shell.
    read -r -a patterns <<< "$sparse"
    git clone --depth 1 --filter=blob:none --sparse "$url" "$dest"
    git -C "$dest" sparse-checkout set --no-cone "${patterns[@]}"
else
    git clone --depth 1 "$url" "$dest"
fi

# La révision lue doit pouvoir être citée dans les notes et la planification.
printf 'Terminé : %s (%s), révision %s\n' "$dest" "$(du -sh "$dest" | cut -f1)" "$(git -C "$dest" rev-parse HEAD)"
