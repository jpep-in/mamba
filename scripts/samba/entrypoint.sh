#!/bin/sh
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Start of the witness Samba: test account, witness Finder Info, then smbd.
set -eu

printf '%s\n%s\n' "$MAMBA_SMB_PASSWORD" "$MAMBA_SMB_PASSWORD" | smbpasswd -a -s mamba >/dev/null

# 60-byte AFP_AfpInfo stream (magic "AFP\0", version 1.0, Finder Info of
# type TEXT and creator ttxt), as macOS writes it. streams_xattr stores a
# stream in an extended attribute followed by a null byte.
afpinfo=0x4146500000000100000000008000000054455854747478740000000000000000
afpinfo=${afpinfo}00000000000000000000000000000000000000000000000000000000
setfattr -n 'user.DosStream.AFP_AfpInfo:$DATA' -v "${afpinfo}00" /srv/temoin/temoin-64k.txt

# "Avec-ressources": same Finder Info, and a 333-byte resource fork in the
# AFP_Resource stream (fruit:resource = stream), holding a 'STR ' 128
# resource, "Ressource temoin Mamba" (Inside Macintosh I-128).
setfattr -n 'user.DosStream.AFP_AfpInfo:$DATA' -v "${afpinfo}00" /srv/temoin/Avec-ressources
rsrc=0x000001000000011b0000001b00000032$(printf '%0480d' 0)
rsrc=${rsrc}0000001716526573736f757263652074656d6f696e204d616d6261
rsrc=${rsrc}000001000000011b0000001b000000320000000000000000001c0032
rsrc=${rsrc}0000535452200000000a0080ffff0000000000000000
setfattr -n 'user.DosStream.AFP_Resource:$DATA' -v "${rsrc}00" /srv/temoin/Avec-ressources

# "Dessin": a MacPaint document (Finder Info PNTG/MPNT). A header of 512
# null bytes (version 0: default patterns), then 720 rows of 72 bytes, each
# packed by PackBits (Inside Macintosh I-470): white rows, except a black
# rectangle 64 pixels wide on rows 100 to 199.
{
    head -c 512 /dev/zero
    row=0
    while [ "$row" -lt 720 ]; do
        if [ "$row" -ge 100 ] && [ "$row" -lt 200 ]; then
            printf 'f900f9ffc900'           # 8 white bytes, 8 black, 56 white
        else
            printf 'b900'                   # 72 white bytes
        fi
        row=$((row + 1))
    done | xxd -r -p
} > /srv/temoin/Dessin
pntginfo=$(printf '%s' "$afpinfo" | sed 's/5445585474747874/504e54474d504e54/')
setfattr -n 'user.DosStream.AFP_AfpInfo:$DATA' -v "${pntginfo}00" /srv/temoin/Dessin

# "temoin-flux" share: the same streams, stored by streams_xattr alone.
setfattr -n 'user.DosStream.AFP_AfpInfo:$DATA' -v "${afpinfo}00" /srv/temoin-flux/Avec-ressources
setfattr -n 'user.DosStream.AFP_Resource:$DATA' -v "${rsrc}00" /srv/temoin-flux/Avec-ressources

# "temoin-ad" share: an AppleDouble file "._Avec-ressources", as macOS
# writes it on a server without named streams. Header $00051607, version 2,
# 16 filler bytes, two entries: Finder Info (9) at $32, 32 bytes, resource
# fork (2) at $52, 333 bytes.
ad=00051607                                     # magic
ad=${ad}00020000                                # version
ad=${ad}00000000000000000000000000000000        # filler
ad=${ad}0002                                    # two entries
ad=${ad}000000090000003200000020                # Finder Info: ID 9, $32, 32 bytes
ad=${ad}00000002000000520000014d                # resource fork: ID 2, $52, 333 bytes
ad=${ad}5445585474747874000000000000000000000000000000000000000000000000 # TEXT ttxt
printf '%s%s' "$ad" "${rsrc#0x}" | xxd -r -p > /srv/temoin-ad/._Avec-ressources

# Discovery: NBNS (nmbd) and mDNS (Avahi), in the background.
nmbd --daemon
avahi-daemon --daemonize --no-drop-root

exec smbd --foreground --no-process-group --debug-stdout
