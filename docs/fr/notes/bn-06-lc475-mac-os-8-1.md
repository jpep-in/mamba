# BN-06 · LC 475 sous Mac OS 8.1

[English](../../en/notes/bn-06-lc475-mac-os-8-1.md)

Banc : Snow, révision `85608d8` de la branche principale ; Macintosh LC 475 de 36 Mo, carte Apple Ethernet LC Twisted-Pair dans le slot PDS ; Mac OS 8.1 avec Open Transport ; Samba 4.19 témoin. Révision `d6e64f9` plus les changements de snow-runner et de `network-bench.sh` décrits ci-dessous ; le code de Mamba est celui de `d6e64f9`, profil de diagnostic (`MambaTrace.bin`). Statut : exécuté en émulation le 14 décembre 2026 ; rien n'a été essayé sur matériel.

## Objet

Les essais précédents s'arrêtaient à System 7.5.3 ([NT-03](nt-03-system-7-network.md)). Cette note établit que Mamba se charge, monte un partage SMB et se lit sous Mac OS 8.1, sur un Macintosh à 68040, et que le Finder de 8.1 montre le volume.

## Machine et image

Snow émule le LC 475 avec la ROM `FF7439EE` (LC 475, 575, Quadra 605, Performa 475 à 578), à 25 MHz. Le slot PDS reçoit l'Apple Ethernet LC Twisted-Pair Card : sa ROM de déclaration, sans driver, est construite par Snow, et Open Transport fournit le driver Ethernet. La carte DaynaPORT des autres bancs n'est pas employée.

L'image de départ est un volume HFS nu de 100 Mo, « Mac OS 8.1 HD.dsk », tirée d'Infinite Mac et conservée hors du dépôt. Elle n'est jamais modifiée. Préparation de la copie de travail :

1. `python3 -I scripts/partition-image.py "/Applications/Mini vMac/boot608.hda" "Mac OS 8.1 HD.dsk" build/snow/systemes/macos81.hda` ajoute la carte de partitions et le driver SCSI que demande Snow.
2. Démarrage sous snow-runner avec `--pds-ethernet`, puis réglage du tableau de bord TCP/IP dans l'émulateur :

   | Champ | Valeur |
   | --- | --- |
   | Connect via | Ethernet |
   | Configure | Manually |
   | IP Address | `10.0.0.2` |
   | Subnet mask | `255.255.255.0` |
   | Router address | `10.0.0.1` |

   Le NAT de Snow n'offre pas de serveur DHCP. Le tableau de bord AppleTalk propose aussi « Ethernet » ; il reste sur « Printer Port ».
3. L'image et sa PRAM sont conservées sous `build/snow/reseau/lc475-81-ot.hda` et `pram-lc475-81.bin`.
4. L'alias de Stickies est retiré de « Startup Items », dans cette copie et dans la copie de base du banc (`build/snow/base/lc475-81-ot-mamba.img`) : ses notes d'accueil couvraient le bureau.

## Changements du banc

- snow-runner : option `--pds-ethernet`, qui place l'Apple Ethernet LC Twisted-Pair Card en NAT dans le slot PDS d'un LC, LC II, LC III ou LC 475. `cycles_per_ms` donne 25 MHz au LC III, au LC 475 et au Quadra 700, et 33,3 MHz au Quadra 800 ; auparavant ces modèles prenaient la cadence du Plus, et les instants de `--click`, `--keys` et `--screenshot-at` tombaient trois fois trop tôt.
- `network-bench.sh` : `MAMBA_MACHINE=LC475` choisit la ROM du LC 475 et la carte PDS.

## Essai avec MambaTest

    MAMBA_MACHINE=LC475 MAMBA_NETWORK_IMAGE=build/snow/reseau/lc475-81-ot.hda \
      MAMBA_NETWORK_PRAM=build/snow/reseau/pram-lc475-81.bin scripts/network-bench.sh

Code de sortie 0 ; MambaTest atteint son marqueur de fin en 37 s de temps réel.

| Partie | Résultat |
| --- | --- |
| Résumé | 205 contrôles, 3 échecs, tous sur le disque de démarrage HFS |
| TCP | `.IPP` ouvert par Open Transport, adresse locale `10.0.0.2` ; écho, fragments, hôte muet, fermeture par le serveur et refus conformes |
| Débit TCP brut | 64 Ko en 10 à 11 ticks, 357 à 393 Ko/s |
| SMB | dialecte 2.1, partage `temoin` ; `temoin-64k.txt` lu en 28 ticks |
| Volume SMB | monté par l'extension ; liste de la racine, dossier de 200 entrées, Working Directories, Finder Info, fourche de ressources et contrat de lecture conformes |

`OpenDriver(".ENET")` rend −21 et `OpenDriver(".ENET0")` −43 : MambaTest cherche le driver de la DaynaPORT, absente ici. Open Transport passe par la carte PDS.

Les trois échecs portent sur une position négative dans un fichier du disque de démarrage :

| Contrôle | Attendu | Observé sous HFS de 8.1 |
| --- | --- | --- |
| `Read` à −10 | `posErr`, position −10 | `posErr`, position laissée à 40 |
| `SetFPos` à −10 | `posErr`, position −10 | `posErr`, position laissée à 40 |
| `GetFPos` sur une position négative | `noErr`, −10 | `noErr`, 40 |

L'attente vient du HFS de System 6 et 7, qui garde la position négative ([FS-09](fs-09-read-edge-cases.md)). Le HFS de Mac OS 8.1 la refuse et garde l'ancienne. Le volume de Mamba et le volume en mémoire suivent l'attente et passent. L'écart tient au système, pas à Mamba.

### Contrôle corrigé

Sur le disque de démarrage, MambaTest accepte désormais l'un ou l'autre comportement, le même pour les trois contrôles, d'après la position que rend la lecture à −10 ; les volumes de Mamba restent tenus à −10 ([read_semantics_tests.c](../../../src/test_app/read_semantics_tests.c)). Version `0.7.1d4`, révision `d742413` plus cette correction :

| Essai | Résultat |
| --- | --- |
| LC 475, Mac OS 8.1, même commande | code 0 ; 205 contrôles, 0 échec ; les trois contrôles HFS passent avec « mark kept (Mac OS 8) » |
| `scripts/snow-matrix.sh` | code 0 ; Plus et SE/30 sous 6.0.8, 6.0.7 et 7.0.1 : 105 contrôles, 0 échec chacun ; HFS y garde −10 |

## Essai dans le vrai Finder

    MAMBA_FINDER=1 MAMBA_SECONDS=185 MAMBA_MACHINE=LC475 \
      MAMBA_NETWORK_IMAGE=build/snow/reseau/lc475-81-ot.hda \
      MAMBA_NETWORK_PRAM=build/snow/reseau/pram-lc475-81.bin \
      scripts/network-bench.sh --double-click 592,52,58000 --keys "72000,Mamba{cmd-o}" \
      --click 300,300,140000 --double-click 592,172,145000 --screenshot-at 180000

Le Finder de 8.1 démarre ; le bench ouvre « Macintosh HD » et lance MambaTest en mode connexion, qui laisse le volume monté. Code de sortie 0.

| Point | Observé |
| --- | --- |
| Connexion | `connect err=0` en 90 à 96 ticks, mot de passe effacé |
| Bureau | `temoin` sous « Macintosh HD », icône de volume réseau ; « Mamba », le volume en mémoire du profil de diagnostic, à côté |
| Fenêtre | ouverte par double-clic, en liste : 11 éléments, dates de modification, dossiers dépliables, cadenas du volume en lecture seule, « zero K available » |

## Limites

- Pas d'ouverture de document du partage dans une application sous 8.1.
- Profil de diagnostic seulement ; le profil de production (`MAMBA_INIT=build/retro68/Mamba.bin`) et le Chooser n'ont pas été essayés sous 8.1.
- Le LC 475 réel n'a pas été essayé, ni la carte DaynaPORT sous 8.1.

## Révisions

| Date | Révision |
| --- | --- |
| 14 décembre 2026 | Rédaction. |
| 14 décembre 2026 | Contrôle de position négative corrigé dans MambaTest, essais rejoués. |
