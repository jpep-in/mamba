# Interface du système de fichiers externe sous System 6

Note d'interface M0, ouverte le 16 octobre 2026. Elle consigne ce qui est **constaté** sur le banc Snow, ce qui est **déduit** du code observé et ce qui reste **à vérifier**. Inside Macintosh IV-182 renvoie à un document Apple séparé, introuvable à ce jour ; cette note le remplace progressivement par l'observation.

## Banc et méthode

Snow v1.5.0 piloté par [snow-runner](../../tools/snow-runner/README.md), Mac Plus (ROM v3 `4D1F8172`) et SE, 4 Mo, image `boot608.hda` sans Responder ; `SysEnvirons` y annonce le système `$0607`. [MambaTest](../../src/mambatest/MambaTest.c) écrit son diagnostic sur le port modem ; [scripts/banc-snow.sh](../../scripts/banc-snow.sh) l'installe comme Finder et accepte `MAMBA_RETIRER` pour retirer des fichiers du Dossier Système. Les points d'arrêt traceurs (`--break`, `--watch`) relèvent registres, bloc pointé par A0 et sommet de pile, puis reprennent l'exécution ; `--dump` vide une zone mémoire, désassemblée avec `m68k-apple-macos-objdump -b binary -m m68k:68000`.

Commande type de l'observation du crochet :

```bash
scripts/banc-snow.sh build/retro68/MambaTest.bin --floppy build/snow/banc/non-mac-800k.dsk --floppy-after attente-disquette --break 3F8482
```

L'image de disquette est un fichier de 819 200 octets nuls (`head -c 819200 /dev/zero`).

## Constats

| Sujet | Observation | Statut |
| --- | --- | --- |
| Valeur initiale | La ROM écrit `$FFFFFFFF` dans `ToExtFS` (`$3F2`) au démarrage (accès en `$0040035C`) | Constaté |
| Sans système externe | Sans le fichier AppleShare, `ToExtFS` reste `$FFFFFFFF` et `.AFPTranslator` est absent | Constaté |
| Installation par AppleShare | Avec AppleShare, `ToExtFS` = `$003F8482`, dans une zone réservée en haut de mémoire : `BufPtr` passe de `$3FA700` à `$3F7E82` (10 366 octets). Deux accès consécutifs à `$3F2` pendant le chargement des INIT (`$20970`, `$20974`, `A2 = $003F8482`) : lecture de l'ancienne valeur puis écriture | Constaté ; le chaînage à l'ancienne valeur est déduit |
| Lecture à chaque appel | Code de System 6 en RAM, tas système, `$E1CE`–`$E258` : relit `ToExtFS` à chaque requête du File Manager (252 accès pendant un essai) | Constaté |
| Condition « aucun système » | `move.l $3F2,D2 ; ble` : une valeur nulle ou négative signifie qu'aucun système externe n'est installé | Constaté dans le code désassemblé |
| Requête courante | A0 = `FSQHead` (`$362`) ; le code exige `qType` = 5 à l'offset 4 | Constaté dans le code désassemblé |
| Crochet chaîné interne | Avant `ToExtFS`, le même code appelle une adresse stockée en `$E1CA` si elle est positive ; elle valait `$FFFFFFFF` | Constaté ; rôle à établir |
| Disque non Macintosh | Si HFS renvoie `noMacDskErr` (-57), `ToExtFS` est appelé avec `D0 = extFSErr` (-58) et `$3EE` remis à zéro ; si `D0` revient à -58, l'erreur -57 est restaurée | Constaté dans le code ; vérifié par l'appel ci-dessous |
| `_Close` externe | Si le résultat vaut -58 et `ioTrap` = `$A001` (`_Close`), `ToExtFS` est appelé ; une réponse -124 (`volGoneErr`) mène à un traitement du FCB (`FCBSPtr` + `ioRefNum`) | Constaté dans le code, non exécuté |
| Appel réel observé | `PBMountVol` du lecteur 1 contenant une disquette de zéros : entrée en `$3F8482` avec `D0 = -58`, A0 = bloc (`qType` 5, `ioTrap` `$A00F`, `ioCmdAddr` `$00402E4C` en ROM, `ioResult` 1, `ioVRefNum` 1), retour vers `$E202`, A7 = `$3F7032`. AppleShare décline (-58) ; l'application reçoit -57 | Constaté |
| Pile pendant l'appel | A7 se trouve en haut de mémoire (`$3F7032`), pas sur la pile de l'application : le File Manager travaille sur sa propre pile | Constaté ; taille disponible à mesurer |
| Appels sans effet sur le crochet | Volume inexistant (-35), fichier absent (-43), `PBMountVol` sur lecteur vide (-65), `PBHGetVolParms` sur le volume local (-50, avec ou sans AppleShare) : aucun passage en `$3F8482` | Constaté |

## Conséquences pour Mamba

- Installer Mamba en chaînant l'ancienne valeur de `ToExtFS`, et rendre la main avec `D0 = extFSErr` pour toute requête qui ne le concerne pas, comme le fait AppleShare.
- Le code appelé tourne sur la pile du File Manager et à l'intérieur de son traitement de file : aucune réentrée dans le File Manager, aucune allocation du Memory Manager.
- La résidence d'AppleShare au-dessus de `BufPtr` est un modèle à évaluer pour le code résident de Mamba, le tas système n'ayant que 16 à 19 Ko libres.

## À vérifier

- Chemin d'appel pour un volume dont `vcbFSID` est non nul : c'est le cas central de Mamba, non couvert par le code observé ; il passe probablement par une autre partie du File Manager (ROM).
- Rôle de `$3EE`, du crochet interne en `$E1CA`, et origine exacte du code en `$E1CE` (ressource du fichier System).
- Registres préservés attendus, traitement asynchrone (`ioResult` positif, fin de commande) et différences sur System 6.0.7 réel, SE/30 et System 7.
