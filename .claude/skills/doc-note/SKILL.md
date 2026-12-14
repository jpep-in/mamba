---
name: doc-note
description: Rédige ou révise une note de Mamba (mesure, expérience, observation, étude) dans docs/fr/notes et docs/en/notes, avec son code de sujet, son journal de révisions, son entrée dans l'index des notes et le lien depuis la page de fonctionnement. À employer après un essai significatif, pour consigner une mesure, ou pour corriger une note existante.
---

# Note de Mamba

Une note consigne une étude, une expérience ou une mesure, avec ce qu'il faut pour la refaire. Elle est la preuve citée par les pages de fonctionnement et par la roadmap.

## Code et nom

Chaque note porte un code `XX-NN` : deux lettres de sujet, puis un numéro d'ordre dans ce sujet. Le fichier s'appelle `xx-nn-sujet-en-anglais.md`, identique en français et en anglais.

| Code | Sujet | Page de fonctionnement qui cite les notes |
| --- | --- | --- |
| ST | Études et décisions d'ensemble | `how-it-works/overview.md` |
| BN | Banc d'essai et vérifications globales | `contributing/test-bench.md` |
| FS | File Manager, système de fichiers externe, volume en mémoire | `how-it-works/file-manager.md` |
| AS | Appels asynchrones | `how-it-works/asynchronous-calls.md` |
| DV | Driver `.Mamba` | `how-it-works/driver.md` |
| CH | Chooser | `how-it-works/chooser.md` |
| FN | Finder | `how-it-works/finder.md` |
| SM | Volume SMB, session, catalogue | `how-it-works/smb-volume.md` |
| MF | Fichiers Macintosh, métadonnées | `how-it-works/macintosh-files.md` |
| NT | Transport, MacTCP | `how-it-works/transport.md` |
| MM | Mémoire | `how-it-works/memory.md` |

Prendre le numéro suivant du sujet (`ls docs/fr/notes/xx-*`). Un nouveau sujet ne se crée que si aucun ne convient ; il s'ajoute alors à ce tableau, à l'index des notes et à `scripts/check-docs.py` si besoin.

## Gabarit

Français, `docs/fr/notes/xx-nn-sujet.md` :

```markdown
# XX-NN · Titre

[English](../../en/notes/xx-nn-sujet.md)

Banc : Snow 85608d8, machine, mémoire, système. Statut : exécuté en émulation.

Corps : objet, méthode et commande exacte, résultats (tableaux), enseignements, limites.

## Révisions

| Date | Révision |
| --- | --- |
| 18 octobre 2026 | Rédaction. |
```

Anglais, même nom sous `docs/en/notes/`, avec `[Français](../../fr/notes/xx-nn-sujet.md)`, `Bench: …. Status: run in emulation.` et `## Revisions`, `| Date | Revision |`, `| 18 October 2026 | Written. |`.

## Contenu

- Un essai significatif donne : commande exacte, code de sortie, révision, machine émulée ou réelle, système, mémoire, résultat attendu, résultat observé. Ce qui n'a pas été exécuté est dit.
- Degré de certitude : constaté dans les sources, proposé, compilé, exécuté en émulation, validé sur matériel.
- Style d'un manuel technique : phrases complètes, ton neutre.

## Réviser une note

Une note peut être corrigée ou complétée. Chaque révision ajoute une ligne au tableau des révisions, avec la date et ce qui a changé. Un résultat qui remplace un autre se signale dans la note d'origine par un renvoi vers la nouvelle.

## Liens à mettre à jour

1. L'index `docs/{fr,en}/notes/README.md`, dans la section du sujet.
2. La section « Notes » de la page de fonctionnement du sujet, et le choix (section « Choix ») qu'elle justifie.
3. La case de la roadmap qu'elle prouve, le cas échéant.

Tout dans les deux langues, puis `python3 -I scripts/check-docs.py` doit passer.
