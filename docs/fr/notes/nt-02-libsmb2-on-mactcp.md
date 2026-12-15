# NT-02 · libsmb2 sur MacTCP : première session SMB

[English](../../en/notes/nt-02-libsmb2-on-mactcp.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, DaynaPORT SCSI/Link 1.2.2, MacTCP 2.0.6. Statut : exécuté en émulation ; rien n'a été exécuté sur matériel.

## Intégration

- **Sous-module** `external/libsmb2`, épinglé sur `4cce7691d2281dc9ecf0e5fa4d8d2f4860031df2`, la révision de la sonde ([ST-02](st-02-libsmb2-probe.md)). `lib/` et `include/` sont sous LGPL 2.1 (fichier `COPYING` du projet), compatible avec la GPL-3.0-or-later de Mamba.
- **Construction** ([CMakeLists.txt](../../../CMakeLists.txt)) :
  - bibliothèque statique `smb2mac`, faite des 53 `lib/*.c` compilés tels quels ;
  - `-Os`, sections séparées et `--gc-sections` à l'édition de liens ;
  - famille `printf` redirigée vers les versions entières de newlib, comme la variante allégée de la sonde ;
  - avertissements de libsmb2 masqués (`-w`).
- **Portage sans toucher aux sources** ([src/smb2port](../../../src/smb2port)) : `config.h` repris de la sonde, et `mamba_socket.h` (depuis renommé `socket_shim.h`), inclus d'office, qui déclare les types réseau absents du SDK et renomme `socket`, `connect`, `readv`, `writev`, `poll`, `close`, `fcntl`, `getaddrinfo`… vers leur version Mamba.
- **Correctif** [patches/libsmb2/0002-max-vectors-configurable.patch](https://github.com/jpep-in/mamba/blob/bf42907/patches/libsmb2/0002-max-vectors-configurable.patch) : `SMB2_MAX_VECTORS` réglable, fixé à 32 par CMake au lieu de 256. Mesure et raison : [MF-01](mf-01-subfolders-and-metadata.md).
- **Correctif** [patches/libsmb2/0001-portable-endian-big-endian.patch](https://github.com/jpep-in/mamba/blob/bf42907/patches/libsmb2/0001-portable-endian-big-endian.patch), appliqué par CMake à une copie de `portable-endian.h` dans le dossier de construction, placée avant les en-têtes du sous-module.
  - Sans plateforme reconnue, ce fichier tombe sur une branche « GCC » qui suppose un processeur petit-boutiste : sur 68000, tous les champs SMB partaient à l'envers, et Samba fermait la connexion sans répondre à la NEGOTIATE.
  - Le correctif ajoute une branche GCC gros-boutiste choisie par `__BYTE_ORDER__`. Il est proposable à l'amont.

## Adaptateur sockets ([src/net/socket_shim.c](../../../src/net/socket_shim.c))

Il s'appuie sur le transport asynchrone [tcp_stream](../../../src/net/tcp_stream.c). Chaque socket correspond à un flux MacTCP :
- `connect` lance `TCPActiveOpen` en asynchrone et rend `EINPROGRESS` ; le résultat passe par `poll` (`POLLOUT`) puis `getsockopt(SO_ERROR)`, comme l'attend `smb2_service` ;
- une réception `TCPRcv` reste toujours en cours dans un tampon de 4 Ko : `readv` y puise, ou rend `EAGAIN` ;
- `writev` copie les données (8 Ko au plus) et lance un `TCPSend` asynchrone. Pendant cet envoi, que MacTCP n'achève qu'à l'acquittement, un second tampon de 8 Ko accumule les écritures suivantes, envoyées ensemble ensuite ; `EAGAIN` seulement quand il est plein ;
- `close` abandonne le flux s'il reste des appels en cours, attend leur fin, puis libère ;
- `getaddrinfo` ne lit que des adresses IPv4 numériques ; pas de DNS.

**`mamba_socket_events` ne fait que constater l'état des opérations**, sans attendre. La boucle de l'appelant (MambaTest, plus tard le code résident) borne seule ses attentes.

## Session constatée

MambaTest, sous [scripts/network-bench.sh](../../../scripts/network-bench.sh), contre le Samba témoin (Samba 4.19.9, compte `mamba` de test) :
1. `smb2_connect_share_async` en dialecte 2.1 (NEGOTIATE, SESSION_SETUP NTLMSSP, TREE_CONNECT au partage `temoin`) : réussi ;
2. `smb2_opendir_async` sur la racine : 5 entrées (`temoin-64k.txt`, `Lisez-moi.txt`, `Dossier-200`, `.`, `..`) ;
3. `smb2_open_async`, puis `smb2_read_async` par blocs de 16 Ko : 65 536 octets, `cksum` **1434117245**, la valeur de référence ;
4. `smb2_close_async`, puis `smb2_disconnect_share_async`, et enfin `smb2_destroy_context`.

**Résultat : 64 contrôles sur 64, sur Plus comme sur SE/30.**

Le compte de test est déposé par le banc dans le fichier « Mamba Account » de la copie jetable du disque ; MambaTest ne l'affiche jamais.

**Taille** : MambaTest, avec libsmb2 et l'adaptateur, fait 219 520 octets (fichier MacBinary).

**Mémoire** : il reste 12,6 Ko non rendus après la destruction du contexte. Ce sont les structures de socket, gardées pour être réutilisées (tampons de 4 et 8 Ko) ; aucune fuite de libsmb2 n'est constatée ici.

## Durées : ce que Snow fausse

| Mesure (ticks émulés) | Plus | SE/30 |
| --- | ---: | ---: |
| Aller-retour d'un écho de 23 octets | 174 à 188 | 144 |
| 64 Ko bruts, tampon de flux 8 / 32 / 64 Ko | 1 032 / 369 / 306 | 707 / 228 / 192 |
| Connexion au partage (NTLMSSP) | 826 | 521 |
| Lecture SMB de 64 Ko par blocs de 16 Ko | 1 704 | 935 |

La capture `--pcap`, horodatée en temps réel de l'hôte, explique ces chiffres :
- un aller-retour dure environ 0,33 s réelle ;
- le NAT de Snow acquitte avec environ 200 ms de retard, puis transmet la réponse environ 100 ms plus tard ;
- l'émulation tourne environ 9 fois plus vite que le matériel, y compris en mode `--accurate` du runner sans fenêtre.

**Les durées réseau sous Snow ne disent donc rien du matériel.** On peut en tirer deux enseignements seulement :
- **la fenêtre de réception compte** : le tampon de flux de MacTCP passe à 32 Ko pour la socket SMB ;
- **le nombre d'allers-retours compte** : avec des blocs de 16 Ko au lieu de 4 Ko, la lecture passe de 4 440 à 2 528 ticks (tampon de 8 Ko).

La capture montre aussi que MacTCP annonce un MSS de 536 octets.

## Limites

- `smb2_disconnect_share_async` rend `-EIO` : Samba ferme la connexion à la fin de la session, comme dans les mesures sur l'hôte (« Read from socket failed »). C'est sans effet sur les données, mais la fin devra être reconnue proprement.
- Dialecte 2.1 sans signature exigée ; ni 3.x, ni chiffrement, ni signature imposée n'ont été essayés sur 68000.
- La session tourne dans une application, avec une pile portée à 48 Ko ; rien dans le code résident.
- `NTLM_USER_FILE` (stdio) et `time()` de newlib sont présents mais non exercés.
- Pas de DNS ; une adresse IPv4 et un port sont fournis par le banc.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code NT-02 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
| 15 décembre 2026 | Patch repris par libsmb2 en amont et retiré du dépôt : lien vers sa dernière version dans l'historique ([SM-14](sm-14-libsmb2-7.md)). |
