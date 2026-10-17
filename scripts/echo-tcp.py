# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Serveur d'écho TCP pour le banc réseau : renvoie ce qu'il reçoit et
journalise chaque connexion sur la sortie standard.

Usage : python3 -I scripts/echo-tcp.py [ADRESSE] [PORT]   (127.0.0.1 7777)
"""
import socket
import sys

host = sys.argv[1] if len(sys.argv) > 1 else "127.0.0.1"
port = int(sys.argv[2]) if len(sys.argv) > 2 else 7777
srv = socket.socket()
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind((host, port))
srv.listen(4)
print(f"écho sur {host}:{port}", flush=True)
while True:
    conn, peer = srv.accept()
    print(f"connexion de {peer[0]}:{peer[1]}", flush=True)
    with conn:
        while data := conn.recv(4096):
            print(f"  {len(data)} octets : {data!r}", flush=True)
            conn.sendall(data)
    print("  fermée", flush=True)
