# FN-05 · Vue en liste par nom

[English](../../en/notes/fn-05-list-view-by-name.md)

Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, System 6.0.8, vrai Finder, Samba 4.19 témoin et partage de fichiers de macOS. Révision de base `58a4744` plus ce changement. Statut : exécuté en émulation.

## Objet

Jusqu'ici, Mamba donnait à chaque dossier la vue par icônes. Dans un dossier d'une centaine d'éléments, comme la racine du partage « Mac Classic » ([SM-09](sm-09-macos-file-sharing.md)), la grille d'icônes oblige à faire défiler la fenêtre dans les deux sens, et les noms longs y sont coupés. Cette note établit la valeur de `frView` qui donne la vue en liste par nom, puis compare le temps d'ouverture d'un dossier de 200 fichiers dans les deux vues.

## Valeurs de `frView`

Inside Macintosh et les interfaces disponibles ne décrivent `frView` que comme un mot (« folder view ») et ne donnent aucune constante. Les valeurs ont été essayées sur la racine de « Mac Classic » :

| `frView` | Fenêtre affichée par le Finder de System 6.0.8 |
| --- | --- |
| `$0100` | icônes (valeur employée jusqu'ici) |
| `$0200` | liste triée par nom (colonne « Name » soulignée) |
| `$0300` | liste triée par date (colonne « Last Modified » soulignée) |

Mamba donne désormais `$0200` à chaque dossier du volume SMB ([smb_volume.c](../../../src/extension/smb_volume/smb_volume.c)). Le volume en mémoire n'est pas modifié.

## Positions des icônes

En vue liste, le Finder n'emploie pas `fdLocation`. Mamba continue pourtant de fournir le bit `fInited` et la grille calculée d'après le rang ([FN-03](fn-03-folder-opening-performance.md)) : le menu « View » permet de repasser en icônes, et le volume verrouillé ne garde pas ce choix. Sans ces positions, le Finder recalculerait la disposition à chaque ouverture. Leur coût est un calcul par élément, sans requête ni mémoire supplémentaire.

## Temps d'ouverture

Ouverture de `Dossier-200` du partage `temoin`, TeachText 1.2 sur le disque de démarrage, captures toutes les 2 secondes de temps émulé après le double-clic :

```bash
MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin MAMBA_FINDER=1 MAMBA_SECONDS=150 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --double-click 120,135,105000 --screenshot-at 112000 --screenshot-at 114000
```

La commande complète ajoute une capture toutes les 2 secondes jusqu'à 146 000 ms. En vue par icônes, le double-clic se fait en 208,105.

| Vue | Fenêtre ouverte | Contenu dessiné |
| --- | ---: | ---: |
| Liste par nom (`$0200`) | 31 s | 33 s |
| Icônes (`$0100`) | 29 à 31 s | 31 s |

Les deux vues coûtent le même temps. La colonne « Kind » affiche « TeachText 1.2 document » sans délai visible. Ces durées sont trois fois plus longues que les 8 à 15 secondes mesurées en icônes dans FN-03 ; la différence n'a pas été analysée ici.

## Limites

- Exécuté en émulation, sur le Plus seulement.
- Le Finder de System 7 n'a pas été essayé avec ces valeurs.
- La durée d'ouverture d'un dossier de 200 fichiers a triplé depuis FN-03 ; son origine reste à mesurer.

## Révisions

| Date | Révision |
| --- | --- |
| 18 octobre 2026 | Rédaction. |
