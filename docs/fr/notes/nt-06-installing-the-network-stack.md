# NT-06 · Installer la pile réseau : Network Software Installer et l'installeur de Mamba

[English](../../en/notes/nt-06-installing-the-network-stack.md)

Banc : Snow v1.5.0 par `snow-runner`, révision `c1023ed` de Mamba. Machines :
- Macintosh Plus de 4 Mo, System 6.0.8 en anglais ;
- SE/30 de 8 Mo, System 7.0.1 en anglais.

Outils de [retro68_makeinstaller](https://github.com/jpep-in/retro68_makeinstaller), branche `develop`, avec les changements de sa note 25. Statut : exécuté en émulation ; rien n'a été essayé sur matériel. Date : 2 novembre 2026.

## Objet

L'installeur complet de Mamba doit poser, sur un Plus ou une SE/30, ce qu'il faut pour atteindre un serveur SMB à travers le BlueSCSI Wi-Fi :
- Mamba ;
- MacTCP ;
- EtherTalk Phase 2 et AppleTalk 58, dont MacTCP a besoin sous System 6 ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)) ;
- le shell Ethernet ;
- le driver DaynaPORT ;
- l'accessoire de bureau Wi-Fi.

Il ne remplace jamais un composant plus récent. Cette note mesure ce que font les installeurs réseau d'Apple, explique pourquoi l'installeur de Mamba leur laisse AppleTalk, puis rend compte des essais de cet installeur.

## Installeurs réseau d'Apple

Deux versions de Network Software Installer (NSI), en anglais international :

| Version | Installer | Systems | AppleTalk | EtherTalk Phase 2 | Network |
| --- | --- | --- | --- | --- | --- |
| 1.4.5 | 3.4.3, script au format 3.4.3 | 6.0.4 à 7.x | 58.1.4 | 2.5.6 | 3.0.2 |
| 1.5.1 | 4.0.3, script au format 4 | 7.0 et après | 58.1.5 | 2.5.7 | 3.0.2 |

**Méthode.** Les deux disquettes de 1,4 Mo sont recopiées dans la partition HFS d'une image partitionnée ([floppy-to-hda.py](../../../installer/floppy-to-hda.py)), attachée en SCSI 2. Le lecteur interne du Plus ne lit pas ces disquettes. NSI est lancé depuis le Finder, en installation standard, sur une copie de la cible attachée en SCSI 1. La cible est relue après l'extinction du Macintosh, par hfsutils, et son System est comparé ressource par ressource à celui d'avant.

| Essai | Proposé par l'installation standard | Changements dans le System et les dossiers |
| --- | --- | --- |
| NSI 1.4.5, Plus, cible 6.0.8 neuve | AppleTalk 58.1.4 | fichiers AppleTalk, Network et Responder ; `INIT` 18, `atlk` 1 et 3, `ltlk` 0 à 5, `iopc` 127 et 128 ajoutés ; `DRVR` 40 `.XPP` retiré ; `ROv#` 1660 modifié, `ROv#` 1917 ajouté. Pas d'EtherTalk |
| NSI 1.4.5, SE/30, image réseau 7.0.1 du banc | AppleTalk 58.1.4, EtherTalk Software Update | `.MPP`, `.ATP`, `.XPP`, `.DSP`, `lmgr`, `AINI`, `atlk`, `ltlk`, `iopc` et `STR#` -16408 remplacés ; `drvr` 9 ajouté ; `AINI` 20 retiré ; `.XPP` retiré des `ROv#` 376, 630 et 890 ; `ROv#` 1660 refait ; `ROv#` 1917 ajouté ; EtherTalk 2.5.6 et Network 3.0.2 |
| NSI 1.5.1, SE/30, image réseau 7.0.1 du banc | AppleTalk 58.1.5, EtherTalk Software Update | les mêmes, plus `ltlk` 6 et 7, et le shell `DRVR` 127 `.ENET` remplacé (1 640 → 2 346 octets, 127.2) ; EtherTalk 2.5.7 et Network 3.0.2 |

**Ce que touchent les retouches de `ROv#`.** Une ressource `ROv#` est la liste des ressources du System qui remplacent celles de la ROM ; son ID est la version de la ROM : 117 pour le Plus, 376 pour la SE/30. Sous System 6, NSI ne change que les listes 1660 et 1917, que ni le Plus ni la SE/30 n'emploient. Sous System 7, il retire `.XPP` de la liste 376 de la SE/30. Ces retouches sont faites par du code d'Apple, les actions `FROV`, `FFMP` et `SGBL` du script, appelées par des atomes d'action `inaa` au format 0. Aucun atome de l'Installer ne retire une entrée d'une liste.

**Le script 3.4.3 de NSI 1.4.5 sous l'Installer 4.0.3.** L'Installer 4.0.3 démarre en remplaçant le Finder, avec ce script dans le System Folder sous 7.0.1. Il affiche l'écran d'accueil de NSI, puis s'arrête sans message, environ 38 s après le démarrage. Le script n'a pas de ressource `invs`. Ses règles appellent des fonctions `CHKA` et `CHKD` que le script ne contient pas. NSI 1.5.1, lui, appelle les mêmes actions au format 0 depuis un script au format 4 que l'Installer 4.0.3 exécute.

**Mamba sur l'AppleTalk de NSI.** Le banc réseau en profil de diagnostic passe sur l'image 7.0.1 du banc mise à jour par chacun des deux NSI :

```bash
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-nsi145.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-nsi151.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

| Image | Code de sortie | Observé |
| --- | --- | --- |
| 7.0.1 et NSI 1.4.5 | 0 | 201 contrôles, 0 échec |
| 7.0.1 et NSI 1.5.1 | 0 | 201 contrôles, 0 échec |

Le journal montre `OpenDriver .ENET err=-21`, déjà présent sur l'image d'avant NSI, puis `.ENET0` et `.IPP` ouverts.

## Ce qu'installe l'installeur de Mamba

Mettre AppleTalk à jour demande les retouches de `ROv#` d'Apple. L'installeur de Mamba laisse donc AppleTalk et Network aux deux NSI, livrés tels quels sur son disque, dans les dossiers « NSI 1.4.5 for System 6 » et « NSI 1.5.1 for System 7 » (section « Network Software Installer depuis le disque de Mamba »). Il installe, chaque fois seulement si l'élément est absent ou plus ancien :

| Paquet | Contenu | Condition |
| --- | --- | --- |
| Mamba | fichier « Mamba », dans Extensions (le System Folder sous System 6) | — |
| MacTCP | MacTCP 2.0.6 | pas avec « Open Transport Library » dans Extensions |
| EtherTalk Phase 2 | EtherTalk 2.5.6 | idem |
| Ethernet Shell | `DRVR` 127 `.ENET` 127.2 | idem |
| DaynaPORT driver | `DRVR` 62 `.ENET0` 1.2.2, en remplacement de tout `.ENET0` | — |
| Wi-Fi desk accessory | Wi-Fi DA 1.4 : dans le System sous System 6, dans Apple Menu Items sous System 7 | — |

Sous System 6, sans le fichier AppleTalk 58 dans le System Folder, l'installeur affiche « System 6 needs AppleTalk 58 first: open the Installer in the folder "NSI 1.4.5 for System 6" on this disk, install, then run this Installer again. » et grise Install. Sous System 7, rien n'est exigé : chaque System 7 contient un AppleTalk de phase 2 ([NT-07](nt-07-appletalk-and-mactcp-versions.md)). Le texte d'information des ensembles et l'écran d'accueil conseillent NSI 1.5.1 de 7.0 à 7.5.2. L'installation standard installe l'ensemble « Mamba for BlueSCSI Wi-Fi ». Le kit est [installer/kit.yaml](../../../installer/kit.yaml), construit par CMake ([construction](../contributing/build.md#installeur-complet)).

## Essais de l'installeur de Mamba

Le disque « Mamba Installer » est attaché en SCSI 2 et l'installeur lancé depuis le Finder, puis :
- « Continue » sur l'écran d'accueil ;
- « Switch Disk » jusqu'à la cible : deux fois sous 6.0.8, la première s'arrêtant sur le disque de l'installeur ;
- « Install », puis « Quit » ;
- Shut Down.

| Cible | Installation standard | Cible après |
| --- | --- | --- |
| Plus, 6.0.8 neuve : aucun fichier AppleTalk, seul l'AppleTalk 19 de phase 1 de la ROM ([NT-07](nt-07-appletalk-and-mactcp-versions.md)) | le message d'AppleTalk 58, Install grisé | non modifiée |
| Plus, image réseau 6.0.8 du banc (installeur DaynaPORT 7.5.3 déjà passé : AppleTalk 58.0, EtherTalk 2.5) | l'ensemble ; « MacTCP is up to date », « DaynaPORT driver is up to date » | Mamba ajouté ; EtherTalk 2.5 → 2.5.6 ; shell `.ENET` remplacé ; Wi-Fi en `DRVR` 21 avec ses ressources possédées |
| SE/30, image réseau 7.0.1 du banc | idem | Mamba et Wi-Fi ajoutés ; EtherTalk 2.2.1 → 2.5.6 ; shell remplacé ; AppleTalk 56 du System inchangé |

Puis le banc réseau, sans extension ajoutée par le banc (`MAMBA_INIT=","`), pour que MambaTest emploie le Mamba installé :

```bash
MAMBA_INIT="," MAMBA_NETWORK_IMAGE=build/snow/reseau/kit-608-installed.hda scripts/network-bench.sh
MAMBA_INIT="," MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/kit-701-installed.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

| Image | Code de sortie | Observé |
| --- | --- | --- |
| 6.0.8 installée par l'installeur de Mamba | 0 | 113 contrôles, 0 échec ; driver `.Mamba` chargé, session libsmb2 ouverte |
| 7.0.1 installée par l'installeur de Mamba | 0 | 113 contrôles, 0 échec ; EtherTalk 2.5.6 fonctionne avec l'AppleTalk 56 de 7.0.1 |

113 contrôles sont ceux du profil de production, sans volume en mémoire.

## Network Software Installer depuis le disque de Mamba

**Disposition.** Les scripts des deux NSI désignent leurs sources par le nom de leur disquette, « Network Software Installer:AppleTalk Files:… ». Hors de la disquette, l'Installer les cherche dans un dossier de ce nom placé à côté de lui (note 02 de retro68_makeinstaller). La clé `folders` du kit recopie donc chaque disquette ainsi :

```
NSI 1.4.5 for System 6:Installer, Network Software Script, Read Me…
NSI 1.4.5 for System 6:Network Software Installer:AppleTalk Files, NSI International Files
NSI 1.5.1 for System 7:Installer, NSI 1.5.1 Script, Read Me…
NSI 1.5.1 for System 7:Network Software Installer:AppleTalk Files
```

Le script de NSI 1.5.1 porte le nom de la disquette : il est renommé « NSI 1.5.1 Script », qui devient le titre de sa fenêtre. Les fichiers Desktop du Finder sont laissés de côté. Relus par hfsutils, les 215 fichiers de la 1.4.5 et les 19 de la 1.5.1 ont les mêmes forks, type, créateur et date de création que sur les disquettes ; seul le drapeau `isOnDesk`, que hfsutils efface, diffère. Le disque passe à 4 Mo.

Depuis le 4 novembre 2026, MakeInstaller fait lui-même cette copie, d'après le kit (note 27 de retro68_makeinstaller), à la place d'un script et des hfsutils. Comparé fichier par fichier au disque de ces essais, le nouveau disque contient les mêmes 243 fichiers aux mêmes chemins, avec les mêmes forks, type, créateur et dates, et la même disposition au premier niveau de chaque dossier ; seuls Mamba et son script, reconstruits depuis une révision plus récente, diffèrent. Les fichiers et dossiers plus profonds de chaque disquette gardent en outre leurs positions et leurs fenêtres, que les hfsutils perdaient. Les essais ci-dessous n'ont pas été refaits sur ce disque.

**Essais.** Le disque « Mamba Installer » est attaché en SCSI 2 et chaque Installer lancé depuis son dossier, en installation standard, sur la cible en SCSI 1 :

| Machine, cible | Installer | Écrans | Cible après |
| --- | --- | --- | --- |
| Plus, 6.0.8 neuve | « NSI 1.4.5 for System 6:Installer » | accueil de NSI 1.4.5 ; « AppleTalk version 58.1.4 » sur Cible ; « Installation on “Cible” was successful. » | fichier AppleTalk 58.1.4, Network, Responder ; `INIT` 18 dans le System |
| SE/30, 7.0.1 | « NSI 1.5.1 for System 7:Installer » | accueil ZM-1.5.1 ; « AppleTalk version 58.1.5 » sur Cible ; « Installation was successful. » | `.MPP` 58.1.5 dans le System |
| Plus, la cible de la première ligne | « Installer » de Mamba | sur le disque de démarrage sans AppleTalk, le nouveau message ; sur Cible, l'ensemble complet ; « Installation was successful. » | Mamba, MacTCP, EtherTalk Phase 2, shell, driver DaynaPORT, Wi-Fi |

**Banc réseau sur l'enchaînement.** La cible de la dernière ligne, copiée en `build/snow/reseau/kit-608-chain.hda`, est préparée pour le banc :
- le fichier « MacTCP Prep » de `system608-reseau.hda` y est copié, pour l'adresse `10.0.0.2` ;
- les blocs de démarrage de cette même image y sont copiés : la cible employée depuis le début n'a jamais été un disque de démarrage ;
- le dossier « Installer Temp », qui contenait une copie du System du 16 octobre antérieure à ces essais, est retiré pour faire place à MambaTest.

```bash
MAMBA_INIT="," MAMBA_NETWORK_IMAGE=build/snow/reseau/kit-608-chain.hda scripts/network-bench.sh
```

Code de sortie 0 : 113 contrôles, 0 échec.

## Enseignements

- **Exécuté en émulation.** Les deux NSI mettent à jour AppleTalk en retouchant les listes `ROv#` par leur propre code, sous System 7 jusque dans celle de la SE/30. Un installeur qui ne fait que copier ne reproduit pas leur effet.
- **Exécuté en émulation.** L'Installer 4.0.3 n'exécute pas le script de NSI 1.4.5.
- **Exécuté en émulation.** Mamba fonctionne sous 7.0.1 avec l'AppleTalk du System, avec celui de NSI 1.4.5 et avec celui de NSI 1.5.1.
- **Exécuté en émulation.** L'installeur de Mamba installe une pile qui fonctionne sur un Plus en 6.0.8 déjà muni d'AppleTalk 58 et sur une SE/30 en 7.0.1.
- **Exécuté en émulation.** Les deux NSI s'exécutent depuis leur dossier du disque de Mamba. Sur un Plus en 6.0.8 neuf, NSI 1.4.5 puis l'installeur de Mamba donnent une pile qui passe le banc réseau.

## Limites

- **Rien n'a été essayé sur matériel.**
- **Non essayés :**
  - le réglage de MacTCP par son tableau de bord après l'enchaînement sur le Plus : le banc a reçu le fichier « MacTCP Prep » d'une autre image ;
  - l'installeur de Mamba après NSI 1.5.1 sur la SE/30 ;
  - NSI 1.5.1 sous System 7.1 à 7.5.2 ;
  - l'installeur de Mamba sur un System avec Open Transport : la détection d'« Open Transport Library » n'a été vérifiée que sur l'hôte ;
  - System 6.0.7 ;
  - une cible System 6 munie d'AppleTalk 56 ou 57, que l'exigence refuse alors que ces versions pourraient convenir ([NT-07](nt-07-appletalk-and-mactcp-versions.md)).
- **Machines de la famille du IIci.** NSI 1.4.5 retouche leur liste `ROv#` 1660 sous System 6. L'installeur de Mamba ne pose pas AppleTalk et n'y touche pas.
- **Driver DaynaPORT 1.2.5f1.** Plus récente que la 1.2.2f0 du kit, une 1.2.5f1 déjà installée reste en place ; sur un 68000, elle provoque une address error au démarrage quand EtherTalk est choisi ([NT-08](nt-08-daynaport-driver-versions.md)).

## Révisions

| Date | Révision |
| --- | --- |
| 2 novembre 2026 | Rédaction. |
| 2 novembre 2026 | Cible 6.0.8 neuve précisée : AppleTalk de phase 1 de la ROM ; renvoi à NT-07. |
| 2 novembre 2026 | NSI dans deux dossiers du disque de Mamba ; essais depuis ces dossiers ; enchaînement complet sur le Plus et banc réseau. |
| 4 novembre 2026 | Disquettes recopiées par MakeInstaller d'après le kit, construit par CMake ; comparaison avec le disque des essais. |
| 15 décembre 2026 | Limite : driver DaynaPORT 1.2.5f1 laissé en place ; renvoi à NT-08. |
