#!/bin/sh
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Comparison server, one role per container:
#   init  writes the bench files on the shared volume (/srv/banc);
#   afp   tap interface (atalk0, or MAMBA_ATALK_IF), then atalkd and Netatalk
#         (AFP over AppleTalk);
#   smb   Samba on the same volume.
set -eu

BANC=/srv/banc

case "${1:-}" in
init)
    # Deterministic files: their cksum is recomputed on the host with the
    # same commands (docs/en/notes/bn-04-appleshare-comparison.md).
    if [ -f "$BANC/.mamba-banc" ]; then exit 0; fi
    mkdir -p "$BANC/Dossier-200"
    yes "Mamba banc 0123456789abcdef" | head -c 1048576 > "$BANC/Banc-1Mo"
    yes "Mamba banc 0123456789abcdef" | head -c 8388608 > "$BANC/Banc-8Mo"
    for i in $(seq 1 200); do printf 'Fichier %03d\r' "$i" > "$BANC/Dossier-200/Fichier-$i"; done
    chmod -R a+rX "$BANC"
    touch "$BANC/.mamba-banc"
    cksum "$BANC/Banc-1Mo" "$BANC/Banc-8Mo"
    ;;
afp)
    # atalk0: the host bridge gives frames for its Wi-Fi address, so atalk0
    # takes that Ethernet address (MAMBA_ATALK_MAC). Emulated bench: the tap
    # interface of Snow, created by run.sh, keeps its own address.
    iface="${MAMBA_ATALK_IF:-atalk0}"
    ip tuntap add dev "$iface" mode tap 2>/dev/null || true
    [ -z "${MAMBA_ATALK_MAC:-}" ] || ip link set "$iface" address "$MAMBA_ATALK_MAC"
    ip link set "$iface" up
    printf '%s -phase 2\n' "$iface" > /etc/netatalk/atalkd.conf
    # atalkd probes the network at startup: wait for the other end (carrier
    # up once tap-bridge.py or Snow holds the interface).
    echo "Waiting for the other end of $iface (EtherTalk bridge or Snow)"
    until [ "$(cat "/sys/class/net/$iface/carrier" 2>/dev/null)" = 1 ]; do sleep 1; done
    atalkd
    n=0
    # afpd registers its NBP name once atalkd has given atalk0 an address.
    until awk -v i="$iface" '$1 == i && $2 !~ /^0000:/ { found = 1 } END { exit !found }' \
            /proc/net/atalk/interface 2>/dev/null || [ "$n" -ge 60 ]; do
        sleep 1; n=$((n + 1))
    done
    printf 'mamba:%s\n' "$MAMBA_SMB_PASSWORD" | chpasswd >/dev/null
    exec netatalk -d
    ;;
smb)
    printf '%s\n%s\n' "$MAMBA_SMB_PASSWORD" "$MAMBA_SMB_PASSWORD" | smbpasswd -a -s mamba >/dev/null
    exec smbd --foreground --no-process-group --debug-stdout
    ;;
*)
    echo "Usage: entrypoint.sh init|afp|smb" >&2
    exit 2
    ;;
esac
