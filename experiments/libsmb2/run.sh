#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Mesures libsmb2 pour la décision M4 : allocations d'une session hôte en lecture
# seule et taille d'une ressource de code liée par Retro68. Rien n'est exécuté
# sur Macintosh ; les produits restent dans build/libsmb2/.
set -euo pipefail

# Révision épinglée : toute mesure publiée cite ce SHA.
LIBSMB2_REV=4cce7691d2281dc9ecf0e5fa4d8d2f4860031df2
LIBSMB2_URL=https://github.com/sahlberg/libsmb2.git

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${HERE}/../.." && pwd)"
BUILD="${REPO_ROOT}/build/libsmb2"
SRC="${BUILD}/src"
RETRO68_ROOT="${RETRO68_ROOT:-${REPO_ROOT}/../Retro68-build/toolchain}"
SAMBA_IMAGE=mamba-samba-temoin
SAMBA_CONTAINER=mamba-samba-temoin
SAMBA_PORT=1445
# Banc de découverte : NBNS (137) et mDNS (5353) du conteneur, en UDP.
SAMBA_NBNS_PORT=1137
SAMBA_MDNS_PORT=15353

usage() {
    cat <<EOF
Usage : $(basename "$0") <commande>

  source         copie de libsmb2 à ${LIBSMB2_REV:0:12} dans build/libsmb2/src
  host           libsmb2 hôte instrumentée et programme session-probe
  session <url>  session lecture seule ; mot de passe dans MAMBA_SMB_PASSWORD
  m68k [allege]  ressource de code plate liée par Retro68 (-m68000), tailles et pile ;
                 « allege » : printf entier de newlib et noms MacsBug retirés
  samba-start    serveur Samba témoin (Podman) sur 127.0.0.1:${SAMBA_PORT}
  samba-session  session contre le serveur témoin, sur le fichier de 64 Ko
  samba-stop     arrêt du serveur témoin

Options de session (avant l'URL) : -v 2.02|2.10|3.0|3.02|3.1.1|any, -s (signature
exigée), -e (chiffrement), -c taille de lecture, -d dossier à énumérer, -m (Finder Info).
EOF
}

prepare_source() {
    local ref="${REPO_ROOT}/reference/libsmb2" from
    if [ -d "${SRC}/.git" ] && [ "$(git -C "$SRC" rev-parse HEAD)" = "$LIBSMB2_REV" ]; then
        return 0
    fi
    case "$SRC" in "${REPO_ROOT}/build/"*) rm -rf "$SRC" ;; *) exit 1 ;; esac
    git init -q "$SRC"
    # La copie de reference/ évite un téléchargement si elle contient la révision.
    if git -C "$ref" cat-file -e "${LIBSMB2_REV}^{commit}" 2>/dev/null; then from="$ref"; else from="$LIBSMB2_URL"; fi
    git -C "$SRC" fetch -q --depth 1 "$from" "$LIBSMB2_REV"
    git -C "$SRC" checkout -q --detach FETCH_HEAD
    printf 'libsmb2 %s préparée depuis %s\n' "$(git -C "$SRC" rev-parse HEAD)" "$from"
}

build_host() {
    prepare_source
    cmake -S "$SRC" -B "${BUILD}/host-lib" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DBUILD_SHARED_LIBS=OFF -DENABLE_EXAMPLES=OFF -DENABLE_UTILS=OFF \
        -DENABLE_LIBKRB5=OFF -DENABLE_GSSAPI=OFF -DENABLE_LIBDCERPC=OFF \
        "-DCMAKE_C_FLAGS=-include ${HERE}/host/alloc_shim.h" >/dev/null
    cmake --build "${BUILD}/host-lib" --target smb2 >/dev/null
    cc -std=gnu99 -O1 -g -Wall -Wextra -I "${SRC}/include" -I "${HERE}/host" \
        -o "${BUILD}/session-probe" "${HERE}/host/session_probe.c" "${HERE}/host/mamba_alloc.c" \
        "${BUILD}/host-lib/lib/libsmb2.a"
    printf 'Produit : %s\n' "${BUILD}/session-probe"
}

run_session() {
    [ -x "${BUILD}/session-probe" ] || build_host
    "${BUILD}/session-probe" "$@"
}

build_m68k() {
    prepare_source
    local variant="${1:-brute}"
    local bin="${RETRO68_ROOT}/bin" out="${BUILD}/m68k-${variant}" obj="${BUILD}/m68k-${variant}/obj"
    local cflags=(-m68000 -Os -ffunction-sections -fdata-sections -fstack-usage -Wall
        -DHAVE_CONFIG_H -D_FILE_OFFSET_BITS=64 "-D_U_=__attribute__((unused))"
        -include "${HERE}/m68k/net_stub.h" -I "${HERE}/m68k"
        -I "${SRC}/include" -I "${SRC}/include/smb2" -I "${SRC}/lib")
    local ldflags=(-m68000 -Wl,--mac-flat -Wl,--gc-sections)
    case "$variant" in
        brute) ;;
        # Mesure seulement : printf entier de newlib (sans flottants) et noms
        # MacsBug retirés. Le printf entier peut ne pas gérer %ll.
        allege) cflags+=(-Dasprintf=asiprintf -Dvasprintf=vasiprintf -Dsnprintf=sniprintf
                         -Dvsnprintf=vsniprintf -Dsprintf=siprintf)
                ldflags+=(-Wl,--mac-strip-macsbug) ;;
        *) echo "Variante inconnue : $variant (brute ou allege)" >&2; exit 1 ;;
    esac
    rm -rf "$out"; mkdir -p "$obj"
    # Journaux et carte en anglais : le décompte et mapsum.py en lisent les intitulés.
    for f in "${SRC}"/lib/*.c "${HERE}"/m68k/net_stubs.c "${HERE}"/m68k/entry.c; do
        (cd "$obj" && LC_ALL=C "${bin}/m68k-apple-macos-gcc" "${cflags[@]}" -c "$f" \
            -o "$(basename "${f%.c}").o") 2>>"${out}/compile.log"
    done
    LC_ALL=C "${bin}/m68k-apple-macos-gcc" "${ldflags[@]}" \
        -Wl,-Map="${out}/mesure.map" -o "${out}/mesure.flt" "${obj}"/*.o 2>>"${out}/link.log"
    printf 'Ressource plate : %s octets (%s)\n' "$(wc -c < "${out}/mesure.flt" | tr -d ' ')" "${out}/mesure.flt"
    python3 -I "${HERE}/m68k/mapsum.py" "${out}/mesure.map" > "${out}/tailles.tsv"
    printf '\nRépartition (octets) : %s\n' "${out}/tailles.tsv"
    column -t -s $'\t' "${out}/tailles.tsv" | tail -n 1
    printf '\nPiles les plus profondes (-fstack-usage) :\n'
    cat "${obj}"/*.su | sort -t $'\t' -k2,2nr | head -n 12
    printf '\nAvertissements de compilation : %s\n' "$(grep -c 'warning:' "${out}/compile.log" || true)"
}

samba_start() {
    command -v podman >/dev/null || { echo "podman introuvable" >&2; exit 1; }
    podman info >/dev/null 2>&1 || { echo "Machine Podman arrêtée : lancer « podman machine start »." >&2; exit 1; }
    mkdir -p "${BUILD}/samba"
    # Identifiants de test générés localement, jamais versionnés.
    if [ ! -f "${BUILD}/samba/test.env" ]; then
        printf 'MAMBA_SMB_USER=mamba\nMAMBA_SMB_PASSWORD=%s\n' "$(LC_ALL=C tr -dc 'A-Za-z0-9' </dev/urandom | head -c 20)" \
            > "${BUILD}/samba/test.env"
        chmod 600 "${BUILD}/samba/test.env"
    fi
    podman build -q -t "$SAMBA_IMAGE" "${HERE}/samba" >/dev/null
    podman rm -f "$SAMBA_CONTAINER" >/dev/null 2>&1 || true
    podman run -d --name "$SAMBA_CONTAINER" --env-file "${BUILD}/samba/test.env" \
        -p "127.0.0.1:${SAMBA_PORT}:445" -p "127.0.0.1:${SAMBA_NBNS_PORT}:137/udp" \
        -p "127.0.0.1:${SAMBA_MDNS_PORT}:5353/udp" "$SAMBA_IMAGE" >/dev/null
    # Application de l'utilisateur, hors Git, posée sur le partage « temoin »
    # pour les essais du Finder (MAMBA_SHARE_APPLICATION= pour s'en passer).
    local app="${MAMBA_SHARE_APPLICATION-${REPO_ROOT}/build/snow/applications/TeachText-1.2.bin}"
    if [ -n "$app" ] && [ -f "$app" ]; then
        sleep 1
        python3 -I "${HERE}/samba/share-application.py" "$app" "$SAMBA_CONTAINER"
    fi
    printf 'Samba témoin : smb://mamba@127.0.0.1:%s/temoin\n' "$SAMBA_PORT"
}

samba_session() {
    [ -f "${BUILD}/samba/test.env" ] || { echo "Lancer d'abord samba-start." >&2; exit 1; }
    # shellcheck disable=SC1091
    MAMBA_SMB_PASSWORD="$(. "${BUILD}/samba/test.env" && printf '%s' "$MAMBA_SMB_PASSWORD")" \
        run_session "$@" "smb://mamba@127.0.0.1:${SAMBA_PORT}/temoin/temoin-64k.txt"
}

[ $# -ge 1 ] || { usage; exit 0; }
cmd="$1"; shift
case "$cmd" in
    source) prepare_source ;;
    host) build_host ;;
    session) run_session "$@" ;;
    m68k) build_m68k "$@" ;;
    samba-start) samba_start ;;
    samba-session) samba_session "$@" ;;
    samba-stop) podman rm -f "$SAMBA_CONTAINER" >/dev/null && echo "Samba témoin arrêté." ;;
    *) usage; exit 1 ;;
esac
