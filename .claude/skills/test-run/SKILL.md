---
name: test-run
description: Mène un essai de Mamba sous l'émulateur Snow (banc simple, matrice des systèmes, banc réseau, vrai Finder) et en consigne le résultat. À employer pour vérifier un changement de l'extension ou de MambaTest, mesurer un comportement, ou reproduire un défaut.
---

# Essai sous Snow

La description complète du banc est dans `docs/fr/contributing/test-bench.md`.

## Avant

- Aucun émulateur ne doit tourner sur les images visées : `pgrep -fl snow-runner`.
- Construire : `cmake --build build/retro68`. Tests purs : `tests/host/run.sh`.

## Choisir l'essai

| But | Commande |
| --- | --- |
| Volume en mémoire, contrat du File Manager | `scripts/snow-bench.sh` (MambaTrace par `MAMBA_EXTENSIONS`) |
| Non-régression des systèmes | `scripts/snow-matrix.sh` : six cases, résumé par case |
| Réseau et volume SMB, profil de diagnostic | `scripts/network-bench.sh` puis `MAMBA_MACHINE=SE30` |
| Profil de production | `MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh` |
| Vrai Finder | `MAMBA_FINDER=1 scripts/network-bench.sh` avec `--double-click`, `--screenshot-at` |

Le shell de l'outil Bash est zsh : pour une boucle qui découpe des mots, lancer `bash -c '…'`.

## Pendant

- Le relais de `network-bench.sh` expose le Samba témoin au réseau local : il s'arrête avec le script, ne jamais le relancer à part sans raison.
- Ne jamais modifier une image ouverte par un émulateur ; snow-runner n'attache que des copies.
- Lire le rapport : `LC_ALL=C grep -aE "^summary|^FAIL" <journal>`. Les captures sont dans `build/snow/bench/run/`.

## Après

Consigner l'essai s'il établit ou change un résultat (skill `doc-note`) : commande exacte, code de sortie, révision (`git rev-parse --short HEAD`), machine, système, mémoire, attendu, observé, et ce qui n'a pas été exécuté. Les durées sous Snow ne valent que pour comparer deux essais.
