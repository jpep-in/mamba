# ST-03 · Passerelle SMB par commandes SCSI propriétaires

[English](../../en/notes/st-03-scsi-smb-gateway.md)

Étude. Statut : sources de BlueSCSI et de wifi_da lues ; architecture proposée, rien de compilé ni d'exécuté.

## Problème

Sur un Macintosh Plus, le réseau de Mamba passe déjà par le bus SCSI : MacTCP parle à une carte DaynaPORT, émulée par Snow ou par un BlueSCSI ([Transport](../how-it-works/transport.md)). Le 68000 porte alors la pile TCP, le pilote DaynaPORT, l'authentification NTLMv2 et le client SMB2/3, dans la mémoire résidente mesurée par [MM-02](mm-02-memory-on-4mb-plus.md). La signature et le chiffrement SMB3 restent hors de portée d'un 68000 à 8 MHz.

Question étudiée : une carte SCSI dotée de son propre processeur peut-elle prendre à sa charge toute la couche réseau jusqu'à SMB, le Macintosh ne gardant que le système de fichiers externe et un dialogue en commandes SCSI propriétaires ?

## Sources lues

**BlueSCSI v2**, dépôt `BlueSCSI/BlueSCSI-v2`, branche `main` au commit `5e64e3b`, le 18 octobre 2026 : `src/BlueSCSI_Toolbox.cpp`, `src/BlueSCSI_Toolbox.h`, `lib/SCSI2SD/src/firmware/network.c` et `network.h`. Le BlueSCSI v2 repose sur un microcontrôleur RP2040, ou sur un Pico W pour la variante Wi-Fi, sans système d'exploitation.

- **Toolbox.** Opcodes `0xD0` à `0xDA`, traités par la cible disque : liste (`0xD0`) et compte (`0xD2`) des fichiers d'un répertoire de la carte SD, `/shared` par défaut ; lecture d'un fichier par blocs de 4 Ko (`0xD1`), désigné par son index dans la liste ; écriture en trois temps (`0xD3` ouverture, `0xD4` données, `0xD5` fermeture) ; changement d'image CD (`0xD7`, `0xD8`, `0xDA`) ; `0xD9` regroupe des sous-commandes, dont `GET_CAPABILITIES`, qui rend une version d'API (0) et des drapeaux de capacités. Une entrée de liste fait 40 octets, nom limité à 32 caractères, 100 fichiers au plus, un seul niveau de répertoire. Le décalage d'écriture de `0xD4` est appliqué par `seekCur`, donc relatif à la position courante. Le protocole ne contient aucune commande réseau.
- **DaynaPORT émulé.** La cible réseau répond à INQUIRY comme une carte Dayna et accepte les commandes du pilote DaynaPORT : `0x08` lecture de paquets, `0x0A` écriture, `0x09` adresse MAC, `0x0C`, `0x0D` et `0x0E` pour le mode et le filtre. Dans `0x08`, `cdb[5]` distingue le mode polled (`0x80`, un seul paquet, ancien SCSI Manager ou mémoire virtuelle présente) du mode blind (`0xC0`, plusieurs paquets). Taille maximale d'un paquet : 1 520 octets, 1 524 avec l'en-tête SCSI ; file de 20 paquets.
- **Commandes Wi-Fi.** Opcode `0x1C` sur la cible DaynaPORT, sous-commande dans `cdb[1]` : `SCAN` (1), `COMPLETE` (2), `SCAN_RESULTS` (3), `INFO` (4), `JOIN` (5). La liste des réseaux compte 10 entrées au plus.

**wifi_da**, desk accessory de joshua stein, `amendhub.com/jcs/wifi_da`, fichier `scsi.c` lu le 18 octobre 2026 (version non relevée). La DA parcourt les ID 0 à 7 par INQUIRY (`0x12`) et retient la cible dont le fabricant commence par `Dayna` et qui répond à `INFO`. Elle emploie l'ancien SCSI Manager, disponible sous System 6 : `SCSIGet`, `SCSISelect`, `SCSICmd`, `SCSIRead` avec une TIB, `SCSIComplete` avec un délai de 300 ticks. Une recherche de réseaux suit un schéma en trois temps : `SCAN` lance l'opération, `COMPLETE` est interrogé jusqu'à ce qu'il rende 1, `SCAN_RESULTS` lit le résultat dans un tampon de 2 048 octets.

Enseignements :

1. Une cible SCSI peut mêler commandes standard et commandes propriétaires ; INQUIRY suffit à l'identifier.
2. La cible ne peut pas avertir le Macintosh. Une opération longue se découpe en lancement, interrogation et lecture du résultat, chaque transaction restant courte.
3. Le choix entre polled et blind dépend du contexte du Macintosh et doit figurer dans le protocole.

Non vérifié : PiSCSI, qui fait tourner Linux sur un Raspberry Pi, comporterait un « host bridge » offrant déjà au X68000 un système de fichiers distant par SCSI. Ce souvenir n'a pas été contrôlé dans ses sources.

## Architecture proposée

**Côté Macintosh.** On garde la couche File Manager de Mamba : hook du système de fichiers externe, remise en FSQueue décrite dans [Appels asynchrones](../how-it-works/asynchronous-calls.md), table des nœuds, noms Macintosh. La couche inférieure (libsmb2, transport MacTCP, NTLM) est remplacée par un client de commandes SCSI propriétaires.

**Côté carte.** De préférence un PiSCSI sous Linux, auquel on ajoute un type de périphérique. La carte ouvre la session SMB avec un client complet (module `cifs` du noyau ou libsmb2), conserve l'identifiant du compte, et sert des objets de niveau Macintosh : catalogue par identifiant de nœud stable, Finder Info, data fork et resource fork. La lecture par AAPL, par flux nommés ou par AppleDouble ([MF-03](mf-03-streams-without-aapl-and-appledouble.md)) se fait alors sur la carte. Un BlueSCSI v2 conviendrait moins : un client SMB2/3 dans la mémoire d'un RP2040 reste à démontrer.

**Protocole.**

- Identification par INQUIRY, avec un fabricant et un produit propres, puis une commande de capacités qui rend la version du protocole.
- Un seul opcode propriétaire, avec une sous-commande, en dehors de `0xD0`–`0xDA` (Toolbox) et de `0x1C` (Wi-Fi) si le firmware de BlueSCSI doit les accueillir un jour.
- Chaque requête suit le schéma de wifi_da : `SUBMIT` (données sortantes, avec un numéro de requête), `POLL` (en cours ou terminée, et longueur de la réponse), `FETCH` (données entrantes). L'attente du serveur SMB se passe sur la carte, entre deux transactions, et le bus reste libre.
- Le mode polled ou blind est porté par la CDB, comme pour `0x08` du DaynaPORT.
- Une écriture n'est confirmée au Macintosh qu'après la réponse du serveur SMB. Le numéro de requête permet de rejouer une commande perdue sans l'exécuter deux fois.

Ce transport s'ajouterait au chemin MacTCP sans le remplacer : une SE/30 munie d'une carte Ethernet n'en a pas besoin, et Mamba reste un client SMB natif là où le matériel le permet.

## Gains attendus

Ces gains sont supposés, non mesurés.

- Plus de pile TCP, de pilote DaynaPORT, de MD4 ni de HMAC-MD5 sur le 68000 ; mémoire résidente réduite.
- Signature et chiffrement SMB3, serveurs qui les imposent, découverte et reconnexion pris en charge par la carte.
- Moins d'octets par lecture sur le bus : ni en-têtes Ethernet, IP, TCP et SMB, ni sommes de contrôle calculées par le Macintosh.
- Aucun mot de passe en mémoire du Macintosh.

## Risques

1. **Contexte d'appel du SCSI Manager.** Mamba poursuit une requête asynchrone depuis une tâche VBL, donc au niveau d'interruption, et le hook peut être appelé depuis `CmdDone` dans ce même contexte. Il reste à établir, dans Inside Macintosh et par l'essai, si l'ancien SCSI Manager peut être appelé à ce niveau, et ce que rend `SCSIGet` quand le driver du disque de démarrage ou le pilote DaynaPORT occupe le bus. C'est la question qui décide de la faisabilité.
2. **Partage du bus.** Pendant chaque transaction, le disque de démarrage attend. La taille des transferts doit être bornée et l'attente du serveur rester hors du bus.
3. **Transferts blind sur le Plus.** Le contrôleur du Plus attend que la cible suive le rythme imposé. Une cible lente en mode blind peut perdre des données. Le mode doit être choisi par machine et vérifié.
4. **Intégrité.** Une carte qui redémarre au milieu d'une écriture ne doit jamais laisser le Macintosh croire que l'écriture a abouti. D'où la confirmation après réponse du serveur et les numéros de requête.
5. **Dépendance matérielle et périmètre.** Il faut une carte précise et un logiciel maintenu à côté de l'extension. Le protocole est à concevoir et à versionner.
6. **Banc.** Snow émule un DaynaPORT, mais pas une cible propriétaire. Il faudrait le modifier ou essayer sur du matériel.

À écarter : présenter le partage au Macintosh comme une image disque HFS servie par la carte. La carte et le Macintosh écriraient tous deux dans le même HFS, ce qui le corromprait.

## Expérience décisive

**E1, contexte d'appel (sous Snow).** Depuis le hook de Mamba, dans chacun de ses contextes (appel synchrone, appel asynchrone repris par la tâche VBL), envoyer INQUIRY à un ID SCSI libre pendant que le disque de démarrage lit. Relever le code rendu par `SCSIGet` et `SCSISelect`, et vérifier l'intégrité du disque après l'essai. Résultat attendu : un contexte où l'appel réussit sans perturber le disque, ou la preuve qu'il faut différer les transactions hors du niveau d'interruption.

**E2, débit (sur un Plus réel, System 6.0.8).** Cible minimale sous PiSCSI qui répond à une commande de lecture propriétaire par N octets, N de 512 octets à 32 Ko, en polled puis en blind. Comparer au débit de lecture de Mamba par DaynaPORT sur le même Plus.

Critère : E1 doit établir un contexte sûr, faute de quoi la piste est abandonnée. E2 décide ensuite si un second transport vaut sa maintenance.

## Révisions

| Date | Révision |
| --- | --- |
| 18 octobre 2026 | Rédaction. |
