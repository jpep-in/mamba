# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""TCP test servers for the MacTCP transport, one behavior per port from BASE:
  BASE     immediate echo
  BASE+1   fragmented echo: 3 bytes every 50 ms (partial reads)
  BASE+2   silent: accepts, reads, never answers (timeout and abort on the Mac)
  BASE+3   closing: accepts, reads once, closes without answering
  BASE+4   nothing listens (connection refused)
  BASE+5   bulk: sends 65,536 bytes on connection, then closes
Every event is logged on standard output.

Usage: python3 -I scripts/test-servers.py [ADDRESS] [BASE]   (0.0.0.0 7777)
"""
import socket
import sys
import threading
import time

host = sys.argv[1] if len(sys.argv) > 1 else "0.0.0.0"
base = int(sys.argv[2]) if len(sys.argv) > 2 else 7777


def log(msg):
    print(msg, flush=True)


def echo(conn, name):
    while data := conn.recv(4096):
        log(f"  {name} {len(data)} bytes received, sent back")
        conn.sendall(data)


def fragments(conn, name):
    while data := conn.recv(4096):
        log(f"  {name} {len(data)} bytes received, sent back 3 at a time")
        for i in range(0, len(data), 3):
            conn.sendall(data[i:i + 3])
            time.sleep(0.05)


def mute(conn, name):
    while data := conn.recv(4096):
        log(f"  {name} {len(data)} bytes received, no answer")


def cut(conn, name):
    data = conn.recv(4096)
    log(f"  {name} {len(data)} bytes received, closing")


def flood(conn, name):
    data = bytes(i * 7 + 3 & 0xFF for i in range(65536))
    t0 = time.time()
    conn.sendall(data)
    log(f"  {name} 65536 bytes sent in {time.time() - t0:.2f} s")


def serve(port, handler, name):
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((host, port))
    srv.listen(4)
    log(f"{name} on {host}:{port}")
    while True:
        conn, peer = srv.accept()
        log(f"{name}: connection from {peer[0]}:{peer[1]}")

        def run(c=conn):
            with c:
                try:
                    handler(c, name)
                except OSError as e:
                    log(f"  {name}: {e}")
            log(f"  {name}: closed")

        threading.Thread(target=run, daemon=True).start()


for offset, handler, name in ((0, echo, "echo"), (1, fragments, "fragments"), (2, mute, "silent"),
                              (3, cut, "closing"), (5, flood, "bulk")):
    threading.Thread(target=serve, args=(base + offset, handler, name), daemon=True).start()
log(f"refusal expected on port {base + 4}")
threading.Event().wait()
