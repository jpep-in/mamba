# Copyright (C) 2026  Jonathan Pepin
# SPDX-License-Identifier: GPL-3.0-or-later
"""Relais TCP pour le banc réseau : le NAT de Snow ouvre côté hôte une socket
vers l'adresse exacte visée par le Mac émulé, qui ne peut pas viser
127.0.0.1 (bouclage de MacTCP). Le relais écoute sur une adresse de l'hôte et
renvoie vers un service publié en local (Samba témoin sur 127.0.0.1:1445).
Il journalise la taille des échanges, pas leur contenu. À n'activer que le
temps d'un essai : il rend le service joignable depuis le réseau local.

Port de contrôle PORT+1, pour simuler une perte réseau depuis le Mac émulé :
un octet « c » coupe les connexions en cours (RST, serveur tombé), « m » les
rend muettes (plus rien ne passe, rien n'est fermé : câble arraché). Les
connexions ouvertes ensuite fonctionnent normalement.

Usage : python3 -I scripts/relais-tcp.py ÉCOUTE PORT CIBLE PORT_CIBLE
"""
import socket
import struct
import sys
import threading

listen_host, listen_port, target_host, target_port = sys.argv[1], int(sys.argv[2]), sys.argv[3], int(sys.argv[4])


conns = []                          # [client, upstream, état] des connexions relayées
lock = threading.Lock()


def pump(src, dst, label, state):
    total = 0
    try:
        while data := src.recv(65536):
            total += len(data)
            if state["muet"]:
                print(f"  {label} {len(data)} octets perdus (muet)", flush=True)
                continue
            print(f"  {label} {len(data)} octets", flush=True)
            dst.sendall(data)
    except OSError:
        pass
    finally:
        print(f"  {label} fin, {total} octets", flush=True)
        try:
            dst.shutdown(socket.SHUT_WR)
        except OSError:
            pass


def control():
    ctl = socket.socket()
    ctl.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    ctl.bind((listen_host, listen_port + 1))
    ctl.listen(2)
    print(f"contrôle sur {listen_host}:{listen_port + 1}", flush=True)
    while True:
        c, _ = ctl.accept()
        with c:
            cmd = c.recv(1)
        with lock:
            current = list(conns)
            conns.clear()
        for client, upstream, state in current:
            if cmd == b"c":
                client.setsockopt(socket.SOL_SOCKET, socket.SO_LINGER, struct.pack("ii", 1, 0))
                for s_ in (client, upstream):
                    try:
                        s_.close()
                    except OSError:
                        pass
            elif cmd == b"m":
                state["muet"] = True
        print(f"contrôle : {cmd!r} sur {len(current)} connexion(s)", flush=True)


threading.Thread(target=control, daemon=True).start()
srv = socket.socket()
srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
srv.bind((listen_host, listen_port))
srv.listen(4)
print(f"relais {listen_host}:{listen_port} -> {target_host}:{target_port}", flush=True)
while True:
    client, peer = srv.accept()
    print(f"connexion de {peer[0]}:{peer[1]}", flush=True)
    upstream = socket.create_connection((target_host, target_port))
    state = {"muet": False}
    with lock:
        conns.append((client, upstream, state))
    threading.Thread(target=pump, args=(client, upstream, "Mac->Samba", state), daemon=True).start()
    threading.Thread(target=pump, args=(upstream, client, "Samba->Mac", state), daemon=True).start()
