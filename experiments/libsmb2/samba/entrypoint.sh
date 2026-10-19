#!/bin/sh
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Démarrage du Samba témoin : compte de test, Finder Info témoin, puis smbd.
set -eu

printf '%s\n%s\n' "$MAMBA_SMB_PASSWORD" "$MAMBA_SMB_PASSWORD" | smbpasswd -a -s mamba >/dev/null

# Flux AFP_AfpInfo de 60 octets (magic « AFP\0 », version 1.0, Finder Info de
# type TEXT et créateur ttxt), tel que macOS l'écrit. streams_xattr stocke un
# flux dans un attribut étendu suivi d'un octet nul.
afpinfo=0x4146500000000100000000008000000054455854747478740000000000000000
afpinfo=${afpinfo}00000000000000000000000000000000000000000000000000000000
setfattr -n 'user.DosStream.AFP_AfpInfo:$DATA' -v "${afpinfo}00" /srv/temoin/temoin-64k.txt

# « Avec-ressources » : même Finder Info, et une resource fork de 333 octets
# dans le flux AFP_Resource (fruit:resource = stream), qui contient une
# ressource 'STR ' 128, « Ressource temoin Mamba » (Inside Macintosh I-128).
setfattr -n 'user.DosStream.AFP_AfpInfo:$DATA' -v "${afpinfo}00" /srv/temoin/Avec-ressources
rsrc=0x000001000000011b0000001b00000032$(printf '%0480d' 0)
rsrc=${rsrc}0000001716526573736f757263652074656d6f696e204d616d6261
rsrc=${rsrc}000001000000011b0000001b000000320000000000000000001c0032
rsrc=${rsrc}0000535452200000000a0080ffff0000000000000000
setfattr -n 'user.DosStream.AFP_Resource:$DATA' -v "${rsrc}00" /srv/temoin/Avec-ressources

# « Dessin » : document MacPaint (Finder Info PNTG/MPNT). En-tête de 512
# octets nuls (version 0 : motifs par défaut), puis 720 lignes de 72 octets
# compressées une à une par PackBits (Inside Macintosh I-470) : lignes
# blanches, sauf un rectangle noir de 64 points sur les lignes 100 à 199.
{
    head -c 512 /dev/zero
    row=0
    while [ "$row" -lt 720 ]; do
        if [ "$row" -ge 100 ] && [ "$row" -lt 200 ]; then
            printf 'f900f9ffc900'           # 8 octets blancs, 8 noirs, 56 blancs
        else
            printf 'b900'                   # 72 octets blancs
        fi
        row=$((row + 1))
    done | xxd -r -p
} > /srv/temoin/Dessin
pntginfo=$(printf '%s' "$afpinfo" | sed 's/5445585474747874/504e54474d504e54/')
setfattr -n 'user.DosStream.AFP_AfpInfo:$DATA' -v "${pntginfo}00" /srv/temoin/Dessin

# Partage « temoin-flux » : mêmes flux, stockés par streams_xattr seul.
setfattr -n 'user.DosStream.AFP_AfpInfo:$DATA' -v "${afpinfo}00" /srv/temoin-flux/Avec-ressources
setfattr -n 'user.DosStream.AFP_Resource:$DATA' -v "${rsrc}00" /srv/temoin-flux/Avec-ressources

# Partage « temoin-ad » : fichier AppleDouble « ._Avec-ressources », tel que
# macOS l'écrit sur un serveur sans flux nommés. En-tête $00051607, version 2,
# 16 octets de remplissage, deux entrées : Finder Info (9) à $32 sur 32
# octets, resource fork (2) à $52 sur 333 octets.
ad=00051607                                     # magic
ad=${ad}00020000                                # version
ad=${ad}00000000000000000000000000000000        # remplissage
ad=${ad}0002                                    # deux entrées
ad=${ad}000000090000003200000020                # Finder Info : ID 9, $32, 32 octets
ad=${ad}00000002000000520000014d                # resource fork : ID 2, $52, 333 octets
ad=${ad}5445585474747874000000000000000000000000000000000000000000000000 # TEXT ttxt
printf '%s%s' "$ad" "${rsrc#0x}" | xxd -r -p > /srv/temoin-ad/._Avec-ressources

# Découverte : NBNS (nmbd) et mDNS (Avahi), en arrière-plan.
nmbd --daemon
avahi-daemon --daemonize --no-drop-root

exec smbd --foreground --no-process-group --debug-stdout
