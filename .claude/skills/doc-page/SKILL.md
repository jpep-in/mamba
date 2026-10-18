---
name: doc-page
description: Rédige ou met à jour une page de la documentation de Mamba (fonctionnement, guide d'utilisation, contribution, roadmap, index) en français et en anglais, selon la structure et le style du projet. À employer quand le code change un comportement décrit, quand un choix de conception est fait, ou pour toute page de docs/.
---

# Page de documentation de Mamba

## Où écrire

| Contenu | Page |
| --- | --- |
| Fonctionnement d'un composant, ses choix et ses limites | `docs/{fr,en}/how-it-works/<composant>.md` |
| Utilisation de l'extension | `docs/{fr,en}/user-guide.md` |
| Construction, banc d'essai, méthode | `docs/{fr,en}/contributing/` |
| Avancement, prochaines étapes, décisions en attente | `docs/{fr,en}/roadmap.md` |
| Mesure ou expérience | une note : skill `doc-note` |

## Structure d'une page de fonctionnement

1. Titre, puis lien vers la traduction en troisième ligne.
2. Un paragraphe d'introduction : le rôle du composant.
3. `## Notions du Macintosh` / `## Macintosh concepts` : seulement les mécanismes du système qui expliquent la conception, avec le vocabulaire et les pages d'Inside Macintosh déjà vérifiées dans une note.
4. `## Conception de Mamba` / `## Mamba's design` : le fonctionnement actuel, avec liens vers les sources. Un diagramme Mermaid quand un enchaînement d'appels ou une structure le demande.
5. `## Choix` / `## Choices` : chaque choix en un paragraphe : décision, raison, note qui contient la mesure, ce qui conduirait à le réexaminer.
6. `## Limites` / `## Limits`.
7. `## Notes` : les notes du sujet, avec leur code et une ligne d'objet.

## Règles

- Style d'un manuel technique : ton neutre, phrases complètes, intitulés qui nomment leur sujet. Pas de formules lapidaires ni d'intitulés de remplissage.
- Termes Apple tels qu'Inside Macintosh les emploie (hook, parameter block, VCB, system heap…), sans traduction.
- Un chiffre mesuré n'apparaît que dans sa note et dans la page de fonctionnement qui l'emploie ; ailleurs, en parler qualitativement et renvoyer à cette page.
- La page française et la page anglaise ont les mêmes titres, les mêmes tableaux, les mêmes blocs de code et les mêmes liens, dans le même ordre.
- Ne décrire que ce qui est vrai et vérifié ; dire ce qui n'a pas été essayé.

Terminer par `python3 -I scripts/check-docs.py`.
