# FN-07 · Icône en couleur du volume sous System 7

[English](../../en/notes/fn-07-volume-colour-icon.md)

Banc : Snow v1.5.0, SE/30 de 8 Mo sous System 7.0.1 (image `se30-701-enet.hda`) et Plus de 4 Mo sous System 6.0.8 (image réseau) ; puis Snow v1.6.0 et la révision `85608d8`, LC sous 7.0.1 en 256 couleurs ; vrai Finder, Samba 4.19 témoin, profil de diagnostic (MambaTrace). Révision de base `e492910` plus ce changement, version `0.7.0d26`. Statut : exécuté en émulation, sur écran noir et blanc puis sur l'écran couleur du LC.

## Objet

Le driver `.Mamba` ne fournit au Finder qu'une icône de volume en noir et blanc (`Control` 21 et 22, [DV-01](dv-01-volume-icon-and-driver.md)). Sous System 7, le volume SMB présente en plus à sa racine un fichier invisible « Icon\r », servi depuis la mémoire, dont la resource fork porte l'`ICN#`, l'`icl8` et l'`icl4` −16455, et pose `kHasCustomIcon` (`$0400`) dans les `frFlags` du dossier racine ([finder.md](../how-it-works/finder.md)). Sous System 6, ni le fichier ni le drapeau ne sont présentés. Dans le même changement, le bouton « New… » du Chooser devient « Other… », et l'icône des dialogues de connexion est tracée par `PlotIconID` sous System 7. Cette note vérifie que ces trois points fonctionnent sans régression.

## Contrôles de MambaTest

MambaTest vérifie, sur les partages `temoin-flux` et `temoin-ad` ([smb_server_tests.c](../../../src/test_app/smb_server_tests.c)) :

- le nombre d'éléments de la racine : cinq sous System 7, quatre sous System 6 ;
- sous System 7, `kHasCustomIcon` sur la racine, et « Icon\r » invisible, de type `icon`, de creator `MACS`, avec une resource fork de 2 150 octets ; puis la lecture de l'`icl8` −16455 par le Resource Manager (`OpenRFPerm` puis `Get1Resource`) ;
- sous System 6, l'absence du drapeau et `fnfErr` pour « Icon\r ».

```bash
scripts/network-bench.sh
```

```bash
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

| Système | Code de sortie | Contrôles | Relevé |
| --- | --- | --- | --- |
| 6.0.8, Plus | 0 | 203 sur 203 | `frFlags` de la racine `$0100`, « Icon\r » `fnfErr` (−43) |
| 7.0.1, SE/30 | 0 | 205 sur 205 | `frFlags` de la racine `$0500`, « Icon\r » trouvé, `icl8` −16455 de 1 024 octets |

Avant la mise à jour de MambaTest, le contrôle du nombre d'éléments de la racine échouait trois fois sous 7.0.1, puisqu'il attendait quatre éléments : c'est le fichier « Icon\r » ajouté qui faisait la différence.

## Finder

Le Finder de System 7.0.1 a été suivi sur la SE/30 : ouverture du disque de démarrage, lancement de MambaTest en mode connexion, qui monte `temoin`, puis ouverture du volume.

```bash
MAMBA_SECONDS=90 MAMBA_FINDER=1 MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh --double-click 472,52,30000 --double-click 40,140,40000 --double-click 470,250,62000 --screenshot-at 85000
```

Le relevé des requêtes reçues par le hook s'obtient en arrêtant l'essai juste après le montage (`MAMBA_SECONDS=50`, sans l'ouverture du volume) avec `--dump-deref 3F2,-4,41D0`. Le trace log ne garde que 400 entrées : au-delà, les `GetVolInfo` répétés du Finder recouvrent le montage.

**Constaté** (code de sortie 0) :

- Le volume `temoin` apparaît sur le bureau avec l'icône de Mamba. Sur un écran noir et blanc, l'`ICN#` −16455 de « Icon\r » est l'image même que rend le driver : la capture ne dit donc pas laquelle des deux le Finder a tracée.
- La fenêtre du volume liste les dix éléments du partage ; ni « Icon\r » ni le Desktop n'y figurent.
- Juste après le montage, le hook reçoit un `GetCatInfo` de la racine, puis deux ouvertures de resource fork : la première, laissée ouverte, est lue deux fois ; la seconde est lue quatre fois puis fermée. Le trace log n'enregistre pas le nom passé à `OpenRF`. La première est vraisemblablement le Desktop, la seconde « Icon\r », dont le Resource Manager lit l'en-tête, la map et les ressources, mais le relevé ne le prouve pas.

Sous System 6.0.8, sur le Plus, la même ouverture du volume montre la même liste, sans « Icon\r » :

```bash
MAMBA_SECONDS=100 MAMBA_FINDER=1 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --screenshot-at 70000 --double-click 472,170,75000 --screenshot-at 95000
```

## Chooser

L'entrée Mamba est choisie dans le Chooser, puis « Other… » ouvre le dialogue de connexion.

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=55 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --screenshot-at 44000 --click 385,178,46000 --screenshot-at 53000
```

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=70 MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh --drag 20,9,40,110,30000 --click 85,128,46000 --click 414,267,58000 --screenshot-at 66000
```

**Constaté** (code de sortie 0, sous 6.0.8 et 7.0.1) : le bouton s'intitule « Other… » et ouvre le dialogue serveur, utilisateur et mot de passe. L'icône de Mamba est en haut à gauche, avec la version `v0.7.0d26` en bas à droite. Dans le menu Pomme de l'image 7.0.1, le Chooser est à la hauteur 110.

## Écran couleur : LC

Snow v1.6.0 ajoute le Macintosh LC, dont la vidéo intégrée affiche jusqu'à 256 couleurs avec 512 Ko de VRAM. L'image 7.0.1 de la SE/30 y démarre avec la ROM `350EACF0`, et la PRAM `pram-lc-701.bin` y désigne EtherTalk. La profondeur choisie dans le tableau de bord Monitors ne se conserve pas d'un essai à l'autre : chaque essai la règle par des clics, 256 couleurs.

Montage par MambaTest, puis passage en 256 couleurs, le volume étant déjà monté :

```bash
MAMBA_SECONDS=150 MAMBA_FINDER=1 MAMBA_MACHINE=LC MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-lc-701.bin scripts/network-bench.sh --double-click 600,52,30000 --double-click 40,140,40000 --screenshot-at 78000 --drag 20,9,40,126,82000 --double-click 366,140,100000 --click 116,105,118000 --click 176,119,122000 --click 113,51,126000 --click 13,36,130000 --screenshot-at 145000
```

Passage en 256 couleurs, puis « Other… » dans le Chooser :

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=125 MAMBA_MACHINE=LC MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-lc-701.bin scripts/network-bench.sh --drag 20,9,40,126,30000 --double-click 366,140,50000 --click 116,105,68000 --click 176,119,72000 --click 113,51,76000 --click 13,36,80000 --drag 20,9,40,110,86000 --click 148,163,100000 --click 478,302,112000 --screenshot-at 120000
```

**Constaté** (code de sortie 0, avec Snow v1.6.0 corrigé localement, puis avec la révision `85608d8`, [BN-05](bn-05-snow-main-branch.md)) :

- En 256 couleurs, le volume `temoin` porte l'icône en couleur de « Icon\r », que le volume ait été monté avant ou après le changement de profondeur. Le volume en mémoire « Mamba » de MambaTrace garde l'icône en noir et blanc de son driver, comme prévu : il ne présente pas de fichier « Icon\r ».
- Dans le premier essai, l'icône du dialogue de connexion restait en noir et blanc. `GetNewDialog` n'ouvre un dialogue dans un graphics port couleur que si une `'dctb'` du même numéro existe ; sans elle, le port est en noir et blanc, et `PlotIconID` y trace l'`ICN#`. Une `'dctb'` vide (les couleurs par défaut) est ajoutée aux dialogues de connexion et de choix du partage ([mamba_chooser.r](../../../src/chooser/mamba_chooser.r)) ; le Dialog Manager l'ignore sans Color QuickDraw (Inside Macintosh V-278). L'icône du dialogue est alors en couleur.

## Limites

- Le rendu en couleur n'a été vu qu'en émulation, sur le LC ; il reste à le voir sur un Macintosh réel à écran couleur.
- Le relevé du hook ne nomme pas le fichier dont la resource fork est lue après le montage.
- System 7.5 et la SE/30 réelle n'ont pas été essayés.

## Révisions

| Date | Révision |
| --- | --- |
| 14 décembre 2026 | Rédaction. |
| 14 décembre 2026 | Écran couleur du LC : icônes du volume et du dialogue vues en couleur, `'dctb'` des dialogues ajoutées. |
