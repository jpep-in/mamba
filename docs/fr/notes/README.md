# Notes datées

[English](../../en/notes/README.md)

Les notes consignent les études, les expériences et les mesures, dans l'ordre où elles ont été menées. Chacune précise sa date, le banc employé et le degré de certitude de ses résultats. Une note n'est pas modifiée après sa rédaction : un résultat ultérieur qui la complète ou la contredit fait l'objet d'une nouvelle note.

## 16 octobre 2026

| Note | Objet |
| --- | --- |
| [Étude initiale des pistes](2026-10-16-initial-study.md) | Sources, précédents, hypothèses et matrice de validation, avant le premier code |
| [Sonde de compilation de libsmb2](2026-10-16-libsmb2-probe.md) | Taille, dépendances et alignement de libsmb2 ; choix de l'adapter plutôt que de la réécrire |
| [Banc Snow et diagnostic MambaTest](2026-10-16-snow-bench-and-diagnostic.md) | Choix de l'émulateur, premier rapport de MambaTest |
| [Observation de `ToExtFS`](2026-10-16-toextfs-observation.md) | Ce que le File Manager transmet à un external file system, observé sous Snow |
| [Contrat d'un external file system](2026-10-16-external-file-system-contract.md) | Registres, résultats, drives, VCB et FCB d'après les sources ROM |
| [Blocage du montage par `NoMacDskErr`](2026-10-16-mount-hang-nomacdskerr.md) | Échec de la première approche, abandonnée au profit d'un drive propre |
| [Volume en mémoire servi en lecture seule](2026-10-16-ram-volume-read-only.md) | Premier volume Mamba monté et lu (M1) |
| [Le volume dans le vrai Finder](2026-10-16-real-finder.md) | Fichier Desktop, énumération par le Finder, lecture par TeachText |
| [Icône et informations du volume](2026-10-16-volume-icon-and-driver.md) | Driver `.Mamba`, `Control` 21 et 22, ressource `sysz` |
| [Lecture asynchrone et CmdDone différé](2026-10-16-asynchronous-read.md) | Attente d'une réponse sans bloquer le File Manager, à la manière d'AppleShare |
| [Uninstall et coexistence avec AppleShare](2026-10-16-uninstall-and-appleshare.md) | Chaînage des hooks, désinstallation en tête ou sous un autre hook |
| [Arborescence et noms](2026-10-16-tree-and-names.md) | WDCB, chemins, noms MacRoman, signature du volume, Finder Info |
| [Autres systèmes et SE/30](2026-10-16-other-systems-and-se30.md) | Matrice 6.0.8, 6.0.7, 7.0.1 sur Plus et SE/30 ; défaut révélé par la SE/30 |
| [Écriture sur le volume en mémoire](2026-10-16-writing-on-ram-volume.md) | Contrat des opérations de modification, essais dans le vrai Finder |

## 17 octobre 2026

| Note | Objet |
| --- | --- |
| [Essai déterministe de la remise en FSQueue](2026-10-17-deterministic-async-test.md) | Les deux branches du réveil vérifiées séparément |
| [Démontage depuis le Finder](2026-10-17-eject-before-unmountvol.md) | `Eject` avant `UnmountVol` |
| [MacTCP sous Snow](2026-10-17-mactcp-under-snow.md) | DaynaPORT, configuration du réseau, transport asynchrone |
| [libsmb2 sur MacTCP](2026-10-17-libsmb2-on-mactcp.md) | Première session SMB depuis le Macintosh émulé |
| [Où et quand faire tourner le client SMB](2026-10-17-smb-client-placement.md) | Décision : client résident, pompé dans le hook ; expériences E1 à E9 |
| [E1 : bloc de libsmb2](2026-10-17-e1-libsmb2-block.md) | Allocateur sur un bloc fixe |
| [E2 : client SMB résident](2026-10-17-e2-resident-client.md) | libsmb2 dans l'extension, pile privée |
| [E3 : volume SMB](2026-10-17-e3-smb-volume.md) | Volume monté et lu par SMB, ouvert dans le Finder |
| [E3 bis : listage par morceaux et lecture anticipée](2026-10-17-e3b-chunked-listing-and-read-ahead.md) | Mémoire du listage, nombre de requêtes |
| [E4 : sous-dossiers et métadonnées](2026-10-17-e4-subfolders-and-metadata.md) | WDCB, Finder Info et resource forks lus sur Samba |
| [E4 bis : table d'extensions](2026-10-17-e4b-extension-table.md) | Type et creator d'après l'extension, règle de Basilisk II |
| [E5 : ouverture d'un dossier](2026-10-17-e5-folder-opening-performance.md) | AAPL `readdirattr`, positions d'icônes |
| [E6 : éviction des nœuds](2026-10-17-e6-node-eviction.md) | Table bornée, identifiants stables |
| [E7 : déconnexion et perte réseau](2026-10-17-e7-disconnection-and-network-loss.md) | Libération du bloc, comportement après une coupure |
| [E8 : mémoire sur un Plus de 4 Mo](2026-10-17-e8-memory-on-4mb-plus.md) | Coût de Mamba pour les applications |
| [E9 : profil de production](2026-10-17-e9-production-profile.md) | Extension réduite à 360 Ko de `sysz` |
| [Découverte des serveurs par NBNS](2026-10-17-nbns-discovery-proposal.md) | Proposition pour le jalon M7 |

## 18 octobre 2026

| Note | Objet |
| --- | --- |
| [Réorganisation du code en anglais](2026-10-18-english-reorganisation.md) | Nouvelle organisation des sources et vérification complète |
