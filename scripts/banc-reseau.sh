#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Banc réseau : démarre les serveurs de test sur l'hôte (scripts/serveur-essais.py),
# le Samba témoin et un relais vers lui, lance MambaTest sous Snow avec la carte
# DaynaPORT, puis arrête serveurs et relais quoi qu'il arrive.
#
# Usage : scripts/banc-reseau.sh [options de snow-runner…]
# Variables : MAMBA_MACHINE (Plus par défaut, ou SE30), MAMBA_RESEAU_IMAGE,
# MAMBA_RESEAU_PRAM, MAMBA_HOTE_IP (adresse de l'hôte vue par le NAT de Snow),
# MAMBA_SANS_SAMBA=1 pour ne pas démarrer Samba, MAMBA_FINDER=1 pour un essai
# dans le vrai Finder, MAMBA_INIT=build/retro68/Mamba.bin pour le profil de
# production (MambaTrace.bin, profil de diagnostic, par défaut).
# Prérequis hors Git (docs/notes/mactcp-snow.md) : build/snow/reseau/system608-reseau.hda,
# build/snow/reseau/pram-reseau.bin, et pour la SE/30 build/snow/systemes/se30-video.rom.
set -euo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
N="${REPO_ROOT}/build/snow/reseau"
IMAGE="${MAMBA_RESEAU_IMAGE:-$N/system608-reseau.hda}"
PRAM_MODELE="${MAMBA_RESEAU_PRAM:-$N/pram-reseau.bin}"
HOTE="${MAMBA_HOTE_IP:-$(ipconfig getifaddr en0 2>/dev/null || ipconfig getifaddr en1)}"
BASE=7777
RELAIS=1446
ESSAI="$N/essai"
ROMS="$HOME/Documents/MacEmulator/ROMs/Old_World_Mac_Roms"

[ -f "$IMAGE" ] || { echo "Image réseau absente : $IMAGE" >&2; exit 1; }
[ -f "$PRAM_MODELE" ] || { echo "PRAM réseau absente : $PRAM_MODELE" >&2; exit 1; }
mkdir -p "$ESSAI"
pids=()
arreter() {
    for p in "${pids[@]+"${pids[@]}"}"; do kill "$p" 2>/dev/null || true; done
}
trap arreter EXIT

python3 -I "${REPO_ROOT}/scripts/serveur-essais.py" 0.0.0.0 "$BASE" > "$ESSAI/serveurs.log" 2>&1 &
pids+=($!)
smb=""
if [ "${MAMBA_SANS_SAMBA:-0}" != 1 ]; then
    podman info >/dev/null 2>&1 || podman machine start >/dev/null
    podman ps --format '{{.Names}}' | grep -qx mamba-samba-temoin ||
        "${REPO_ROOT}/experiments/libsmb2/run.sh" samba-start >/dev/null
    # Relais limité à la durée de l'essai : il rend Samba joignable depuis le réseau local.
    python3 -I "${REPO_ROOT}/scripts/relais-tcp.py" "$HOTE" "$RELAIS" 127.0.0.1 1445 > "$ESSAI/relais.log" 2>&1 &
    pids+=($!)
    smb=" $RELAIS"
fi
sleep 1

cp "$PRAM_MODELE" "$ESSAI/pram.bin"
opts=(--ethernet 3 --pram "$ESSAI/pram.bin")
if [ "${MAMBA_MACHINE:-Plus}" = SE30 ]; then
    export MAMBA_ROM="$ROMS/256KB ROMs/1988-09 - 97221136 - Mac II FDHD & IIx & IIcx.ROM"
    opts+=(--model SE30 --video-rom "${REPO_ROOT}/build/snow/systemes/se30-video.rom")
fi
status=0
# Compte de test Samba (build/libsmb2/samba/test.env, jamais versionné) :
# « utilisateur », puis « mot de passe », sur la copie jetable du disque.
if [ -n "$smb" ]; then
    . "${REPO_ROOT}/build/libsmb2/samba/test.env"
    printf '%s\n%s\n' "$MAMBA_SMB_USER" "$MAMBA_SMB_PASSWORD" > "$ESSAI/compte.txt"
    chmod 600 "$ESSAI/compte.txt"
    export MAMBA_COMPTE="$ESSAI/compte.txt"
fi
# MAMBA_FINDER=1 : vrai Finder, MambaTest à la racine en mode connexion
# (fichier « Mamba Connexion ») ; les clics viennent des options passées au banc.
app="${REPO_ROOT}/build/retro68/MambaTest.bin"
if [ "${MAMBA_FINDER:-0}" = 1 ]; then
    export MAMBA_APPLICATIONS="$app${MAMBA_APPLICATIONS:+,$MAMBA_APPLICATIONS}" MAMBA_CONNEXION=1
    app=--finder
fi
MAMBA_HOTE="$HOTE $BASE$smb" MAMBA_SYSTEM="$IMAGE" \
    MAMBA_EXTENSIONS="${MAMBA_INIT:-${REPO_ROOT}/build/retro68/MambaTrace.bin}" MAMBA_SECONDS="${MAMBA_SECONDS:-180}" \
    "${REPO_ROOT}/scripts/banc-snow.sh" "$app" "${opts[@]}" "$@" || status=$?
printf '\n--- serveurs de l'\''hôte ---\n'
cat "$ESSAI/serveurs.log"
[ -f "$ESSAI/relais.log" ] && { printf -- '--- relais ---\n'; cat "$ESSAI/relais.log"; }
exit "$status"
