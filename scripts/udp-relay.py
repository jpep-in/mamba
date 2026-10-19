# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""UDP relay for the discovery bench (docs/en/notes/ch-04): Snow's NAT sends
the emulated Mac's datagrams to the host address it targets, while Podman
publishes the witness Samba's nmbd on 127.0.0.1 only. The relay listens on
a host address and forwards each datagram to the local service; answers go
back to the sender from the listening port. It logs sizes, not content.
Enable it only for a test run: it makes the service reachable from the
local network.

Usage: python3 -I scripts/udp-relay.py LISTEN PORT TARGET TARGET_PORT
"""
import select
import socket
import sys

listen_host, listen_port, target_host, target_port = sys.argv[1], int(sys.argv[2]), sys.argv[3], int(sys.argv[4])

front = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
front.bind((listen_host, listen_port))
upstream = {}                       # client address -> socket towards the target
print(f"udp relay {listen_host}:{listen_port} -> {target_host}:{target_port}", flush=True)
while True:
    readable, _, _ = select.select([front] + list(upstream.values()), [], [])
    for s in readable:
        data, source = s.recvfrom(65536)
        if s is front:
            if source not in upstream:
                upstream[source] = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            upstream[source].sendto(data, (target_host, target_port))
            print(f"  {source[0]}:{source[1]} -> {len(data)} bytes", flush=True)
        else:
            client = next(c for c, u in upstream.items() if u is s)
            front.sendto(data, client)
            print(f"  {client[0]}:{client[1]} <- {len(data)} bytes", flush=True)
