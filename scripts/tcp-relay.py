# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""TCP relay for the network bench: Snow's NAT opens on the host a socket to
the exact address the emulated Mac targets, which cannot be 127.0.0.1
(MacTCP loopback). The relay listens on a host address and forwards to a
locally published service (witness Samba on 127.0.0.1:1445). It logs the
size of the exchanges, not their content. Enable it only for a test run: it
makes the service reachable from the local network.

Control port PORT+1, to simulate a network loss from the emulated Mac: a
byte "c" cuts the current connections (RST, server down), "m" mutes them
(nothing goes through, nothing is closed: cable pulled). Connections opened
afterwards work normally.

Usage: python3 -I scripts/tcp-relay.py LISTEN PORT TARGET TARGET_PORT
"""
import socket
import struct
import sys
import threading

listen_host, listen_port, target_host, target_port = sys.argv[1], int(sys.argv[2]), sys.argv[3], int(sys.argv[4])


conns = []                          # [client, upstream, state] of the relayed connections
lock = threading.Lock()


def pump(src, dst, label, state):
    total = 0
    try:
        while data := src.recv(65536):
            total += len(data)
            if state["muted"]:
                print(f"  {label} {len(data)} bytes dropped (muted)", flush=True)
                continue
            print(f"  {label} {len(data)} bytes", flush=True)
            dst.sendall(data)
    except OSError:
        pass
    finally:
        print(f"  {label} end, {total} bytes", flush=True)
        try:
            dst.shutdown(socket.SHUT_WR)
        except OSError:
            pass


def control():
    ctl = socket.socket()
    ctl.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ctl.bind((listen_host, listen_port + 1))
    ctl.listen(2)
    print(f"control on {listen_host}:{listen_port + 1}", flush=True)
    while True:
        c, _ = ctl.accept()
        with c:
            cmd = c.recv(1)
        with lock:
            current = list(conns)
            conns.clear()
        for client, upstream, state in current:
            if cmd == b"c":
                # A connection the Mac already closed stays in the list; macOS
                # refuses SO_LINGER on its socket (EINVAL): nothing to reset.
                try:
                    client.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                except OSError:
                    pass
                for s_ in (client, upstream):
                    try:
                        s_.close()
                    except OSError:
                        pass
            elif cmd == b"m":
                state["muted"] = True
        print(f"control: {cmd!r} on {len(current)} connection(s)", flush=True)


threading.Thread(target=control, daemon=True).start()
srv = socket.socket()
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind((listen_host, listen_port))
srv.listen(4)
print(f"relay {listen_host}:{listen_port} -> {target_host}:{target_port}", flush=True)
while True:
    client, peer = srv.accept()
    print(f"connection from {peer[0]}:{peer[1]}", flush=True)
    upstream = socket.create_connection((target_host, target_port))
    state = {"muted": False}
    with lock:
        conns.append((client, upstream, state))
    threading.Thread(target=pump, args=(client, upstream, "Mac->Samba", state), daemon=True).start()
    threading.Thread(target=pump, args=(upstream, client, "Samba->Mac", state), daemon=True).start()
