# MacTCP sous Snow : DaynaPORT, configuration et premiers échanges

État au 17 octobre 2026, en émulation (Snow v1.5.0, Mac Plus, System 6.0.8). Rien n'a été essayé sur matériel.

## Images et installation

Tout reste hors Git, dans `build/snow/reseau/` ; les étapes se reconstruisent ainsi.

1. **Image de 20 Mo.** `boot608.hda` (2 Mo) n'a pas la place de MacTCP. [scripts/agrandir-image.py](../../scripts/agrandir-image.py) produit `system608-20m.hda` : volume HFS neuf, blocs de boot et System Folder de l'original, carte de partitions et driver de l'original.
2. **MacTCP 2.0.6**, pris dans `build/snow/applications/MacTCP-2-0.6.dsk` (fourni par l'utilisateur), est copié dans le System Folder, ainsi que l'archive **DaynaPORT 7.5.3** (`daynaport-installer-753.hqx`, wiki de PiSCSI, SHA-256 `aa574ab8…`) à la racine : `installation.hda`.
3. **Extraction** de l'archive dans l'émulateur (StuffIt Installer Maker, compatible System 6) : dossier « DaynaPORT 7.5.3 folder », avec un Apple Installer 3.4 et son « DaynaPORT Script ».
4. **Installation.** L'Installer 3.4 refuse d'installer sur son propre disque : le dossier est recopié sur un second disque SCSI (`dayna.hda`, ID 1). La carte Ethernet émulée est sur l'ID 3, comme le recommande la documentation de Snow. L'Installer détecte la carte et propose **DaynaPORT SCSI/Link 1.2.2** et AppleTalk 58 sur « System 6.0.8 » ; installation réussie (`etape2.hda`).
   Ajouts constatés : fichiers AppleTalk, Network et EtherTalk Phase 2 ; dans System, `DRVR` 62 `.ENET0` (le driver SCSI/Link), `DRVR` 127 `.ENET` (« Ethernet Shell » d'Apple), `INIT` 18 (chargeur d'AppleTalk 58), ressources `atlk`, `ltlk` et `iopc`. Liste obtenue par [scripts/ressources.py](../../scripts/ressources.py).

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

La toolchain ne fournit pas `MacTCP.h`. [src/mactcp/MambaTCP.h](../../src/mactcp/MambaTCP.h) déclare les `csCode` et les décalages utilisés ; le bloc est lu et écrit octet par octet.
- **Validés par l'essai** : `ipctlGetAddr`, `TCPCreate`, `TCPActiveOpen`, `TCPSend` (WDS), `TCPRcv`, `TCPClose` et `TCPRelease`.
- **Correction constatée** : les contrôles IP n'ont pas de champ de flux, et leurs paramètres commencent à 28, non à 32.
- **Recoupement** avec les en-têtes d'Apple du kit MacTCP, `TCPPB.h` et `MacTCPCommonTypes.h` (« © 1984-1993 Apple Computer, all rights reserved »). Ils ne sont ni dans THINK C 5.0.2, ni dans MPW 2.0.2 (1987, antérieur à MacTCP) de l'image MacPack, mais dans les sources de Cloud 7 0.5.4 (`:Utilities:Network:Cloud 7 0.5.4:DRVR:`), à côté de `DNR.c` et `AddressXlation.h` ; extraits hors Git dans `build/snow/macpack/entetes/`.
  - Les `csCode` TCP, les décalages de `TCPCreatePB`, `TCPOpenPB`, `TCPSendPB`, `TCPReceivePB` et `TCPClosePB` en alignement `mac68k`, et les codes d'erreur utilisés sont identiques à ceux de `MambaTCP.h`.
  - Leur licence interdit la redistribution : ils restent une référence de lecture, comme SuperMario.

## Échanges constatés

[MambaTest](../../src/mambatest/MambaTest.c) lit `« adresse port_écho [port_smb] »` dans le fichier « Mamba Reseau » du System Folder, déposé par `MAMBA_HOTE` dans [scripts/banc-snow.sh](../../scripts/banc-snow.sh). MacTCP traite `127.0.0.1` comme son propre bouclage : le Mac émulé vise donc l'adresse réelle de l'hôte, que le NAT de Snow ouvre côté hôte.

- **Écho TCP** ([scripts/echo-tcp.py](../../scripts/echo-tcp.py)) : connexion à `192.168.1.175:7777`, 23 octets envoyés et rendus à l'identique, fermeture et libération sans erreur.
- **SMB2 NEGOTIATE** vers le Samba témoin (`experiments/libsmb2/run.sh samba-start`, publié sur `127.0.0.1:1445`).
  - Le Samba est joint à travers [scripts/relais-tcp.py](../../scripts/relais-tcp.py), qui écoute sur l'adresse de l'hôte et n'est actif que le temps de l'essai.
  - Requête écrite à la main (MS-SMB2 2.2.3), dialectes 2.0.2 et 2.1 : 108 octets envoyés.
  - Réponse de 206 octets : `FE 'SMB'`, statut 0, **dialecte 2.1**, signature possible mais non exigée.

Commande de l'essai complet, avec le serveur d'écho et le relais lancés à part :

```bash
MAMBA_HOTE="192.168.1.175 7777 1446" MAMBA_SYSTEM=build/snow/reseau/etape5.hda MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/banc-snow.sh build/retro68/MambaTest.bin --ethernet 3 --pram $PWD/build/snow/reseau/pram-essai.bin
```

Résultat : **54 contrôles sur 54** (les 51 du volume, plus l'adresse IP, l'écho et le NEGOTIATE).

## Limites

- Appels MacTCP synchrones, délais bornés (10 à 15 s) ; rien d'asynchrone, ni d'annulation, ni de reprise après coupure.
- `EGetInfo` sur `.ENET0` rend une adresse Ethernet nulle, alors que la carte émulée en a une ; non expliqué.
- Réglages MacTCP saisis à la main dans le tableau de bord ; PRAM modifiée à l'octet.
- Ni SE/30, ni System 6.0.7, ni 7.0.1 pour le réseau ; aucun MacIP.
