#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Banc System 6 sous Snow : installe une application Mamba comme application de
# démarrage d'une copie de l'image de base, démarre le Macintosh émulé sans
# fenêtre et affiche ce que l'application écrit sur le port modem.
#
# Usage : scripts/banc-snow.sh [application.bin | --finder] [options de snow-runner…]
# --finder garde le vrai Finder et n'attend aucun marqueur : l'essai dure
# MAMBA_SECONDS secondes (60 par défaut).
# Variables : MAMBA_ROM, MAMBA_SYSTEM (image SCSI partitionnée d'origine, voir
# scripts/image-partitionnee.py), MAMBA_APPLICATIONS, MAMBA_EXTENSIONS, MAMBA_RETIRER,
# RETRO68_ROOT. SE/30 : MAMBA_ROM sur la ROM 97221136 et l'option --model SE30.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
RETRO68_ROOT="${RETRO68_ROOT:-${REPO_ROOT}/../Retro68-build/toolchain}"
MAMBA_ROM="${MAMBA_ROM:-$HOME/Documents/MacEmulator/ROMs/Old_World_Mac_Roms/128KB ROMs/1986-03 - 4D1F8172 - MacPlus v3.ROM}"
MAMBA_SYSTEM="${MAMBA_SYSTEM:-/Applications/Mini vMac/boot608.hda}"
SNOW="${REPO_ROOT}/build/snow"
RUNNER="${REPO_ROOT}/build/snow-runner/release/snow-runner"
APP="${1:-${REPO_ROOT}/build/retro68/MambaTest.bin}"
[ $# -gt 0 ] && shift
FINDER=0
[ "$APP" = "--finder" ] && FINDER=1

[ -x "$RUNNER" ] || { echo "snow-runner absent : voir tools/snow-runner/README.md" >&2; exit 1; }
# Application par défaut : reconstruite à chaque essai pour ne jamais lancer un binaire périmé.
if [ "$FINDER" = 1 ] || [ "$APP" = "${REPO_ROOT}/build/retro68/MambaTest.bin" ]; then
    cmake --build "${REPO_ROOT}/build/retro68" >/dev/null || { echo "Échec de construction" >&2; exit 1; }
fi
[ "$FINDER" = 1 ] || [ -f "$APP" ] || { echo "Application absente : $APP (cmake --build build/retro68)" >&2; exit 1; }

# hfsutils garde son volume courant dans $HOME/.hcwd : pas dans le dossier personnel.
hfs() { HOME="$SNOW" "${RETRO68_ROOT}/bin/$@"; }

mkdir -p "${SNOW}/base" "${SNOW}/banc"

# Image de base, une par système : l'image d'origine sans Responder, qui bloque
# le démarrage sur une demande de nom du Macintosh. L'original n'est jamais modifié.
system_name="$(basename "${MAMBA_SYSTEM%.*}")"
[ "$system_name" = boot608 ] && system_name=system608
base="${SNOW}/base/${system_name}-mamba.img"
if [ ! -f "$base" ]; then
    cp "$MAMBA_SYSTEM" "$base"
    hfs hmount "$base" >/dev/null
    hfs hdel ":System Folder:Responder" 2>/dev/null || true
    hfs humount
fi

# Disque du banc : l'application remplace le Finder, que System 6 lance au démarrage.
disk="${SNOW}/banc/disque.img"
cp "$base" "$disk"
hfs hmount "$disk" >/dev/null
if [ "$FINDER" = 0 ]; then
    hfs hrename ":System Folder:Finder" ":System Folder:Finder.orig"
    hfs hcopy -m "$APP" ":System Folder:Finder"
fi
# MAMBA_APPLICATIONS : applications MacBinary à copier à la racine, séparées par « , ».
IFS=',' read -r -a applications <<< "${MAMBA_APPLICATIONS:-}"
for f in "${applications[@]}"; do
    [ -n "$f" ] && hfs hcopy -m "$f" ":" && echo "application : $(basename "$f")"
done
# MAMBA_EXTENSIONS : extensions MacBinary à copier dans le System Folder (System 6) ou
# dans son dossier Extensions (System 7), séparées par « , ».
ext_dir=":System Folder:"
# hls rend 0 même pour un chemin absent : tester la liste du System Folder.
hfs hls -1 ":System Folder:" | grep -qx Extensions && ext_dir=":System Folder:Extensions:"
IFS=',' read -r -a extensions <<< "${MAMBA_EXTENSIONS:-}"
for f in "${extensions[@]}"; do
    [ -n "$f" ] && hfs hcopy -m "$f" "$ext_dir" && echo "extension : $(basename "$f") dans $ext_dir"
done
# MAMBA_HOTE : « adresse port » du serveur de l'hôte pour les essais réseau,
# déposé dans le fichier texte « Mamba Reseau » du System Folder.
if [ -n "${MAMBA_HOTE:-}" ]; then
    printf '%s\n' "$MAMBA_HOTE" > "${SNOW}/banc/mamba-reseau.txt"
    hfs hcopy -t "${SNOW}/banc/mamba-reseau.txt" ":System Folder:Mamba Reseau" && echo "hôte : $MAMBA_HOTE"
fi
# MAMBA_COMPTE : fichier texte (utilisateur, mot de passe) déposé sous le nom
# « Mamba Compte » dans le System Folder ; son contenu n'est jamais affiché.
if [ -n "${MAMBA_COMPTE:-}" ]; then
    hfs hcopy -t "$MAMBA_COMPTE" ":System Folder:Mamba Compte" && echo "compte de test déposé"
fi
# MAMBA_CONNEXION=1 : fichier « Mamba Connexion », MambaTest en mode connexion seule.
if [ "${MAMBA_CONNEXION:-0}" = 1 ]; then
    : > "${SNOW}/banc/mamba-connexion.txt"
    hfs hcopy -t "${SNOW}/banc/mamba-connexion.txt" ":System Folder:Mamba Connexion" && echo "mode connexion"
fi
# MAMBA_RETIRER : fichiers du System Folder à retirer de cette copie, séparés par « , ».
IFS=',' read -r -a retirer <<< "${MAMBA_RETIRER:-}"
for f in "${retirer[@]}"; do
    [ -n "$f" ] && hfs hdel ":System Folder:$f" && echo "retiré : $f"
done
hfs humount

run="${SNOW}/banc/execution"
rm -rf "$run"
status=0
marker=(--until MAMBA-FIN)
[ "$FINDER" = 1 ] && marker=()
"$RUNNER" --rom "$MAMBA_ROM" --hdd "0=$disk" --work-dir "$run" \
    --datetime "2026-10-16 12:00:00" ${marker[@]+"${marker[@]}"} --seconds "${MAMBA_SECONDS:-60}" \
    --screenshot "${run}/ecran.png" --traps "${run}/traps.txt" "$@" || status=$?
printf '\n--- port modem (%s) ---\n' "${run}/serie-a.log"
tr '\r' '\n' < "${run}/serie-a.log" | sed '/^$/d'
exit "$status"
