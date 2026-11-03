# SM-10 · Refus de connexion intermittent sur le Plus

[English](../../en/notes/sm-10-intermittent-connection-refusal.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, profil de diagnostic (MambaTrace) ; serveur : Samba 4.19 témoin, par le relais du banc réseau. Révision de base `51221b6` plus ce changement. Statut : exécuté en émulation.

## Objet

Sur le Plus, la connexion du client résident au Samba témoin échouait parfois : MambaTest affichait `connect err=-36 result=-111` après environ 1 510 ticks, jamais sur la SE/30 ([FN-04](fn-04-document-types-and-applications.md), [SM-09](sm-09-macos-file-sharing.md)). Le code `-111` (`ECONNREFUSED`) faisait soupçonner un `STATUS_LOGON_FAILURE`, donc une réponse NTLMv2 fausse calculée par le 68000. Il fallait établir la cause et la corriger.

## Cause

L'authentification n'était pas en cause. La connexion TCP n'aboutissait pas :

- **Port local réutilisé.** Laissé à MacTCP, le port local de chaque connexion est pris entre 1024 et 2047. Sur 30 connexions du Plus, quatre ont repris un port employé par une connexion fermée de 11 à 33 secondes plus tôt, en temps de l'hôte.
- **NAT de Snow.** Le NAT de Snow v1.5.0 garde une connexion TCP fermée dans sa table pendant 45 secondes (`NAT_TIMEOUT_TCP_CLOSED`, `nat/src/lib.rs`). Un SYN dont les adresses et les ports correspondent à une entrée de la table est tenu pour déjà traité (`handle_outbound_tcp`) : il n'est transmis ni à l'hôte ni à la pile TCP du NAT, et aucun SYN-ACK ne revient. Constaté dans les sources de Snow.
- **Code d'erreur.** MacTCP répète le SYN, abandonne, et termine `TCPActiveOpen` sur `openFailed`, que [socket_shim.c](../../../src/net/socket_shim.c) traduit en `ECONNREFUSED`. libsmb2 traduit aussi `STATUS_LOGON_FAILURE` en `ECONNREFUSED` : les deux causes donnent `-111`.

Les quatre connexions dont le port avait été réutilisé sont exactement les quatre échecs. Pourquoi la SE/30 n'a jamais montré le défaut n'est pas établi : la suite de ports de MacTCP ou le rythme de l'émulation par rapport à l'horloge de l'hôte peuvent différer ; aucune capture n'a été faite sur la SE/30 sans la correction.

## Correction

[socket_shim.c](../../../src/net/socket_shim.c) remplit désormais le champ `localPort` de `TCPActiveOpen` : le premier port est tiré de `TickCount` dans la plage dynamique (49152 à 65535), puis chaque connexion prend le suivant. Un même port ne revient qu'après 16 384 connexions. Rien ne change dans libsmb2. Un pare-feu ou un routeur NAT qui garde une connexion fermée quelque temps se comporterait comme le NAT de Snow ; la correction vaut aussi pour lui, sans que ce cas ait été essayé.

Le choix du port est ensuite passé dans [tcp_stream.c](../../../src/net/tcp_stream.c) (`tcp_next_local_port`), que `tcp_connect` emploie aussi : les connexions directes de MambaTest, dont celle qui commande le relais du banc, laissaient encore MacTCP choisir. Sur la SE/30 émulée, la seconde commande du relais a repris le port 1121, fermé 3,3 s plus tôt ; son SYN est resté sans réponse et le contrôle « network loss: mute » a échoué ([SM-11](sm-11-read-throughput.md)).

## Distinguer les deux refus

MacTCP rend `openFailed` aussi bien pour un SYN sans réponse que pour un RST du serveur ([NT-01](nt-01-mactcp-under-snow.md)) : `ECONNREFUSED` reste la bonne traduction côté transport. C'est le refus d'authentification qui devient reconnaissable. Avant de détruire le contexte de libsmb2 après un échec, [smb_session.c](../../../src/extension/smb_volume/smb_session.c) lit son statut NT (`smb2_get_nterror`) ; le `Control` 129 rend alors `afpUserNotAuth` (-5023), l'erreur d'un serveur AppleShare qui refuse le nom ou le mot de passe, au lieu de `ioErr`. `result` garde l'errno de libsmb2.

| Essai, Plus, `MAMBA_LOOP=1` | Ligne de MambaTest |
| --- | --- |
| Samba témoin, mot de passe faux (fichier de compte temporaire, effacé après l'essai) | `connect err=-5023 result=-111 in 689 ticks` |
| Port 1447 de l'hôte, où rien n'écoute (`MAMBA_NO_SAMBA=1 MAMBA_SMB_PORT=1447`) | `connect err=-36 result=-111 in 35 ticks` |

## Méthode

MambaTest gagne un mode de boucle : si le fichier « Mamba Loop » du System Folder contient un nombre N, l'application connecte le client résident, démonte le volume et attend la libération du bloc, N fois, puis s'arrête. Le banc réseau le pose par `MAMBA_LOOP`. La carte DaynaPORT est capturée par `--pcap` :

```bash
MAMBA_LOOP=30 MAMBA_SECONDS=1500 scripts/network-bench.sh --pcap build/snow/loop.pcap
python3 -I scripts/pcap-smb-check.py build/snow/loop.pcap build/samba/test.env
```

[pcap-smb-check.py](../../../scripts/pcap-smb-check.py) liste les ouvertures TCP du Macintosh et signale un port local repris après la fermeture de sa connexion précédente. Pour chaque message NTLMSSP AUTHENTICATE, il recalcule sur l'hôte la réponse NTLMv2 (MS-NLMP 3.3.2) à partir du challenge du serveur, du blob envoyé et du mot de passe du fichier de compte, et la compare à celle du Macintosh. Le mot de passe et les hachages ne sont pas affichés.

## Résultats

| Essai | Connexions | Échecs | Ports locaux | Réponses NTLMv2 recalculées |
| --- | --- | --- | --- | --- |
| Plus, avant la correction | 30 | 4 | 1137 à 2034, 26 distincts ; 4 repris de 11 à 33 s après leur fermeture | 26 sur 26 identiques, toutes acceptées |
| Plus, avec la correction | 60 | 0 | 50152 à 50211, 60 distincts | 60 sur 60 identiques, toutes acceptées |
| SE/30, avec la correction | 20 | 0 | 49726 à 49745, 20 distincts | 20 sur 20 identiques, toutes acceptées |

Les trois essais terminent avec le code de sortie 0. Pour chaque échec, la capture montre un SYN répété sans réponse depuis un port déjà employé, puis un RST du Macintosh ; aucun message SMB n'est échangé. Sur le Plus, une connexion réussie prend de 1 550 à 1 671 ticks, un échec environ 1 512 ticks ; sur la SE/30, une connexion prend de 1 188 à 1 346 ticks.

Le calcul de NTLMv2 sur le 68000 est donc juste : MD4, HMAC-MD5, ordre des octets et horodatage (patch 0003) donnent la même réponse que le calcul de l'hôte dans les 106 sessions capturées.

## Essais de non-régression

| Essai | Résultat |
| --- | --- |
| Tests sur l'hôte (allocateur, extensions, noms, AppleDouble) | réussis |
| Banc réseau, Samba témoin, diagnostic, Plus et SE/30 | 111 contrôles sur 111, code de sortie 0 |
| Banc réseau, Samba témoin, production, Plus et SE/30 | 58 contrôles sur 58, code de sortie 0 |
| Banc réseau, Samba témoin, diagnostic, Plus, après le passage à `afpUserNotAuth` | 111 contrôles sur 111, code de sortie 0 |

La matrice des systèmes (volume en mémoire) n'a pas été relancée : le changement ne touche que l'ouverture TCP.

## Limites

- Exécuté en émulation seulement. Sur un réseau réel, sans NAT entre le Macintosh et le serveur, un port local réutilisé après un RST est accepté par le serveur ; le défaut ne se serait pas montré, et la correction n'y a pas été essayée.
- Le comportement du NAT de Snow est constaté dans ses sources et dans les captures ; il n'a pas été signalé au projet Snow.
- Un port local déjà employé par un autre flux MacTCP ouvert ferait échouer l'ouverture ; Mamba n'emploie qu'une connexion SMB à la fois.
- Un SYN sans réponse et un RST du serveur donnent le même `openFailed` ; seule la durée de l'échec, ou une capture, les sépare.

## Révisions

| Date | Révision |
| --- | --- |
| 19 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Refus d'authentification rendu en `afpUserNotAuth`, distinct d'une ouverture TCP refusée. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 20 octobre 2026 | Port local choisi aussi pour les connexions directes de MambaTest (`tcp_connect`). |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
