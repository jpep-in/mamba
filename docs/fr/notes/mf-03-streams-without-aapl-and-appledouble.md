# MF-03 · Flux sans AAPL et repli AppleDouble

[English](../../en/notes/mf-03-streams-without-aapl-and-appledouble.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Révision de base `4604192` plus ce changement. Statut : exécuté en émulation.

## Objet

Jusqu'ici, Mamba n'avait été essayé que contre un Samba muni de `vfs_fruit` et de l'extension AAPL, qui rend le Finder Info dans le listage. Deux autres situations se rencontrent sur des serveurs réels : des flux nommés sans AAPL, et l'absence de flux nommés. Dans ce dernier cas, un Macintosh moderne range les métadonnées d'un fichier `nom` dans un fichier caché `._nom` au format AppleDouble. Cette note vérifie les deux situations.

## AppleDouble

Un fichier AppleDouble commence par un en-tête : la signature `$00051607`, une version, 16 octets de remplissage, le nombre d'entrées, puis une entrée de 12 octets par élément (identifiant, position, longueur), en ordre big-endian. L'entrée 9 désigne le Finder Info (32 octets, dont les 16 du `FInfo`), l'entrée 2 la resource fork. Le fichier `._nom` contient ces données à la suite de l'en-tête ; le data fork reste dans `nom`.

## Conception

- [apple_double.c](../../../src/extension/apple_double.c) lit l'en-tête. Une entrée qui sort des octets lus est ignorée, sauf la resource fork, lue plus tard ; une entrée dont la position et la longueur débordent est refusée.
- Au listage, un nom `._nom` n'est pas présenté au Macintosh ; à la fin du listage, le fichier `nom` du même dossier est marqué.
- Les métadonnées d'un fichier marqué se lisent par une requête composée sur `._nom` : CREATE, lecture des 512 premiers octets, CLOSE, à la place des deux chaînes `AFP_AfpInfo` et `AFP_Resource`. Elles partent dans les mêmes lots de huit fichiers.
- `OpenRF` sur un fichier marqué ouvre `._nom` ; chaque lecture est décalée de la position de la resource fork indiquée par l'en-tête.
- L'état de l'extension AAPL est désormais remis à zéro à chaque connexion : il restait sinon celui du serveur précédent.

## Méthode

Deux partages s'ajoutent au Samba témoin ([smb.conf](../../../scripts/samba/smb.conf)), chacun avec `Lisez-moi.txt`, `Avec-ressources` et `Archive.sit` :

| Partage | Configuration | Métadonnées de `Avec-ressources` |
| --- | --- | --- |
| `temoin-flux` | `vfs objects = streams_xattr`, sans `fruit` | Flux `AFP_AfpInfo` et `AFP_Resource` |
| `temoin-ad` | `vfs objects` vide | Fichier `._Avec-ressources` : en-tête de 82 octets, Finder Info `TEXT`/`ttxt`, resource fork de 333 octets |

Sur chacun, MambaTest monte le partage, compte les éléments de la racine, lit le Finder Info et la resource fork de `Avec-ressources` par le File Manager puis par le Resource Manager (`'STR '` 128), vérifie le type de `Archive.sit` d'après son extension et l'absence de `readdirattr`, puis démonte.

```bash
scripts/samba.sh start
```

```bash
scripts/network-bench.sh
```

Puis `MAMBA_MACHINE=SE30`, `MAMBA_INIT=build/retro68/Mamba.bin`, `scripts/snow-matrix.sh` et `tests/host/run.sh`.

## Résultats

| Partage | Racine | `Avec-ressources` | Resource Manager | AAPL | Requêtes SMB cumulées |
| --- | --- | --- | --- | --- | ---: |
| `temoin-flux` | 4 éléments, aucun `._` | `TEXT`/`ttxt`, 333 octets | « Ressource temoin Mamba » | refusée (-1) | 67 |
| `temoin-ad` | 4 éléments, aucun `._` | `TEXT`/`ttxt`, 333 octets | « Ressource temoin Mamba » | refusée (-1) | 80 |

La racine compte le Desktop synthétisé et les trois fichiers.

| Essai | Résultat (code de sortie 0) |
| --- | --- |
| Tests sur l'hôte (allocateur, extensions, noms, AppleDouble) | réussis |
| Banc réseau, profil de diagnostic, Plus et SE/30 | 111 contrôles sur 111 |
| Banc réseau, profil de production, Plus et SE/30 | 58 contrôles sur 58 |
| Matrice des systèmes, volume en mémoire | 53 contrôles sur 53 dans les six cases |

## Mémoire

Les tampons des lots (512 octets par fichier) et les deux champs ajoutés à chaque nœud agrandissent le BSS. Mesures sur le Plus de 4 Mo, image réseau :

| Profil | BSS | Libre pour les applications | System heap libre au démarrage |
| --- | ---: | ---: | ---: |
| Production (`Mamba`) | 56 660 octets | 3 108 132 octets | 12 778 octets |
| Diagnostic (`MambaTrace`) | 77 480 octets | 2 965 206 octets | 19 240 octets |

Rapportés à la machine sans Mamba (3 477 506 octets libres, [MM-02](mm-02-memory-on-4mb-plus.md)), les coûts pour les applications deviennent environ 361 Ko pour la production et 500 Ko pour le diagnostic. La ressource `sysz` couvre toujours l'extension : le system heap garde, en production, exactement la place libre qu'il avait sans Mamba.

## Limites

- Les deux configurations sont des Samba ; un partage macOS et un NAS restent à essayer.
- Le Finder Info d'un dossier, que macOS range dans `._dossier`, n'est pas lu.
- Seuls les 512 premiers octets de `._nom` sont lus : un Finder Info situé au-delà est ignoré, et le type se déduit alors de l'extension.

## Révisions

| Date | Révision |
| --- | --- |
| 18 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Les coûts mesurés ici ont augmenté avec la place gardée pour MacTCP : voir [CH-02](ch-02-chooser-connection.md). |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
