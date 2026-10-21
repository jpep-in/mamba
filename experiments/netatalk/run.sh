#!/usr/bin/env bash
# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
# Comparison server for the real Macintosh: the same files served over
# AppleTalk by Netatalk (AppleShare workstation) and over SMB2 by Samba
# (Mamba). See docs/en/notes/bn-04-appleshare-comparison.md.
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${HERE}/../.." && pwd)"
BUILD="${REPO_ROOT}/build/netatalk"
IMAGE=mamba-comparaison
VOLUME=mamba-banc
AFP=mamba-afp
SMB=mamba-smb
SMB_PORT=2445
RELAY_PORT=2446
# Host interface on the network of the Macintosh (Wi-Fi of the host).
IFACE="${MAMBA_IFACE:-en0}"
# Emulated bench: tap interface held by Snow's DaynaPORT card, and the address
# MacTCP of the network image already targets as its gateway (10.0.0.2/8).
SNOW_TAP=snow0
SNOW_HOST=10.0.0.1
# Second address: the server address that the MacTCP of the user's SE/30
# image already holds (192.168.1.80/24), for that image under Snow.
SNOW_HOST_LAN=192.168.1.175
# Witness Samba account, reused for both servers (never committed).
ACCOUNT="${REPO_ROOT}/build/libsmb2/samba/test.env"

usage() {
    cat <<EOF
Usage: $(basename "$0") <command>

  start   AppleTalk module in the Podman machine, image, bench files,
          containers ${AFP} (AFP over AppleTalk) and ${SMB} (127.0.0.1:${SMB_PORT})
  start-emulated
          same servers for the emulated bench (snow-bench.sh): tap ${SNOW_TAP} in
          the machine, ${SNOW_HOST}/24 for Samba, atalkd on ${SNOW_TAP}
  bridge  EtherTalk bridge ${IFACE} <-> ${AFP} (sudo, foreground, Ctrl-C to stop)
  relay   TCP relay <host address>:${RELAY_PORT} -> 127.0.0.1:${SMB_PORT} for Mamba (foreground)
  status  containers, AppleTalk interface, NBP registrations
  stop    stops and removes both containers (the volume stays)
EOF
}

# Fedora CoreOS does not ship the AppleTalk module: it comes from the
# kernel-modules-extra package of the same kernel build, signed by Fedora.
load_module() {
    podman machine ssh 'lsmod | grep -q "^appletalk "' 2>/dev/null && return 0
    local kernel arch ver rel rpm url
    kernel="$(podman machine ssh uname -r | tr -d '\r')"
    arch="${kernel##*.}"
    ver="${kernel%%-*}"
    rel="${kernel#*-}"; rel="${rel%.*}"
    rpm="kernel-modules-extra-${kernel}.rpm"
    url="https://kojipkgs.fedoraproject.org/packages/kernel/${ver}/${rel}/${arch}/${rpm}"
    mkdir -p "${BUILD}/${kernel}"
    if [ ! -f "${BUILD}/${kernel}/appletalk.ko.xz" ]; then
        curl -fsSL -o "${BUILD}/${kernel}/${rpm}" "$url"
        tar -xOf "${BUILD}/${kernel}/${rpm}" "lib/modules/${kernel}/kernel/net/appletalk/appletalk.ko.xz" \
            > "${BUILD}/${kernel}/appletalk.ko.xz"
    fi
    shasum -a 256 "${BUILD}/${kernel}/appletalk.ko.xz"
    podman machine ssh 'cat > /tmp/appletalk.ko.xz && xz -dkf /tmp/appletalk.ko.xz && sudo modprobe psnap && sudo insmod /tmp/appletalk.ko' \
        < "${BUILD}/${kernel}/appletalk.ko.xz"
    echo "AppleTalk module loaded in the Podman machine (${kernel})"
}

host_mac() {
    ifconfig "$IFACE" ether | awk '/ether/ { print $2 }'
}

prepare() {
    podman info >/dev/null 2>&1 || podman machine start >/dev/null
    [ -f "$ACCOUNT" ] || { echo "Run experiments/libsmb2/run.sh samba-start once for the test account." >&2; exit 1; }
    load_module
    podman build -q -t "$IMAGE" "$HERE" >/dev/null
    podman volume exists "$VOLUME" || podman volume create "$VOLUME" >/dev/null
    podman run --rm -v "${VOLUME}:/srv/banc" "$IMAGE" init
    podman rm -f "$AFP" "$SMB" >/dev/null 2>&1 || true
}

# Everything stays inside the Podman machine: Snow's card, atalkd and Samba
# share the tap interface, and no frame leaves the machine.
start_emulated() {
    prepare
    podman machine ssh "ip link show ${SNOW_TAP} >/dev/null 2>&1 || sudo ip tuntap add dev ${SNOW_TAP} mode tap; \
        sudo ip addr replace ${SNOW_HOST}/24 dev ${SNOW_TAP}; sudo ip addr replace ${SNOW_HOST_LAN}/24 dev ${SNOW_TAP}; \
        sudo ip link set ${SNOW_TAP} up"
    podman run -d --name "$AFP" --network host --cap-add NET_ADMIN --device /dev/net/tun \
        --env-file "$ACCOUNT" -e MAMBA_ATALK_IF="$SNOW_TAP" \
        -v "${VOLUME}:/srv/banc" "$IMAGE" afp >/dev/null
    # Samba on port 445 of the machine, reached by the emulated Mac at ${SNOW_HOST}.
    podman run -d --name "$SMB" --network host --env-file "$ACCOUNT" \
        -v "${VOLUME}:/srv/banc" "$IMAGE" smb >/dev/null
    echo "Emulated bench servers started on ${SNOW_TAP} (${SNOW_HOST}); next: snow-bench.sh"
}

start() {
    prepare
    # AFP: network namespace of the machine (DDP sockets exist only there),
    # NET_ADMIN for the tap interface and the AppleTalk addresses.
    podman run -d --name "$AFP" --network host --cap-add NET_ADMIN --device /dev/net/tun \
        --env-file "$ACCOUNT" -e MAMBA_ATALK_MAC="$(host_mac)" \
        -v "${VOLUME}:/srv/banc" "$IMAGE" afp >/dev/null
    podman run -d --name "$SMB" --env-file "$ACCOUNT" -p "127.0.0.1:${SMB_PORT}:445" \
        -v "${VOLUME}:/srv/banc" "$IMAGE" smb >/dev/null
    echo "Containers started; next: $(basename "$0") bridge, then $(basename "$0") relay"
}

case "${1:-}" in
start) start ;;
start-emulated) start_emulated ;;
bridge)
    podman ps --format '{{.Names}}' | grep -qx "$AFP" || { echo "Run start first." >&2; exit 1; }
    exec sudo python3 -I "${REPO_ROOT}/scripts/ethertalk-bridge.py" "$IFACE" "$AFP" "$(command -v podman)"
    ;;
relay)
    host="$(ipconfig getifaddr "$IFACE")"
    echo "Mamba server address: ${host}:${RELAY_PORT}, share banc"
    exec python3 -I "${REPO_ROOT}/scripts/tcp-relay.py" "$host" "$RELAY_PORT" 127.0.0.1 "$SMB_PORT"
    ;;
status)
    podman ps -a --filter "name=mamba-(afp|smb)" --format '{{.Names}} {{.Status}}'
    podman exec "$AFP" sh -c 'ip -br link show atalk0; cat /proc/net/atalk_iface 2>/dev/null; nbplkup' || true
    ;;
stop) podman rm -f "$AFP" "$SMB" >/dev/null 2>&1 || true ;;
*) usage; exit 2 ;;
esac
