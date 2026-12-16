# Notes

[English](../../en/notes/README.md)

Les notes consignent les études, les expériences et les mesures sur lesquelles reposent les pages de fonctionnement et la roadmap. Chaque note porte un code de sujet, `XX-NN`, précise le banc employé et le degré de certitude de ses résultats, et se termine par le journal de ses révisions. Une note peut être corrigée ou complétée ; chaque révision y est datée.

## ST · Études et décisions d'ensemble

Page : [Vue d'ensemble](../how-it-works/overview.md)

| Code | Note | Objet |
| --- | --- | --- |
| ST-01 | [Étude initiale des pistes](st-01-initial-study.md) | Sources, précédents, hypothèses et matrice de validation, avant le premier code |
| ST-02 | [Sonde de compilation de libsmb2](st-02-libsmb2-probe.md) | Taille, dépendances et alignement de libsmb2 ; choix de l'adapter plutôt que de la réécrire |
| ST-03 | [Passerelle SMB par commandes SCSI propriétaires](st-03-scsi-smb-gateway.md) | Toolbox et DaynaPORT de BlueSCSI, wifi_da ; carte qui porte le client SMB, risques et expérience décisive |

## BN · Banc d'essai et vérifications globales

Page : [Banc d'essai](../contributing/test-bench.md)

| Code | Note | Objet |
| --- | --- | --- |
| BN-01 | [Banc Snow et diagnostic MambaTest](bn-01-snow-bench-and-diagnostic.md) | Choix de l'émulateur, premier rapport de MambaTest |
| BN-02 | [Autres systèmes et SE/30](bn-02-other-systems-and-se30.md) | Matrice 6.0.8, 6.0.7, 7.0.1 sur Plus et SE/30 ; défaut révélé par la SE/30 |
| BN-03 | [Réorganisation du code en anglais](bn-03-english-reorganisation.md) | Nouvelle organisation des sources et vérification complète |
| BN-04 | [Comparaison avec AppleShare](bn-04-appleshare-comparison.md) | AppleShare et Mamba sur les mêmes fichiers sous Snow, interface tap, PRAM EtherTalk de la SE/30 ; essai sur matériel interrompu |
| BN-05 | [Passage à la branche principale de Snow](bn-05-snow-main-branch.md) | Défaut du 5380 de v1.6.0, portage de snow-runner, relais et écho asynchrone corrigés, banc complet rejoué |
| BN-06 | [LC 475 sous Mac OS 8.1](bn-06-lc475-mac-os-8-1.md) | Carte Ethernet PDS sous Open Transport, MambaTest et vrai Finder de 8.1, écart du HFS de 8.1 sur les positions négatives |

## FS · File Manager et volume en mémoire

Page : [Volume et File Manager](../how-it-works/file-manager.md)

| Code | Note | Objet |
| --- | --- | --- |
| FS-01 | [Observation de `ToExtFS` sous System 6](fs-01-toextfs-observation.md) | Ce que le File Manager transmet à un external file system, observé sous Snow |
| FS-02 | [Contrat d'un external file system d'après les sources](fs-02-external-file-system-contract.md) | Registres, résultats, drives, VCB et FCB d'après les sources ROM |
| FS-03 | [Blocage du montage par `NoMacDskErr`](fs-03-mount-hang-nomacdskerr.md) | Échec de la première approche, abandonnée au profit d'un drive propre |
| FS-04 | [Volume en mémoire servi en lecture seule (M1)](fs-04-ram-volume-read-only.md) | Premier volume Mamba monté et lu (M1) |
| FS-05 | [Arborescence et noms](fs-05-tree-and-names.md) | WDCB, chemins, noms MacRoman, signature du volume, Finder Info |
| FS-06 | [Écriture sur le volume en mémoire](fs-06-writing-on-ram-volume.md) | Contrat des opérations de modification, essais dans le vrai Finder |
| FS-07 | [Uninstall et coexistence avec AppleShare](fs-07-uninstall-and-appleshare.md) | Chaînage des hooks, désinstallation en tête ou sous un autre hook |
| FS-08 | [`HSetVol` et répertoire par défaut](fs-08-hsetvol-default-directory.md) | Répertoire par défaut posé par `SetupDef`, règles de HFS, contrôles de MambaTest |
| FS-09 | [Cas limites de `_Read` : compte, position, mode newline](fs-09-read-edge-cases.md) | Contrôles de la ROM à la charge d'un external file system, référence HFS sous System 6.0.8, contrôles de MambaTest |

## AS · Appels asynchrones

Page : [Appels asynchrones](../how-it-works/asynchronous-calls.md)

| Code | Note | Objet |
| --- | --- | --- |
| AS-01 | [Lecture asynchrone et CmdDone différé](as-01-asynchronous-read.md) | Attente d'une réponse sans bloquer le File Manager, à la manière d'AppleShare |
| AS-02 | [Essai déterministe de la remise en FSQueue](as-02-deterministic-async-test.md) | Les deux branches du réveil vérifiées séparément |

## DV · Driver .Mamba

Page : [Driver `.Mamba`](../how-it-works/driver.md)

| Code | Note | Objet |
| --- | --- | --- |
| DV-01 | [Icône et informations du volume, driver `.Mamba`](dv-01-volume-icon-and-driver.md) | Driver `.Mamba`, `Control` 21 et 22, ressource `sysz` |
| DV-02 | [Commande `smb` dans Clarice, version par `Status` 130](dv-02-smb-command-in-clarice.md) | Module CLX, `kMambaCsVersion`, présence et absence de Mamba |
| DV-03 | [Commandes `smb` de Clarice contre le serveur Samba du banc](dv-03-smb-commands-against-samba.md) | `discover`, `shares`, `mount`, `umount`, `trace`, `uninstall` sous Snow |
| DV-04 | [Informations de session et dernier transfert ; marge de `sysz`](dv-04-session-info-and-last-transfer.md) | `Status` 131, `Control` 133 et 134, débits de `smb info`, `sysz` porté à 392 Ko |

## CH · Chooser

Page : [Chooser](../how-it-works/chooser.md)

| Code | Note | Objet |
| --- | --- | --- |
| CH-01 | [Entrée du Chooser : contrat et expérience minimale](ch-01-chooser-device-package.md) | Fichier `RDEV`, `PACK` -4096, messages, construction avec Retro68 |
| CH-02 | [Connexion depuis le Chooser](ch-02-chooser-connection.md) | Serveurs enregistrés, dialogue, `Control` 129, place gardée pour MacTCP |
| CH-03 | [Partages d'un serveur et découverte des serveurs](ch-03-shares-and-discovery.md) | srvsvc sur `IPC$`, `TREE_CONNECT` dans la même session, « Forget » ; étude DNS, NBNS, mDNS |
| CH-04 | [Découverte des serveurs](ch-04-server-discovery.md) | Questions unicast mDNS et NetBIOS sur UDP MacTCP, deux tours, noms `.local`, `Control` 132 |
| CH-05 | [Premier essai sur matériel, découverte par broadcast et dialogue simplifié](ch-05-broadcast-discovery-and-dialog.md) | Plus et SE/30 réels, recherche par broadcast, dialogue sans champ de partage |
| CH-06 | [Extension et entrée du Chooser dans un seul fichier](ch-06-single-file.md) | Fichier `RDEV` unique mesuré contre deux fichiers : même mémoire, même fonctionnement |
| CH-07 | [Connexion en invité](ch-07-guest-login.md) | Choix « Guest » du dialogue, session invitée non signée (patch 0006), essai contre Samba |

## FN · Finder

Page : [Finder](../how-it-works/finder.md)

| Code | Note | Objet |
| --- | --- | --- |
| FN-01 | [Le volume dans le vrai Finder](fn-01-real-finder.md) | Fichier Desktop, énumération par le Finder, lecture par TeachText |
| FN-02 | [Démontage depuis le Finder : `Eject` avant `UnmountVol`](fn-02-eject-before-unmountvol.md) | `Eject` avant `UnmountVol` |
| FN-03 | [Performances de l'ouverture d'un dossier](fn-03-folder-opening-performance.md) | AAPL `readdirattr`, positions d'icônes |
| FN-04 | [Types de documents et application lancée depuis le partage](fn-04-document-types-and-applications.md) | TeachText et MacPaint, Standard File, `HSetVol`, sur Plus et SE/30 |
| FN-05 | [Vue en liste par nom](fn-05-list-view-by-name.md) | Valeurs de `frView`, positions conservées, temps d'ouverture |
| FN-06 | [Copies non verrouillées](fn-06-copies-not-locked.md) | Bit de verrou des fichiers retiré, copies du Finder déverrouillées |
| FN-07 | [Icône en couleur du volume sous System 7](fn-07-volume-colour-icon.md) | Fichier « Icon\r », `kHasCustomIcon`, « Other… » et icône du Chooser ; couleur vue sur le LC émulé |

## SM · Volume SMB

Page : [Volume SMB](../how-it-works/smb-volume.md)

| Code | Note | Objet |
| --- | --- | --- |
| SM-01 | [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md) | Décision : client résident, servi dans le hook |
| SM-02 | [Client SMB résident](sm-02-resident-client.md) | libsmb2 dans l'extension, pile privée |
| SM-03 | [Volume SMB](sm-03-smb-volume.md) | Volume monté et lu par SMB, ouvert dans le Finder |
| SM-04 | [Listage par morceaux et lecture anticipée](sm-04-chunked-listing-and-read-ahead.md) | Mémoire du listage, nombre de requêtes |
| SM-05 | [Éviction dans la table des nœuds](sm-05-node-eviction.md) | Table bornée, identifiants stables |
| SM-06 | [Déconnexion, libération du bloc de libsmb2 et perte réseau](sm-06-disconnection-and-network-loss.md) | Libération du bloc, comportement après une coupure |
| SM-07 | [Découverte des serveurs par NBNS](sm-07-nbns-discovery-proposal.md) | Proposition pour le jalon M7 |
| SM-08 | [Noms Macintosh des fichiers du serveur](sm-08-mac-names.md) | NFD, `:`, noms longs, caractères absents de MacRoman, collisions |
| SM-09 | [Partage de fichiers de macOS](sm-09-macos-file-sharing.md) | Hachage NT, signature, horodatage NTLMv2 (patch 0003), droits, caractères SFM |
| SM-10 | [Refus de connexion intermittent sur le Plus](sm-10-intermittent-connection-refusal.md) | NAT de Snow, port local réutilisé par MacTCP, NTLMv2 vérifié sur l'hôte |
| SM-11 | [Débit de lecture](sm-11-read-throughput.md) | Écart avec Fetch sur matériel, capture des READ, lecture anticipée de 32 Ko et READ envoyés ensemble |
| SM-12 | [Dossiers refusés par le serveur](sm-12-denied-folders.md) | Dossiers que le compte ne peut pas lister, alerte d'accès du Finder, ACL du partage de macOS |
| SM-13 | [Réponses non vérifiées, au choix de l'utilisateur](sm-13-unchecked-replies.md) | Case du Chooser, patch 0005, ce que la vérification protège |
| SM-14 | [Passage à libsmb2 7](sm-14-libsmb2-7.md) | Révisions `6923153` et `42ae6b4`, patches vérifiés, trois repris en amont, source d'aléa, tailles, bancs réseau |

## MF · Fichiers Macintosh

Page : [Fichiers Macintosh](../how-it-works/macintosh-files.md)

| Code | Note | Objet |
| --- | --- | --- |
| MF-01 | [Sous-dossiers et métadonnées Macintosh](mf-01-subfolders-and-metadata.md) | WDCB, Finder Info et resource forks lus sur Samba |
| MF-02 | [Table d'extensions](mf-02-extension-table.md) | Type et creator d'après l'extension, règle de Basilisk II |
| MF-03 | [Flux sans AAPL et repli AppleDouble](mf-03-streams-without-aapl-and-appledouble.md) | Partages à flux nommés sans AAPL et sans flux nommés ; fichiers `._nom` |

## NT · Transport

Page : [Transport](../how-it-works/transport.md)

| Code | Note | Objet |
| --- | --- | --- |
| NT-01 | [MacTCP sous Snow : DaynaPORT, configuration et premiers échanges](nt-01-mactcp-under-snow.md) | DaynaPORT, configuration du réseau, transport asynchrone |
| NT-02 | [libsmb2 sur MacTCP : première session SMB](nt-02-libsmb2-on-mactcp.md) | Première session SMB depuis le Macintosh émulé |
| NT-03 | [Réseau sous System 7.0.1 et 7.5.3 sur la SE/30](nt-03-system-7-network.md) | Banc réseau sous MacTCP et Open Transport, images réseau de System 7 |
| NT-04 | [Ce qu'il faut à MacTCP pour l'Ethernet sous System 6](nt-04-mactcp-ethernet-on-system-6.md) | Driver DaynaPORT seul, AppleTalk 58 et EtherTalk Phase 2 |
| NT-05 | [Versions d'AppleTalk, d'EtherTalk Phase 2 et de Network livrées avec System 7](nt-05-network-component-versions.md) | Composants réseau de chaque System 7 et de Network Software Installer 1.4.5 |
| NT-06 | [Installer la pile réseau : Network Software Installer et l'installeur de Mamba](nt-06-installing-the-network-stack.md) | Effets de NSI 1.4.5 et 1.5.1, listes `ROv#`, installeur complet de Mamba sous 6.0.8 et 7.0.1 |
| NT-07 | [Historique des versions d'AppleTalk et de MacTCP](nt-07-appletalk-and-mactcp-versions.md) | Phase 1 et phase 2, versions d'AppleTalk par produit, AppleTalk sous System 6, versions de MacTCP |
| NT-08 | [Drivers DaynaPORT SCSI/Link 1.2.2f0 et 1.2.5f1](nt-08-daynaport-driver-versions.md) | Address error de la 1.2.5f1 au démarrage d'un 68000, ajouts pour PowerBook et Power Macintosh, conséquence pour l'installeur |

## MM · Mémoire

Page : [Mémoire](../how-it-works/memory.md)

| Code | Note | Objet |
| --- | --- | --- |
| MM-01 | [Bloc de libsmb2](mm-01-libsmb2-block.md) | Allocateur sur un bloc fixe |
| MM-02 | [Mémoire sur un Plus de 4 Mo](mm-02-memory-on-4mb-plus.md) | Coût de Mamba pour les applications |
| MM-03 | [Profil de production](mm-03-production-profile.md) | Profil de production : volume en mémoire retiré, pile et bloc ajustés aux mesures |
| MM-04 | [libsmb2 sans le texte de ses messages d'erreur](mm-04-libsmb2-error-strings.md) | Coût par composant, 50 Ko de code et de données en moins, `sysz` de 392 à 344 Ko, marge mesurée |
