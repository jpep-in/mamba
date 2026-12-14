# NT-01 · MacTCP sous Snow : DaynaPORT, configuration et premiers échanges

[English](../../en/notes/nt-01-mactcp-under-snow.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8. Statut : exécuté en émulation ; rien n'a été essayé sur matériel.

## Images et installation

Tout reste hors Git, dans `build/snow/reseau/` ; les étapes se reconstruisent ainsi.

1. **Image de 20 Mo.** `boot608.hda` (2 Mo) n'a pas la place de MacTCP. [scripts/grow-image.py](../../../scripts/grow-image.py) produit `system608-20m.hda` : volume HFS neuf, blocs de boot et System Folder de l'original, carte de partitions et driver de l'original.
2. **MacTCP 2.0.6**, pris dans `build/snow/applications/MacTCP-2-0.6.dsk` (fourni par l'utilisateur), est copié dans le System Folder, ainsi que l'archive **DaynaPORT 7.5.3** (`daynaport-installer-753.hqx`, wiki de PiSCSI, SHA-256 `aa574ab8…`) à la racine : `installation.hda`.
3. **Extraction** de l'archive dans l'émulateur (StuffIt Installer Maker, compatible System 6) : dossier « DaynaPORT 7.5.3 folder », avec un Apple Installer 3.4 et son « DaynaPORT Script ».
4. **Installation.** L'Installer 3.4 refuse d'installer sur son propre disque : le dossier est recopié sur un second disque SCSI (`dayna.hda`, ID 1). La carte Ethernet émulée est sur l'ID 3, comme le recommande la documentation de Snow. L'Installer détecte la carte et propose **DaynaPORT SCSI/Link 1.2.2** et AppleTalk 58 sur « System 6.0.8 » ; installation réussie (`etape2.hda`).
   Ajouts constatés : fichiers AppleTalk, Network et EtherTalk Phase 2 ; dans System, `DRVR` 62 `.ENET0` (le driver SCSI/Link), `DRVR` 127 `.ENET` (« Ethernet Shell » d'Apple), `INIT` 18 (chargeur d'AppleTalk 58), ressources `atlk`, `ltlk` et `iopc`. Liste obtenue par [scripts/list-resources.py](../../../scripts/list-resources.py).

## Ce qui empêchait le réseau

- **AppleTalk sur LocalTalk.** INIT 18 charge le gestionnaire `lmgr` d'AppleTalk, qui ouvre le lien choisi dans la PRAM étendue ; par défaut LocalTalk, qui ne se charge pas sous Snow. Le tableau de bord Network, seul moyen ordinaire d'en changer, refuse alors de s'ouvrir (« AppleTalk did not load at startup »).
- **Remède : PRAM.** Le LAP Manager rend le lien courant avec l'ID de la ressource `atlk` dans l'octet de poids faible et le slot dans l'octet fort ; EtherTalk Phase 2 vaut 10 ([exemple d'Apple](https://developer.apple.com/library/archive/samplecode/Get_LAP_Connection/Listings/GetCurrentLapConnection_c.html)). Écrire `00 00 00 0A` en `$E0`–`$E3` suffit.
  - **Constaté** : le driver s'abonne au multicast AppleTalk 09:00:07:FF:FF:FF, et MacTCP ne rend plus `memFullErr` à l'ouverture.
  - **Hypothèse** : le format exact de ces octets n'est pas documenté dans les sources consultées.
- **PRAM conservée.** snow-runner l'enregistre désormais dans un fichier (`--pram`, `persist_pram` de `snow_core`).
- **`.ENET`.** Le DRVR 127 ne peut pas être installé à son numéro : la table des unités n'a que 96 entrées sous 6.0.8 sur Plus, d'où `badUnitErr`. MacTCP fonctionne sans lui, par `.ENET0`. Une copie du System où `.ENET` était renuméroté en 63 donnait `openErr` (le shell ne trouve pas de carte en slot) ; cette retouche n'est pas retenue.
- **MacTCP**, réglé dans son tableau de bord :
  - « Ethernet Built-In », obtention « Manually », classe A, adresse `10.0.0.2`, passerelle `10.0.0.1` (NAT de Snow) ;
  - en mode « Server », le RARP de Snow donne bien `10.0.0.2` et le masque, mais pas de passerelle : la connexion vers l'hôte échouait alors (`openFailed`).

## Interface MacTCP de Mamba

La toolchain ne fournit pas `MacTCP.h`. [src/net/mactcp_defs.h](../../../src/net/mactcp_defs.h) déclare les `csCode` et les décalages utilisés ; le bloc est lu et écrit octet par octet.
- **Validés par l'essai** : `ipctlGetAddr`, `TCPCreate`, `TCPActiveOpen`, `TCPSend` (WDS), `TCPRcv`, `TCPClose` et `TCPRelease`.
- **Correction constatée** : les contrôles IP n'ont pas de champ de flux, et leurs paramètres commencent à 28, non à 32.
- **Recoupement** avec les en-têtes d'Apple du kit MacTCP, `TCPPB.h` et `MacTCPCommonTypes.h` (« © 1984-1993 Apple Computer, all rights reserved »). Ils ne sont ni dans THINK C 5.0.2, ni dans MPW 2.0.2 (1987, antérieur à MacTCP) de l'image MacPack, mais dans les sources de Cloud 7 0.5.4 (`:Utilities:Network:Cloud 7 0.5.4:DRVR:`), à côté de `DNR.c` et `AddressXlation.h` ; extraits hors Git dans `build/snow/macpack/entetes/`.
  - Les `csCode` TCP, les décalages de `TCPCreatePB`, `TCPOpenPB`, `TCPSendPB`, `TCPReceivePB` et `TCPClosePB` en alignement `mac68k`, et les codes d'erreur utilisés sont identiques à ceux de `mactcp_defs.h`.
  - Leur licence interdit la redistribution : ils restent une référence de lecture, comme SuperMario.

## Échanges constatés

[MambaTest](../../../src/test_app) lit `« adresse port_écho [port_smb] »` dans le fichier « Mamba Host » du System Folder, déposé par `MAMBA_HOST` dans [scripts/snow-bench.sh](../../../scripts/snow-bench.sh). MacTCP traite `127.0.0.1` comme son propre bouclage : le Mac émulé vise donc l'adresse réelle de l'hôte, que le NAT de Snow ouvre côté hôte.

- **Écho TCP** ([scripts/tcp-echo.py](../../../scripts/tcp-echo.py)) : connexion à `192.168.1.175:7777`, 23 octets envoyés et rendus à l'identique, fermeture et libération sans erreur.
- **SMB2 NEGOTIATE** vers le Samba témoin (`scripts/samba.sh start`, publié sur `127.0.0.1:1445`).
  - Le Samba est joint à travers [scripts/tcp-relay.py](../../../scripts/tcp-relay.py), qui écoute sur l'adresse de l'hôte et n'est actif que le temps de l'essai.
  - Requête écrite à la main (MS-SMB2 2.2.3), dialectes 2.0.2 et 2.1 : 108 octets envoyés.
  - Réponse de 206 octets : `FE 'SMB'`, statut 0, **dialecte 2.1**, signature possible mais non exigée.

Commande de l'essai complet, avec le serveur d'écho et le relais lancés à part :

```bash
MAMBA_HOST="192.168.1.175 7777 1446" MAMBA_SYSTEM=build/snow/reseau/etape5.hda MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/snow-bench.sh build/retro68/MambaTest.bin --ethernet 3 --pram $PWD/build/snow/reseau/pram-essai.bin
```

Résultat : **54 contrôles sur 54** (les 51 du volume, plus l'adresse IP, l'écho et le NEGOTIATE).

## Transport asynchrone et banc automatique

**Transport** ([src/net/tcp_stream.c](../../../src/net/tcp_stream.c)) :
- les appels passent par `PBControlAsync` ;
- MacTCP appelle la routine de fin comme une fonction C, avec le bloc en paramètre sur la pile (`TCPIOCompletionProc`, `kCStackBased` dans `TCPPB.h`), et non dans A0 comme le Device Manager. La routine ne touche qu'à l'opération (`MambaNetOp`, depuis renommée `TcpCall`), dont le bloc est le premier champ, sans dépendance à A5 ;
- chaque attente est bornée par `TickCount`. Passé notre délai, `TCPAbort` termine la connexion, donc l'appel en cours, dont on attend la fin avant de rendre le tampon ;
- **constaté** : en erreur, MacTCP laisse `rcvBuffLen` à la valeur demandée. Une réception en erreur ne compte donc aucun octet.

**Banc** ([scripts/network-bench.sh](../../../scripts/network-bench.sh)) :
- démarre les serveurs de [scripts/test-servers.py](../../../scripts/test-servers.py), un comportement par port : écho, écho fragmenté par 3 octets, muet, coupure, refus ;
- démarre le Samba témoin et le relais, lance MambaTest, puis arrête serveurs et relais quoi qu'il arrive ;
- `MAMBA_MACHINE=SE30` choisit la SE/30.

Image `system608-reseau.hda` : l'image installée (`etape2.hda`, fichier System d'origine) plus le MacTCP configuré ; PRAM `pram-reseau.bin` (EtherTalk en `$E0`–`$E3`).

**Constaté le 17 octobre 2026, Plus et SE/30 (System 6.0.8) : 58 contrôles sur 58.**

| Essai | Plus | SE/30 |
| --- | --- | --- |
| Écho, réception asynchrone | 23 octets, 13 025 tours de MambaTest pendant l'attente | 23 octets, 55 921 tours |
| Écho fragmenté | réassemblé en 4 `TCPRcv` | idem |
| Hôte muet, délai de 3 s | `commandTimeout` après 180 ticks, abandon, flux libéré | idem |
| Coupure par le serveur | `connectionClosing` (-23005), 0 octet, flux libéré | idem |
| Connexion refusée | `openFailed` en 1 à 12 ticks, aucun flux restant | `openFailed` en 1 tick |
| SMB2 NEGOTIATE | dialecte 2.1, statut 0 | idem |

Ces tours ont été comptés sous Snow v1.5.0. Le NAT de la branche principale de Snow renvoie l'écho pendant l'envoi synchrone, et le compte tombe à zéro : le contrôle vérifie désormais que la réception est encore en cours quand `TCPRcv` rend la main ([BN-05](bn-05-snow-main-branch.md)).

## Limites

- Attente active bornée dans l'application de test ; dans l'extension, la fin d'un appel devra relancer le suivant (CmdDone différé), sans boucle.
- Aucune reprise de connexion après coupure ; aucune notification (`notifyProc`) exploitée.
- `EGetInfo` sur `.ENET0` rend une adresse Ethernet nulle, alors que la carte émulée en a une ; non expliqué.
- Réglages MacTCP saisis à la main dans le tableau de bord ; PRAM modifiée à l'octet.
- Réseau essayé sur Plus et SE/30 sous 6.0.8 seulement ; ni 6.0.7, ni 7.0.1, ni MacIP.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code NT-01 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
| 14 décembre 2026 | Contrôle de l'écho asynchrone changé avec la branche principale de Snow ([BN-05](bn-05-snow-main-branch.md)). |
