# SM-08 · Noms Macintosh des fichiers du serveur

[English](../../en/notes/sm-08-mac-names.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Révision de base `e406805` plus ce changement. Statut : exécuté en émulation.

## Objet

Un serveur SMB nomme ses fichiers en Unicode, sans limite pratique de longueur, avec une casse significative sur la plupart des systèmes de fichiers Unix. Un nom HFS compte au plus 31 octets en MacRoman, ignore la casse et ne peut pas contenir `:`. Jusqu'ici, Mamba masquait tout fichier dont le nom ne se convertissait pas exactement. Cette note établit les règles qui rendent chaque fichier visible, et les vérifie.

## Règles retenues

Le module [mac_names.c](../../../src/extension/mac_names.c) convertit le nom UTF-8 du serveur :

| Nom côté serveur | Nom Macintosh |
| --- | --- |
| Lettre suivie d'un accent combinant (Unicode décomposé, NFD) | Lettre accentuée précomposée, si MacRoman la contient |
| U+F022, forme sous laquelle macOS et Samba `catia` transmettent `:` (convention SFM) | `/`, comme dans le Finder de macOS |
| Caractère de MacRoman au-delà de Latin-1 (`œ`, `–`, `™`…) | Son code MacRoman de System 6, où `$DB` est le symbole monétaire `¤` |
| Caractère absent de MacRoman, caractère de contrôle | `?` |

Le nom reçoit ensuite le suffixe `#` suivi de l'identifiant Macintosh du fichier en hexadécimal majuscule, inséré avant une extension d'au plus 5 octets, dans trois cas : un caractère a été remplacé par `?` ; le nom dépasse 31 octets ; un autre élément du même dossier porte déjà ce nom, casse ignorée. C'est le format de Netatalk pour ses clients AFP 2 (`etc/afpd/mangle.c` et `mangle.h` : `MANGLE_CHAR` `#`, identifiant en `%X`, `MAX_EXT_LENGTH` 5), constaté dans les sources de la branche `main` le 18 octobre 2026. Les identifiants de Mamba étant stables et uniques ([SM-05](sm-05-node-eviction.md)), le nom raccourci l'est aussi.

Le nom UTF-8 d'origine reste mémorisé et sert aux requêtes vers le serveur. La comparaison des noms suit celle de HFS (casse ignorée, accents significatifs), désormais commune au volume en mémoire et au volume SMB.

## Méthode

Tests sur l'hôte, sous AddressSanitizer et UndefinedBehaviorSanitizer :

```bash
tests/host/run.sh
```

Le partage témoin reçoit un dossier `Noms` de six fichiers : `été.txt` en NFD, `a:b.txt`, un nom de 49 octets, `日本.txt`, `Casse.txt` et `casse.txt`. Le Samba témoin reçoit `catia:mappings = 0x3a:0xf022`. MambaTest résout les noms sans perte par chemin, énumère le dossier, puis ouvre et lit chaque fichier par son nom raccourci.

```bash
scripts/samba.sh start
```

```bash
scripts/network-bench.sh
```

Puis `MAMBA_MACHINE=SE30`, `MAMBA_INIT=build/retro68/Mamba.bin`, et `scripts/snow-matrix.sh`.

## Résultats

Tests sur l'hôte : `mac names: 0 failure(s)`.

Énumération du dossier `Noms` sur le Plus :

| Nom côté serveur | Nom Macintosh observé |
| --- | --- |
| `Casse.txt` | `Casse.txt` |
| `Un nom de fichier vraiment beaucoup trop long.txt` | `Un nom de fichier v#DF748D9.txt` (31 octets) |
| `a:b.txt` | `a/b.txt` |
| `casse.txt` | `casse#34C461F5.txt` |
| `été.txt` (NFD) | `été.txt` |
| `日本.txt` | `??#4BF0678.txt` |

Les six fichiers sont visibles, aucun nom ne dépasse 31 octets, et les trois fichiers renommés s'ouvrent et se lisent par leur nom Macintosh.

| Essai | Résultat (code de sortie 0) |
| --- | --- |
| Banc réseau, profil de diagnostic, Plus et SE/30 | 95 contrôles sur 95 |
| Banc réseau, profil de production, Plus et SE/30 | 42 contrôles sur 42 |
| Matrice des systèmes, volume en mémoire | 53 contrôles sur 53 dans les six cases |

Un échec passager de connexion au serveur d'essai de débit TCP est apparu une fois sur le Plus, sans rapport avec les noms ; il ne s'est pas reproduit.

## Enseignements

- Samba ne transmet jamais `:` : sans correspondance `catia`, il remplace le nom entier par un nom court 8.3 (`A4WTMA~A.TXT` sur le banc). Le traitement de `:` côté Mamba ne concerne donc que U+F022.
- Un fichier qui porte directement U+F022 sur le disque d'un serveur configuré avec `catia` n'est pas transmis ; ce cas ne se rencontre pas sur un serveur réel et n'est plus dans les témoins.
- Le suffixe ne dépend que de l'identifiant ; pour deux noms en collision, celui qui le reçoit dépend de l'ordre du listage.

## Limites

- Seuls les accents combinants qui donnent une lettre de MacRoman sont recomposés ; un autre accent combinant remplace le caractère par `?` à travers le suffixe.
- Un nom raccourci n'est pas modifiable : le volume est en lecture seule. L'écriture devra définir le nom envoyé au serveur pour un nom saisi sur le Macintosh.
- Essayé contre Samba seulement.

## Révisions

| Date | Révision |
| --- | --- |
| 18 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
