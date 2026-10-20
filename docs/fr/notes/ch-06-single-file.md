# CH-06 · Extension et entrée du Chooser dans un seul fichier

[English](../../en/notes/ch-06-single-file.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8 et 7.0.1, Samba 4.19 témoin, profil de production. Révision de base `81523f7`. Statut : exécuté en émulation ; fusion adoptée dans la construction (`Mamba.bin`).

## Objet

Mamba se livre en deux fichiers : l'extension « Mamba » (`INIT`) et l'entrée « MambaChooser » (`RDEV`). Le système n'impose pas cette séparation : au démarrage, il exécute les ressources `INIT` des fichiers de type `INIT`, mais aussi `RDEV` et `cdev`, comme le fait AppleShare. Cette note mesure un fichier unique de type `RDEV` contre les deux fichiers.

## Fichier unique

Les ressources des deux fichiers ne se recouvrent que par `'vers'` 1, identique. Le fichier unique se construit avec Rez, en copiant les ressources de l'extension dans l'entrée du Chooser :

```bash
cd build/retro68 && ../../../Retro68-build/toolchain/bin/Rez -I../../../Retro68-build/toolchain/RIncludes -I. ../../src/chooser/mamba_chooser.r --copy Mamba.bin -o MambaMerged.bin -t RDEV -c Mmbc
```

Il contient `INIT` 128, `sysz` 0, `PACK` -4096, les dialogues, le bundle et `'vers'` 1 : 212,6 Ko.

## Mesures

```bash
MAMBA_INIT=build/retro68/MambaMerged.bin MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

| Essai | Deux fichiers | Fichier unique |
| --- | --- | --- |
| Plus, 6.0.8 : system heap libre au démarrage | 11 300 octets | 11 300 octets |
| Plus : après l'ouverture de MacTCP ; après la libération du bloc | 9 176 ; 136 120 octets | 9 176 ; 136 120 octets |
| SE/30, 6.0.8 : au démarrage ; après MacTCP | 18 476 ; 424 octets | 18 476 ; 424 octets |
| SE/30, 7.0.1, rangé dans Extensions : au démarrage | 109 328 octets | 109 328 octets |
| Banc de production, Plus et SE/30 sous 6.0.8 | 79 contrôles sur 79 | 79 contrôles sur 79 |
| Banc de production, SE/30 sous 7.0.1 | 79 contrôles sur 79 | 79 contrôles sur 79 |
| Chooser du Plus : icône du fichier unique, connexion, « temoin » monté et enregistré | constaté | constaté |

Le fichier unique ne change ni la mémoire, ni le chargement, ni l'entrée du Chooser. Le `sysz` est honoré de même dans un fichier `RDEV`.

**Échec intermittent sans lien.** Un passage de la SE/30 avec le fichier unique a échoué sur la lecture de 64 Ko en un seul `FSRead` : la seconde des deux requêtes READ envoyées ensemble est restée sans réponse pendant 15 secondes, et la connexion a été déclarée perdue. Six passages suivants, trois par configuration, ont réussi. Le défaut relève des READ envoyés ensemble ([SM-11](sm-11-read-throughput.md)), pas de la fusion ; sa cause n'est pas établie.

## Limites

- Non essayé sous 7.5.3 ni sur matériel.
- Le nom du fichier unique sert d'étiquette dans le Chooser : il s'appellerait « Mamba ».

## Révisions

| Date | Révision |
| --- | --- |
| 20 octobre 2026 | Rédaction. |
| 20 octobre 2026 | Fusion adoptée : `Mamba.bin` est le fichier unique livré. Construction `ce1af91` vérifiée : 79 contrôles sur 79 sur Plus et SE/30 ; icône « Mamba » dans le Chooser du Plus, « temoin » monté. |
| 21 octobre 2026 | Correction : depuis `50738ff`, la cible de production s'appelle `MambaInit`, mais `mamba_init.r` lisait encore `Mamba.flt`. `Mamba.bin` embarquait donc un INIT figé construit à `81523f7`, sans `f493401` ; la vérification de `ce1af91` porte sur ce code-là. `mamba_init.r` lit désormais `MambaInit.flt` : construction corrigée, 79 contrôles sur 79 sur le Plus sous 6.0.8 ; SE/30 non repassée. |
