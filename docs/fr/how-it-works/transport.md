# Transport

[English](../../en/how-it-works/transport.md)

libsmb2 a été écrite pour des systèmes qui offrent des sockets POSIX. Le Macintosh classique n'en a pas : son réseau TCP/IP est MacTCP, un driver que l'on commande par le Device Manager. Cette page décrit MacTCP, puis les deux couches par lesquelles Mamba en fait des sockets non bloquantes pour libsmb2.

## Notions du Macintosh

**MacTCP.** MacTCP est la pile TCP/IP d'Apple pour le Macintosh classique. Elle se présente comme un driver, `.IPP`, que l'on ouvre par `OpenDriver` et que l'on commande par `PBControl`. Chaque opération est un `csCode` : `TCPCreate`, `TCPActiveOpen`, `TCPSend`, `TCPRcv`, `TCPClose`, `TCPRelease`, `TCPAbort`… Les paramètres sont placés dans un parameter block propre à MacTCP, à des offsets fixes.

**Flux.** Une connexion TCP est un flux (*stream*). `TCPCreate` crée le flux et lui confie un tampon de réception fourni par l'appelant, d'au moins 4 Ko ; la taille de ce tampon fixe la fenêtre de réception annoncée au serveur. `TCPRelease` détruit le flux et rend le tampon.

**Appels asynchrones.** Chaque commande peut être lancée de façon asynchrone. À sa fin, MacTCP appelle la routine désignée dans le parameter block. À la différence du Device Manager, qui passe le parameter block dans A0, MacTCP appelle cette routine comme une fonction C, le parameter block étant passé sur la pile. La routine s'exécute au niveau d'interruption : elle ne doit appeler ni le Memory Manager ni le File Manager.

**Sémantique d'envoi.** MacTCP envoie depuis le tampon de l'appelant, sans le copier, et ne termine `TCPSend` qu'à l'acquittement des données par le destinataire. Un appelant qui n'a qu'un tampon ne peut donc envoyer qu'une requête par aller-retour réseau.

**Interfaces.** La toolchain Retro68 ne fournit pas `MacTCP.h`, et les en-têtes d'Apple ne sont pas redistribuables.

## Conception de Mamba

```mermaid
flowchart LR
    Lib["libsmb2<br/>socket, connect, readv, writev, poll"] --> Shim["socket_shim.c<br/>sockets non bloquantes"]
    Shim --> Stream["tcp_stream.c<br/>appels asynchrones bornés"]
    Stream --> IPP["MacTCP<br/>driver .IPP"]
```

**Déclarations propres.** [mactcp_defs.h](../../../src/net/mactcp_defs.h) déclare les `csCode`, les offsets et les codes d'erreur employés. Le parameter block est un tableau d'octets, lu et écrit champ par champ. Ces valeurs ont été validées par des échanges réels, puis recoupées avec les en-têtes d'Apple, qui n'ont pas été copiés ([MacTCP sous Snow](../notes/nt-01-mactcp-under-snow.md)).

**Appels bornés.** [tcp_stream.c](../../../src/net/tcp_stream.c) lance chaque commande par `PBControlAsync`. Une structure `TcpCall` porte le parameter block en premier champ et un indicateur de fin, que la routine de fin pose sans rien toucher d'autre. Toute attente est bornée par `TickCount` ; au-delà du délai, `TCPAbort` termine la connexion et l'appel en cours, dont la fin est attendue avant que le tampon ne soit rendu.

**Sockets pour libsmb2.** [socket_shim.c](../../../src/net/socket_shim.c) implémente les fonctions de socket que libsmb2 appelle ; l'en-tête [socket_shim.h](../../../src/smb2port/socket_shim.h), inclus d'office à la compilation de libsmb2, les renomme vers ces versions sans modifier les sources de la bibliothèque. Chaque socket correspond à un flux MacTCP :

| Fonction | Comportement |
| --- | --- |
| `connect` | Lance `TCPActiveOpen` depuis un port local choisi par Mamba et rend `EINPROGRESS` ; le résultat est constaté par `poll`, puis lu par `getsockopt(SO_ERROR)` |
| `readv` | Puise dans un tampon de 4 Ko où un `TCPRcv` est toujours en cours ; `EAGAIN` s'il est vide |
| `writev` | Copie les données et lance un `TCPSend` ; pendant l'envoi, un second tampon de 8 Ko accumule les écritures suivantes ; `EAGAIN` seulement quand il est plein |
| `poll` | Constate l'état des appels, sans jamais attendre |
| `close` | Abandonne le flux si des appels sont en cours, attend leur fin, puis le libère |
| `getaddrinfo` | Lit une adresse IPv4 numérique ; aucune résolution DNS |

Le tampon de flux de chaque socket mesure 32 Ko. La boucle qui fait progresser libsmb2 est celle de l'appelant : dans l'extension, la boucle bornée du volume SMB (voir [Volume SMB](smb-volume.md)).

**Ordre des octets.** Le 68000 est gros-boutiste. Faute de plateforme reconnue, l'en-tête `portable-endian.h` de libsmb2 supposait un processeur petit-boutiste : tous les champs SMB partaient à l'envers. Un patch, appliqué à une copie de l'en-tête dans le dossier de construction, ajoute la branche gros-boutiste.

## Choix

**Adapter libsmb2 sous l'interface de sockets.** Ses fonctions de transport sont regroupées en une dizaine d'appels ; les remplacer laisse le protocole intact et les sources amont inchangées. Remplacer seulement `poll` n'aurait pas suffi : libsmb2 emploie aussi l'ouverture non bloquante, les entrées-sorties vectorisées et la résolution d'adresses ([étude initiale](../notes/st-01-initial-study.md), [libsmb2 sur MacTCP](../notes/nt-02-libsmb2-on-mactcp.md)).

**Tampon de flux de 32 Ko.** Sous Snow, 64 Ko bruts passent en 1 032 ticks avec un tampon de 8 Ko, en 369 ticks avec 32 Ko et en 306 avec 64 Ko, sur le Plus. 32 Ko donne l'essentiel du gain pour la moitié de la mémoire ([libsmb2 sur MacTCP](../notes/nt-02-libsmb2-on-mactcp.md#durées--ce-que-snow-fausse)).

**Second tampon d'envoi.** Comme MacTCP ne termine un envoi qu'à l'acquittement, un seul tampon limitait l'adaptateur à une requête par aller-retour. Le second tampon permet d'envoyer un lot de requêtes de métadonnées en une seule rafale d'environ 5 Ko ([MF-01](../notes/mf-01-subfolders-and-metadata.md)).

**Port local choisi par Mamba.** Laissé à MacTCP, le port local d'une connexion était pris entre 1024 et 2047 et revenait parfois moins d'une minute après la connexion précédente. Le NAT de Snow ignore alors le SYN, et 4 connexions sur 30 échouaient sur le Plus. Mamba prend ses ports dans la plage dynamique (49152 à 65535), un de plus à chaque connexion ; un équipement qui garde une connexion fermée quelque temps ne la confond donc pas avec la suivante ([SM-10](../notes/sm-10-intermittent-connection-refusal.md)).

**Déclarations écrites pour Mamba.** Les Universal Interfaces d'Apple ne sont pas redistribuables ; des déclarations propres, limitées à ce que Mamba emploie et vérifiées par l'essai, évitent toute dépendance non libre.

## Limites

- Les durées mesurées sous Snow ne disent rien du matériel : le NAT de l'émulateur retarde chaque acquittement d'environ 200 ms.
- Aucune résolution de noms : le serveur est désigné par son adresse IPv4.
- `EGetInfo` sur le driver Ethernet rend une adresse nulle sous Snow, sans explication à ce jour.
- Le transport n'a été essayé que sur la carte DaynaPORT émulée ; MacIP sur LocalTalk ne l'a pas été.
- Sous System 7.5.3, Mamba passe par la compatibilité MacTCP d'Open Transport, essayée en émulation sur la SE/30. Elle signale un refus de connexion par un autre code que MacTCP, et un flux de 8 Ko de tampon y cesse de recevoir ; les 32 Ko de Mamba ne sont pas concernés ([NT-03](../notes/nt-03-system-7-network.md)).
- Sous System 6, MacTCP ne trouve la carte Ethernet que par EtherTalk Phase 2 et AppleTalk 58 : le driver de la carte seul ne suffit pas, constaté en émulation ([NT-04](../notes/nt-04-mactcp-ethernet-on-system-6.md)).
- AppleTalk 58.1.4 et EtherTalk Phase 2 2.5.6 de Network Software Installer 1.4.5 sont plus récents que ceux de System 7.0 à 7.5 ; AppleTalk est plus ancien à partir de 7.5.3, constaté dans les fichiers ([NT-05](../notes/nt-05-network-component-versions.md)).
- Sous 7.0.1, Mamba fonctionne avec l'AppleTalk du System comme avec ceux des deux Network Software Installer. Ces installeurs mettent AppleTalk à jour en retouchant, par leur propre code, les listes `ROv#` du System : l'installeur de Mamba leur laisse donc AppleTalk, constaté en émulation ([NT-06](../notes/nt-06-installing-the-network-stack.md)).
- Un System 6.0.8 neuf n'a que l'AppleTalk de phase 1 de la ROM. EtherTalk Phase 2 demande le LAP Manager, apparu avec AppleTalk 53, et Apple déclare AppleTalk 56 et 57 compatibles avec System 6.0.5 ; sous System 6, seul AppleTalk 58 a été essayé, constaté dans les sources ([NT-07](../notes/nt-07-appletalk-and-mactcp-versions.md)).
- Le driver DaynaPORT SCSI/Link 1.2.5f1, posé par le DaynaPORT Installer 7.7.2, provoque une address error au démarrage d'un 68000 quand EtherTalk est choisi ; la 1.2.2f0 que livre Mamba n'a pas ce défaut. L'installeur de Mamba laisse en place une 1.2.5f1 déjà installée, constaté dans les fichiers ([NT-08](../notes/nt-08-daynaport-driver-versions.md)).


## Notes

- [NT-01 · MacTCP sous Snow : DaynaPORT, configuration et premiers échanges](../notes/nt-01-mactcp-under-snow.md)
- [NT-02 · libsmb2 sur MacTCP : première session SMB](../notes/nt-02-libsmb2-on-mactcp.md)
- [NT-03 · Réseau sous System 7.0.1 et 7.5.3 sur la SE/30](../notes/nt-03-system-7-network.md)
- [NT-04 · Ce qu'il faut à MacTCP pour l'Ethernet sous System 6](../notes/nt-04-mactcp-ethernet-on-system-6.md)
- [NT-05 · Versions d'AppleTalk, d'EtherTalk Phase 2 et de Network livrées avec System 7](../notes/nt-05-network-component-versions.md)
- [NT-06 · Installer la pile réseau : Network Software Installer et l'installeur de Mamba](../notes/nt-06-installing-the-network-stack.md)
- [NT-07 · Historique des versions d'AppleTalk et de MacTCP](../notes/nt-07-appletalk-and-mactcp-versions.md)
- [NT-08 · Drivers DaynaPORT SCSI/Link 1.2.2f0 et 1.2.5f1](../notes/nt-08-daynaport-driver-versions.md)
- [MF-01 · Sous-dossiers et métadonnées Macintosh](../notes/mf-01-subfolders-and-metadata.md)
