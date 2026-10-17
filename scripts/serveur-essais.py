# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Serveurs TCP de test du transport MacTCP, un comportement par port à partir
de BASE :
  BASE     écho immédiat
  BASE+1   écho fragmenté : 3 octets toutes les 50 ms (lectures partielles)
  BASE+2   muet : accepte, lit, ne répond jamais (délai et abandon côté Mac)
  BASE+3   coupure : accepte, lit une fois, ferme sans répondre
  BASE+4   rien n'écoute (connexion refusée)
  BASE+5   débit : envoie 65 536 octets dès la connexion, puis ferme
Chaque événement est journalisé sur la sortie standard.

Usage : python3 -I scripts/serveur-essais.py [ADRESSE] [BASE]   (0.0.0.0 7777)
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
        log(f"  {name} {len(data)} octets reçus, renvoyés")
        conn.sendall(data)


def fragments(conn, name):
    while data := conn.recv(4096):
        log(f"  {name} {len(data)} octets reçus, renvoyés par 3")
        for i in range(0, len(data), 3):
            conn.sendall(data[i:i + 3])
            time.sleep(0.05)


def mute(conn, name):
    while data := conn.recv(4096):
        log(f"  {name} {len(data)} octets reçus, aucune réponse")


def cut(conn, name):
    data = conn.recv(4096)
    log(f"  {name} {len(data)} octets reçus, fermeture")


def flood(conn, name):
    data = bytes(i * 7 + 3 & 0xFF for i in range(65536))
    t0 = time.time()
    conn.sendall(data)
    log(f"  {name} 65536 octets envoyés en {time.time() - t0:.2f} s")


def serve(port, handler, name):
    srv = socket.socket()
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((host, port))
    srv.listen(4)
    log(f"{name} sur {host}:{port}")
    while True:
        conn, peer = srv.accept()
        log(f"{name} : connexion de {peer[0]}:{peer[1]}")

        def run(c=conn):
            with c:
                try:
                    handler(c, name)
                except OSError as e:
                    log(f"  {name} : {e}")
            log(f"  {name} : fermée")

        threading.Thread(target=run, daemon=True).start()


for offset, handler, name in ((0, echo, "écho"), (1, fragments, "fragments"), (2, mute, "muet"),
                              (3, cut, "coupure"), (5, flood, "débit")):
    threading.Thread(target=serve, args=(base + offset, handler, name), daemon=True).start()
log(f"refus attendu sur le port {base + 4}")
threading.Event().wait()
