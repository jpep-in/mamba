# FN-06 · Copies non verrouillées

[English](../../en/notes/fn-06-copies-not-locked.md)

Banc : SE/30 réelle sous System 6.0.7 en français, partage de fichiers de macOS ; Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, vrai Finder, Samba 4.19 témoin. Révision de base `0af0b98` plus ce changement. Statut : défaut constaté sur matériel ; correctif exécuté en émulation, pas encore sur matériel.

## Objet

Un fichier copié par le Finder depuis le volume Mamba arrivait verrouillé sur le disque de destination ; il fallait le déverrouiller par « Get Info ». Cette note en donne la cause et la correction.

## Cause

`GetCatInfo` et `GetFileInfo` rendaient chaque fichier du volume avec le bit 0 de `ioFlAttrib`, verrouillé. Le Finder reporte cet attribut sur la copie. Il ne protégeait rien de plus : le volume est verrouillé (bit 15 de `vcbAtrb`), et `Open` refuse déjà toute demande d'écriture par `permErr` ([smb_files.c](../../../src/extension/smb_volume/smb_files.c)).

## Correction

Le bit n'est plus posé ([smb_volume.c](../../../src/extension/smb_volume/smb_volume.c)) ; le volume reste en lecture seule par son propre verrou.

| Essai, sous Snow | Résultat |
| --- | --- |
| MambaTest : `ioFlAttrib` de `Lisez-moi.txt` | `00`, contrôle réussi sur Plus et SE/30 |
| Finder du Plus : `temoin-64k.txt` glissé sur le disque de démarrage | copie `f` dans `hls -l`, non verrouillée ; un fichier verrouillé par `hattrib +l` y apparaît `F` |
| TeachText : ouverture de `Lisez-moi.txt` | même alerte qu'avant : « This document or its disk is locked. You can open the document, but you won't be able to modify it. » |
| Banc réseau, diagnostic | 136 contrôles sur 136, Plus et SE/30 |
| Banc réseau, production | 79 contrôles sur 79, Plus et SE/30 |

```bash
MAMBA_FINDER=1 MAMBA_SECONDS=200 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --drag 80,248,482,48,108000 --screenshot-at 170000
```

## Limites

- La copie n'a pas été refaite sur matériel.

## Révisions

| Date | Révision |
| --- | --- |
| 20 octobre 2026 | Rédaction. |
| 21 octobre 2026 | Système de la SE/30 réelle corrigé : System 6.0.7 en français, et non 6.0.8. |
