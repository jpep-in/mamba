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

exec smbd --foreground --no-process-group --debug-stdout
