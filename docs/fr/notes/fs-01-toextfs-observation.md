# FS-01 · Observation de `ToExtFS` sous System 6

[English](../../en/notes/fs-01-toextfs-observation.md)

Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, image « 6.0.8 » (`SysEnvirons` : `$0607`). Inside Macintosh IV-182 renvoie à un document Apple séparé, introuvable à ce jour ; cette note et la suivante le reconstituent par l'observation et par les sources d'époque. Statut : exécuté en émulation ; certaines conclusions sont déduites du code désassemblé, comme indiqué.

## Banc et méthode

Snow v1.5.0 piloté par [snow-runner](../../../tools/snow-runner/README.md), Mac Plus (ROM v3 `4D1F8172`) et SE, 4 Mo, image `boot608.hda` sans Responder ; `SysEnvirons` y annonce le système `$0607`. [MambaTest](../../../src/test_app) écrit son diagnostic sur le port modem ; [scripts/snow-bench.sh](../../../scripts/snow-bench.sh) l'installe comme Finder et accepte `MAMBA_REMOVE` pour retirer des fichiers du System Folder. Les breakpoints traceurs (`--break`, `--watch`) relèvent registres, bloc pointé par A0 et sommet de pile, puis reprennent l'exécution ; `--dump` vide une zone mémoire, désassemblée avec `m68k-apple-macos-objdump -b binary -m m68k:68000`.

Commande type de l'observation du hook :

```bash
scripts/snow-bench.sh build/retro68/MambaTest.bin --floppy build/snow/banc/non-mac-800k.dsk --floppy-after attente-disquette --break 3F8482
```

L'image de disquette est un fichier de 819 200 octets nuls (`head -c 819200 /dev/zero`).

## Constats

| Sujet | Observation | Statut |
| --- | --- | --- |
| Valeur initiale | La ROM écrit `$FFFFFFFF` dans `ToExtFS` (`$3F2`) au démarrage (accès en `$0040035C`) | Constaté |
| Sans external file system | Sans le fichier AppleShare, `ToExtFS` reste `$FFFFFFFF` et `.AFPTranslator` est absent | Constaté |
| Installation par AppleShare | Avec AppleShare, `ToExtFS` = `$003F8482`, dans une zone réservée en haut de mémoire : `BufPtr` passe de `$3FA700` à `$3F7E82` (10 366 octets). Deux accès consécutifs à `$3F2` pendant le chargement des INIT (`$20970`, `$20974`, `A2 = $003F8482`) : lecture de l'ancienne valeur puis écriture | Constaté ; le chaînage à l'ancienne valeur est déduit |
| Lecture à chaque appel | Code de System 6 en RAM, system heap, `$E1CE`–`$E258` : relit `ToExtFS` à chaque requête du File Manager (252 accès pendant un essai) | Constaté |
| Condition « aucun système » | `move.l $3F2,D2 ; ble` : une valeur nulle ou négative signifie qu'aucun external file system n'est installé | Constaté dans le code désassemblé |
| Requête courante | A0 = `FSQHead` (`$362`) ; le code exige `qType` = 5 à l'offset 4 | Constaté dans le code désassemblé |
| Hook chaîné interne | Avant `ToExtFS`, le même code appelle une adresse stockée en `$E1CA` si elle est positive ; elle valait `$FFFFFFFF` | Constaté ; rôle à établir |
| Disque non Macintosh | Si HFS renvoie `noMacDskErr` (-57), `ToExtFS` est appelé avec `D0 = extFSErr` (-58) et `$3EE` remis à zéro ; si `D0` revient à -58, l'erreur -57 est restaurée | Constaté dans le code ; vérifié par l'appel ci-dessous |
| `_Close` externe | Si le résultat vaut -58 et `ioTrap` = `$A001` (`_Close`), `ToExtFS` est appelé ; une réponse -124 (`volGoneErr`) mène à un traitement du FCB (`FCBSPtr` + `ioRefNum`) | Constaté dans le code, non exécuté |
| Appel réel observé | `PBMountVol` du drive 1 contenant une disquette de zéros : entrée en `$3F8482` avec `D0 = -58`, A0 = bloc (`qType` 5, `ioTrap` `$A00F`, `ioCmdAddr` `$00402E4C` en ROM, `ioResult` 1, `ioVRefNum` 1), retour vers `$E202`, A7 = `$3F7032`. AppleShare décline (-58) ; l'application reçoit -57 | Constaté |
| Pile pendant l'appel | A7 se trouve en haut de mémoire (`$3F7032`), pas sur la pile de l'application : le File Manager travaille sur sa propre pile | Constaté ; taille disponible à mesurer |
| Appels sans effet sur le hook | Volume inexistant (-35), fichier absent (-43), `PBMountVol` sur drive vide (-65), `PBHGetVolParms` sur le volume local (-50, avec ou sans AppleShare) : aucun passage en `$3F8482` | Constaté |

## Volume externe réclamé : MambaTrace

[MambaTrace](../../../src/extension), extension de 5,1 Ko, se chaîne à `ToExtFS` au démarrage, note chaque appel et réclame la disquette dont le bloc 0 commence par `MAMBA-DISQUE`. Il lit ce bloc par le driver du drive, puis insère un VCB préparé d'avance : volume « Mamba », `vRefNum` -77, `vcbFSID` `'MM'`, verrouillé. Toute autre requête sur ce volume reçoit `extFSErr`. Le journal est publié dans `vcbFndrInfo` et relu par MambaTest.

```bash
MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/snow-bench.sh build/retro68/MambaTest.bin --floppy build/snow/banc/disque-mamba-800k.dsk --floppy-after attente-disquette
```

La disquette est un fichier de 819 200 octets commençant par `MAMBA-DISQUE`, le reste à zéro. Constaté le 16 octobre 2026, sur Plus, sans AppleShare (ancien hook `$FFFFFFFF`) :

| Appel de l'application | Arrivée dans le hook | Retour à l'application |
| --- | --- | --- |
| `PBMountVol` drive 1 | `_MountVol` (`$A00F`), `D0` = -58, retour `$E202` (code System 6 en RAM) ; réclamé | `noErr` ; le VCB est dans la VCB queue |
| `PBHGetVInfo` sur -77 | **aucune** : le File Manager répond depuis le VCB | `noErr` |
| `PBHGetVolParms` sur -77 | **aucune** | `paramErr` (-50) : appel absent sans le patch d'AppleShare (IM V-386) |
| `PBGetCatInfo` index 1, dossier 2 | `_HFSDispatch` (`$A260`), **`D0` = 9, le selector**, retour `$00402A26` (ROM) | -58, notre réponse inchangée |
| `PBHOpen` « Lisez-moi » | `$A200`, `D0` = -58, retour `$00402A26`, nom présent dans le bloc | -58 |
| `PBFlushVol` | `$A013`, `D0` = -58, retour `$00402A26` | -58 |
| `PBUnmountVol` | `$A00E`, `D0` = -58, retour `$00402A26` | -58 ; le VCB reste en file |

Dans tous les cas, A0 désigne le bloc de l'appelant : `qType` 5, `ioResult` 1 (en cours), `ioVRefNum` tel que passé (-77).

Enseignements :
- Les requêtes visant un volume externe passent par un point commun de la ROM (retour `$00402A26`), distinct du code System 6 en RAM qui ne traite que le montage d'un disque non Macintosh et la fermeture.
- `D0` porte -58 pour les traps ordinaires et le **selector** pour `_HFSDispatch` : l'external file system doit décoder les deux.
- Certaines requêtes ne lui parviennent pas : `GetVInfo` est servi depuis le VCB. Les champs du VCB (nombre de fichiers, blocs, dates, attributs) font donc partie de l'interface.
- Le résultat rendu dans `D0` parvient tel quel à l'application, pour les appels synchrones observés.

## Conséquences pour Mamba

- Installer Mamba en chaînant l'ancienne valeur de `ToExtFS`, et rendre la main avec `D0 = extFSErr` pour toute requête qui ne le concerne pas, comme le fait AppleShare.
- Le code appelé tourne sur la pile du File Manager et à l'intérieur de son traitement de file : aucune réentrée dans le File Manager, aucune allocation du Memory Manager.
- La résidence d'AppleShare au-dessus de `BufPtr` est un modèle à évaluer pour le code résident de Mamba, le system heap n'ayant que 16 à 19 Ko libres.

## À vérifier

- Code de la ROM autour de `$00402A26` : table de répartition, registres transmis en plus de D0 et A0, traitement d'un résultat différent de -58.
- Appels asynchrones : provoquer le repli (requêtes en file derrière l'appel différé), essayer une attente pendant que le Finder copie un fichier local, vérifier le dispatch et `$402A26` sur les ROM SE/30 et System 6.0.7.
- Coexistence avec un volume AFP réellement monté par AppleShare (serveur Netatalk) pendant que le volume Mamba est servi.
- Appels non transmis : liste complète de ce que le File Manager sert lui-même depuis le VCB ou les FCB.
- Rôle de `$3EE`, du hook interne en `$E1CA`, et origine exacte du code en `$E1CE` (ressource du fichier System).
- Registres préservés attendus et différences sur System 6.0.7 réel, SE/30 et System 7.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code FS-01 ; liens et noms de fichiers mis à jour. |
