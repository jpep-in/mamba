# Interface de l'external file system sous System 6

Note d'interface M0, ouverte le 16 octobre 2026. Elle consigne ce qui est **constaté** sur le banc Snow, ce qui est **déduit** du code observé et ce qui reste **à vérifier**. Inside Macintosh IV-182 renvoie à un document Apple séparé, introuvable à ce jour ; cette note le reconstitue par l'observation et par les sources d'époque.

## Banc et méthode

Snow v1.5.0 piloté par [snow-runner](../../tools/snow-runner/README.md), Mac Plus (ROM v3 `4D1F8172`) et SE, 4 Mo, image `boot608.hda` sans Responder ; `SysEnvirons` y annonce le système `$0607`. [MambaTest](../../src/mambatest/MambaTest.c) écrit son diagnostic sur le port modem ; [scripts/banc-snow.sh](../../scripts/banc-snow.sh) l'installe comme Finder et accepte `MAMBA_RETIRER` pour retirer des fichiers du System Folder. Les breakpoints traceurs (`--break`, `--watch`) relèvent registres, bloc pointé par A0 et sommet de pile, puis reprennent l'exécution ; `--dump` vide une zone mémoire, désassemblée avec `m68k-apple-macos-objdump -b binary -m m68k:68000`.

Commande type de l'observation du hook :

```bash
scripts/banc-snow.sh build/retro68/MambaTest.bin --floppy build/snow/banc/non-mac-800k.dsk --floppy-after attente-disquette --break 3F8482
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

[MambaTrace](../../src/mambatrace/MambaTrace.c), extension de 5,1 Ko, se chaîne à `ToExtFS` au démarrage, note chaque appel et réclame la disquette dont le bloc 0 commence par `MAMBA-DISQUE`. Il lit ce bloc par le driver du drive, puis insère un VCB préparé d'avance : volume « Mamba », `vRefNum` -77, `vcbFSID` `'MM'`, verrouillé. Toute autre requête sur ce volume reçoit `extFSErr`. Le journal est publié dans `vcbFndrInfo` et relu par MambaTest.

```bash
MAMBA_RETIRER=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/banc-snow.sh build/retro68/MambaTest.bin --floppy build/snow/banc/disque-mamba-800k.dsk --floppy-after attente-disquette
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

## Contrat d'après les sources d'époque

Lu le 16 octobre 2026, en lecture seule et sans reprise de code : sources ROM SuperMario du 9 février 1994 (`reference/supermario` d'Okapia, code Apple sans licence) et Inside Macintosh II, « Using an External File System » (II-128 à II-129). La ROM de 1994 est postérieure à celle du Plus ; ses commentaires décrivent toutefois un contrat stable depuis 1985-1987.

- **Point d'appel** (`OS/HFS/TFS.a`, `cd_CkExtFS`) : dans **`CmdDone`**, si le résultat vaut `ExtFSErr`, ou `NoMacDskErr` pour `_MountVol` après remise à zéro de `ReqstVol` (`$3EE`). Le hook est appelé par `jsr` : l'adresse de retour est la suite de CmdDone, qui poste ensuite `D0` dans `ioResult`, retire la requête de la file et appelle la completion routine. Le code System 6 en `$E1CE` est un remplacement de ce passage.
- **Entrées** (`OS/HFS/FileMgrHooks.a`, `ExtFSHookPatch`) : `D0.w` = `ExtFSErr` ou selector pour `$Ax60`, A0 = bloc de l'appelant, **D1 = FCB libre préparé par le File Manager, pour `Open` seulement**, A3 = WDCB éventuel. Le mot `ioTrap` est restauré avant l'appel.
- **Registres** : d'après le chapitre 21 non publié d'Inside Macintosh IV cité par ce commentaire, un external file system ne peut modifier que **D1, D2, A0 et A1**.
- **Résultat** : 0 si l'appel est traité, `ExtFSErr` s'il ne l'est pas ; une autre erreur est rendue telle quelle.
- **Drives** : `FindDrive` (`OS/HFS/TFSVOL.a`) renvoie `ExtFSErr` quand **`dQFSID`** est non nul ; Inside Macintosh II demande à l'external file system d'inscrire ses drives dans la drive queue. `MountVol` sur un tel drive arrive donc au hook sans que HFS lise le disque ni alloue de VCB.
- **Structures** (IM II) : l'external file system fournit son VCB, chaîné à la VCB queue, et un FCB par access path ; `SetVol`, `GetVol` et `GetVolInfo` sont servis par le File Manager.
- **Asynchrone et réentrance** (`FileMgrHooks.a`) : pour un appel async, AppleShare mémorise l'adresse de retour, retire le bloc de la file, libère `FSBusy`, puis saute plus tard à l'adresse mémorisée. CmdDone doit donc rester réentrant.

### Montage, ouverture et refnums

Lu dans `TFSVOL.a`, `TFSDIR1.a`, `TFSDIR3.a` et `TFSRFN2.a` (SuperMario, 1994) :

- **`FindDrive`** : renvoie `ExtFSErr` si `dQFSID` du drive est non nul (modification du 1er juin 1983, donc antérieure aux ROM du Plus). `MountVol` part alors dans CmdDone sans lire le disque ni allouer de VCB.
- **Volume ciblé** : la résolution du volume (`DtrmVol`) et celle d'un refnum (`RfNCall`) rangent le VCB dans **`ReqstVol`** (`$3EE`) ; `CkExtFS` renvoie `ExtFSErr` si `vcbFSID` est non nul, et `ExtOffLinCk` renvoie `VolOffLinErr` si `vcbDrvNum` vaut 0. L'external file system reconnaît donc ses requêtes par `ReqstVol` = son VCB. Pour `MountVol`, `ReqstVol` est remis à zéro et le drive se lit dans `ioVRefNum`.
- **Refnum valide** (`CkFileRfn`) : (numéro mod `FSFCBLen`) = 2, numéro inférieur à la longueur du tampon de FCB, `fcbFlNum` non nul ; sinon `rfNumErr` ou `fnOpnErr`, sans appel à l'external file system.
- **`Open`** (`FileOpen`) : le File Manager choisit un FCB libre (sinon `tmfoErr`), écrit son offset dans `ioRefNum` et son adresse dans D1, puis cherche le fichier. Pour un volume externe, il **remet `ioRefNum` à zéro** (`OpnErrExit`) avant CmdDone : l'external file system écrit `ioRefNum` = D1 − `FCBSPtr` et remplit le FCB, déjà mis à zéro au moins dans la ROM de 1994.
- **Volume protégé** : `Open` en écriture réussit sur un volume HFS verrouillé, l'erreur n'arrivant qu'à l'écriture. Mamba refuse plus tôt (`wPrErr` dès l'ouverture en écriture), choix assumé pour un volume en lecture seule.

## M1 : volume en mémoire servi en lecture seule

Constaté le 16 octobre 2026 sous Snow, Mac Plus, image « 6.0.8 » (`SysEnvirons` : `$0607`), sans AppleShare :

```bash
MAMBA_RETIRER=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/banc-snow.sh
```

[MambaTrace](../../src/mambatrace/MambaTrace.c) inscrit au démarrage le drive 9, sans driver, avec `dQFSID` = `'MM'`, et se chaîne à `ToExtFS`. `PBMountVol` sur ce drive monte le volume « Mamba » (`vRefNum` -77) sans aucune lecture. Les requêtes sont reconnues par `ReqstVol`, et `Open` remplit le FCB passé dans D1. Les 13 contrôles de MambaTest passent :

| Contrôle | Résultat |
| --- | --- |
| Racine, `GetCatInfo` index -1 | dossier, 1 fichier, parent 1, nom « Mamba » |
| Fichier, `GetCatInfo` index 1 ; index 2 | « Lisez-moi », `TEXT`/`ttxt`, 2 000 octets ; `fnfErr` |
| Ouverture en écriture, création | `wPrErr` (-44) |
| Ouverture en lecture, `GetEOF` | `noErr`, `ioRefNum` 378, EOF 2 000 |
| Lecture par blocs de 300 jusqu'à `eofErr` | 2 000 octets, `cksum` 1511323050 identique à l'attendu |
| Lecture de 10 octets à 1234 | contenu et `ioPosOffset` 1244 exacts |
| Écriture | `wPrErr` (-44) |
| Démontage avec fichier ouvert | `fBsyErr` (-47) |
| Fermeture, puis démontage | `noErr` ; le VCB quitte la file |

Observations tirées du journal :
- `MountVol` arrive par la ROM (retour `$00402A26`), comme les autres requêtes, et non plus par le code System 6 en RAM.
- **Le démontage refusé n'atteint pas l'external file system** : le File Manager constate lui-même le fichier ouvert.
- `Close` arrive par le code System 6 en RAM (retour `$E21C`), branche `_Close` de CmdDone.
- `GetEOF`, `Read`, `Write` et `Close` portent `ioVRefNum` 0 : seul `ReqstVol`, rempli d'après le FCB, désigne le volume.

Limites : mode « nouvelle ligne » de `Read` ignoré, aucun appel asynchrone essayé (fait depuis : [appel asynchrone](#appel-asynchrone-et-cmddone-différé)), aucune désinstallation de l'extension, Finder et applications tierces non essayés.

## Finder réel

### Ce que disent les sources

- **`OpenWD`** (`TFSVOL.a`, `OpenWDTrap`) passe par `FndFilName` : sur un volume externe, la requête arrive au hook avec `ExtFSErr` (selector 1 de `_HFSDispatch`). Pour la racine, HFS rend le `vRefNum` du volume sans créer de WDCB ; MambaTrace fait de même. `CloseWD` et `GetWDInfo` renvoient `ExtFSErr` quand le WDCB vise un volume à `vcbFSID` non nul, avec `ReqstVol` rempli et D1 sur le WDCB.
- **Fichier Desktop** (Inside Macintosh IV-243) : sur un volume hiérarchique, le Finder garde dans le fichier de ressources « Desktop » la liste des applications et les commentaires ; le reste vient du File Manager.

### Constaté sous Snow

Le 16 octobre 2026, Plus, image « 6.0.8 », sans AppleShare, vrai Finder, journal lu depuis l'hôte :

```bash
MAMBA_RETIRER=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=30 scripts/banc-snow.sh --finder --dump-deref 3F2,-4,FD0
```

```bash
python3 -I scripts/journal-mambatrace.py build/snow/banc/execution/memoire-deref-0003F2.bin
```

MambaTrace monte le volume depuis son INIT au démarrage (`PBMountVol` hors du hook). Trois versions successives du volume :

| Volume servi | Requêtes du Finder | Résultat |
| --- | --- | --- |
| Sans fichier Desktop | `FlushVol` ×3 ; `OpenRF` « Desktop » (-43) ; `RstFilLock` et `Delete` « Desktop » (-44) ; `OpenRF` (-43) ; `Create` « Desktop » (-44) | Alerte « Please unlock the disk "Mamba" and try again. The desktop file couldn't be created. » |
| Desktop invisible, resource fork vide valide (286 octets) | `OpenRF`, `GetEOF`, `Read` ×2, `Close` | Alerte « The disk "Mamba" needs minor repairs. Do you want to repair it? » |
| Desktop dont la resource fork contient `STR ` 0 = « Finder 1.0 » (322 octets) | `OpenRF`, `GetEOF`, `Read` ×4 ; `GetFileInfo` par index : Desktop, Lisez-moi, puis -43 ; `SetEOF` et `Allocate` sur Desktop (-44) | **Icône « Mamba » sur le bureau, sans alerte** |

Le contenu retenu reprend la première ressource d'un Desktop créé par le Finder sur le startup volume (`STR ` 0 de 11 octets, « Finder 1.0 »). Ce Desktop contient aussi `APPL` 0, des `BNDL`, `FREF` et `ICN#` recopiés et une ressource de signature par application ; aucune n'est nécessaire pour l'affichage du volume.

Enseignements :
- Sur un volume verrouillé, le Finder de System 6 **exige** un fichier Desktop existant ; il ne le construit pas en mémoire. Il juge un fichier de ressources sans `STR ` 0 « à réparer ».
- Il **tente d'écrire** dans le Desktop (`SetEOF`, `Allocate`) et tolère `wPrErr`.
- Il énumère la racine par **`GetFileInfo` indexé** (`$A00C`), pas par `GetCatInfo`, tant que la fenêtre n'est pas ouverte.
- `FlushVol` arrive d'abord avec le numéro de drive (9) comme `vRefNum`.

### Fenêtre du volume et ouverture du témoin

snow-runner envoie désormais clics, doubles-clics et frappes à des instants de temps émulé (`--click`, `--double-click`, `--keys`, `--screenshot-at`). Constaté le 16 octobre 2026, même banc :

```bash
MAMBA_RETIRER=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=20 scripts/banc-snow.sh --finder --double-click 472,103,25000 --double-click 120,123,30000 --screenshot-at 29000 --screenshot-at 33000 --dump-deref 3F2,-4,FD0
```

| Action | Écran | Requêtes reçues par MambaTrace |
| --- | --- | --- |
| Frappe « Mamba » puis ⌘O sur le bureau | Ouvre le disque de démarrage, sélectionné par défaut : la frappe ne sélectionne pas l'icône au niveau du bureau | aucune |
| Double-clic sur l'icône « Mamba » | Fenêtre « Mamba » : « 1 item », cadenas, « 0K available », « Lisez-moi » avec une icône de document générique ; Desktop invisible | **aucune** |
| Frappe « L » puis ⌘O dans la fenêtre | Rien ne s'ouvre : la frappe ne sélectionne pas d'icône dans ce Finder | aucune |
| Double-clic sur « Lisez-moi » (créateur `ttxt`) | Alerte « The file "Lisez-moi" could not be opened/printed (the application is busy or missing) » | aucune |

Enseignements :
- Le Finder de System 6 **ne demande rien à l'ouverture de la fenêtre** : il réutilise l'énumération `GetFileInfo` faite au montage. Aucun `OpenWD`, aucun `GetCatInfo`.
- Il cherche l'application du document dans ses listes en mémoire (liste `APPL` des fichiers Desktop) sans interroger le volume.
- Sur ce Finder, sélectionner une icône par la frappe ne fonctionne pas ; la souris reste nécessaire, le clavier sert aux commandes (⌘O).

### Ouverture du témoin par TeachText

TeachText 1.2 (30 avril 1988, `APPL`/`ttxt`), extrait de l'image MacPack de l'utilisateur (`MacPack-20240825-RC1/boot.dsk`, `:Utilities:Text/PDF:TeachText:`) vers `build/snow/applications/`, hors Git, et installé à la racine du disque de démarrage par `MAMBA_APPLICATIONS`. Constaté le 16 octobre 2026 :

```bash
MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin MAMBA_RETIRER=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=25 scripts/banc-snow.sh --finder --double-click 472,103,25000 --double-click 120,123,30000 --click 113,167,38000 --click 149,219,44000 --screenshot-at 50000 --dump-deref 3F2,-4,FD0
```

| Étape | Requêtes au volume | Écran |
| --- | --- | --- |
| Double-clic sur « Lisez-moi » (Finder) | `FlushVol` ×2, `Close` du Desktop | Alerte du Finder « The document "Lisez-moi" is locked; you will not be able to save any changes. » |
| Lancement de TeachText | `GetFileInfo` « Lisez-moi » ; `Open` en écriture (-44) | Alerte de TeachText « This document or its disk is locked… » |
| Ouverture en lecture | `Open` (`ioRefNum` 378), `GetEOF`, **un seul `Read`** du fichier entier | Fenêtre « Lisez-moi » avec le texte du témoin |
| Ressources du document | `OpenRF`, `GetEOF` (0), `Close`, deux fois | — |

Le texte s'affiche correctement ; les fins de ligne LF du motif apparaissent comme des carrés, le Macintosh attendant CR. Le Finder ferme son fichier Desktop avant de lancer l'application, et tous les `Close` passent par le code System 6 en RAM (retour `$E21C`).

**M1 est donc constaté en émulation de bout en bout :** volume monté au démarrage, affiché et ouvert par le Finder, document lu par une application tierce de 1988 par les appels normaux du File Manager.

## Icône et informations du volume

**Source** : Inside Macintosh V-470 (Disk Driver). Le Finder demande l'icône d'un volume au **driver de son drive** par `Control` : `csCode` 21 renvoie un pointeur sur l'icône et le masque du support suivis d'une chaîne Pascal affichée après « Where: », `csCode` 22 l'icône du drive. Sans driver, le Finder affiche une disquette ; c'était le cas du drive 9 tant que `dQRefNum` valait 0.

**Mise en œuvre** : MambaTrace contient un driver `.Mamba` non relogeable, dans son code résident. L'en-tête (`drvrFlags` `$4C00` : `dNeedLock`, `dStatEnable`, `dCtlEnable`) et les retours suivent IM III-76 à 78 : `Open` et `Close` par `rts` ; `Prime`, `Control` et `Status` par `IODone` (`JIODone`, `$8FC`, A1 = DCE) sauf appel immédiat (`noQueueBit`, bit 9 de `ioTrap`). L'INIT crée le DCE en system heap, l'inscrit dans la première case libre de la unit table à partir de 12, ouvre le driver par son nom ; le drive 9 et le VCB pointent sur lui (référence -13 sur le banc). `Control` 21 et 22 rendent une icône originale de disque réseau, générée par [scripts/icone-mamba.py](../../scripts/icone-mamba.py), et la chaîne « Mamba ». `Prime` répond `readErr`, `Status` `statusErr`.

**Mémoire** : avec le driver, l'INIT atteint 13 Ko de code et 4,6 Ko de BSS. Sans demande, l'allocation du BSS a échoué : la relocation de Retro68 l'a alors placé à l'adresse 0, les globales ont écrasé la low memory et le Mac s'est arrêté sur « coprocessor not installed ». Le fichier de l'INIT porte désormais une ressource **`sysz`** (identifiant 0, un long : 32 Ko), que le chargeur d'extensions honore depuis janvier 1987 (`OS/StartMgr/Boot3.a` de SuperMario) ; `_start` refuse aussi de s'installer si le BSS n'est pas alloué.

**Constaté le 16 octobre 2026** (Snow, Plus, vrai Finder) : l'icône de disque réseau s'affiche sur le bureau ; Get Info montre « Kind: disk », « Size: 2,560 bytes used, 3K on disk, for 1 files », « Where: Mamba », dates du 16 octobre 2026 et case « Locked » cochée. Taille, nombre de fichiers et dates viennent du VCB (`vcbNmAlBlks`, `vcbFreeBks`, `vcbNmFls`, `vcbCrDate`, `vcbLsMod`). Les 15 contrôles de MambaTest passent.

## Appel asynchrone et CmdDone différé

**Sources** (lecture seule, sans reprise de code) : `OS/HFS/FileMgrHooks.a` de SuperMario, figure 1 du commentaire d'`ExtFSHookPatch`, et la suite de CmdDone en ROM du Plus (`$402A26`, désassemblée sous Snow).

- Le hook est appelé par `jsr` depuis CmdDone : **le sommet de pile est l'adresse de `CmdDone`**, sous lequel se trouve le contexte de l'appelant. Pour un appel `Async`, `ioResult` vaut déjà 1.
- Pour un appel async, AppleShare dépile cette adresse et la garde, puis rend la main par `rts`, ce qui ramène directement à l'**async context** (le dispatcher rend `noErr` à l'application, la requête restant en cours). Plus tard, la réponse réseau arrivée, il place le résultat dans `D0` et **saute** à l'adresse gardée.
- La suite `$402A26` n'utilise que `D0` : elle libère `FSBusy` (`$360`), retire la tête de `FSQHead` (`$362`), poste `ioResult`, appelle `ioCompletion` (A0 = bloc) puis lance la requête suivante et se termine par `rts`. Le saut doit donc se faire depuis un contexte qui accepte ce `rts` : MambaTrace le fait par `jsr` depuis une VBL task.
- AppleShare sort en plus le parameter block de la tête de la FSQueue et efface `FSBusy`, pour que le File Manager serve d'autres appels pendant l'attente. Plus tard, « after kindly making sure that the File System isn't busy », il saute à l'adresse gardée (`FileMgrHooks.a`, « Reentrancy »). Comme la suite `$402A26` retire `FSQHead`, le parameter block doit alors être revenu en tête de file.
- Dispatch de la ROM du Plus (`$402912`–`$402958`, désassemblé) : `FSBusy` est le mot de flags de l'en-tête de la FSQueue (`$360`, tête `$362`, queue `$366`). `FSQueue` y ajoute la requête par `Enqueue`, pose le bit 0 de `FSBusy` s'il était libre, puis appelle `ioCmdAddr` de `FSQHead` par `jsr`, avec A6 = pile HFS. La routine finit par CmdDone, qui rend la main par `rts` au dispatch.
- Vertical Retrace Manager (`OS/VerticalRetraceMgr.a`, `RunVBLs`) : `vblCount` est décrémenté à chaque tick ; à 0, la tâche est appelée, puis **sortie de la VBL queue** si elle a laissé `vblCount` à 0. Une tâche installée avec `vblCount` = 0 n'est donc pas dormante : son compteur passe à `$FFFF`. Avec `vblPhase` = 0, la version de 1994 garde `vblCount` tel quel (correctif `<C204>`). La ROM du Plus recalcule le compteur initial selon la phase : 45 et 56 ticks constatés pour 30 demandés.

**Mise en œuvre** :
- **Mise en attente.** Pour un `Read` dont `ioTrap` porte le bit `Async` (`$0400`), MambaTrace copie les données tout de suite, garde le résultat et rend 2 au code d'assemblage du hook. Celui-ci met 0 dans le `D0` sauvé, restaure les registres, dépile l'adresse de CmdDone dans `mamba_cmddone` et fait `rts`.
- **Libération du File Manager.** Juste avant, interruptions masquées, si le parameter block est seul dans la FSQueue, MambaTrace le sort de la file et met `FSBusy` à 0. Sinon, il garde le File Manager occupé : personne ne lancerait les requêtes suivantes avant le prochain appel.
- **Réveil unique.** Une VBL task est installée pour ce seul réveil (`VInstall`, puis `vblCount` reposé à 30 interruptions masquées) ; le système la retire ensuite.
- **File Manager libre au réveil.** MambaTrace remet le parameter block en tête, pose `FSBusy`, puis appelle l'adresse gardée par `jsr` avec `D0` = résultat.
- **File Manager occupé au réveil.** MambaTrace ajoute le parameter block en queue de FSQueue, avec `ioCmdAddr` = `mamba_cmd_stub`. Le File Manager le dispatche à son tour, sans réveil périodique, et le stub saute à l'adresse gardée.
- **Un seul appel différé à la fois** : un autre appel async arrivant pendant l'attente est servi aussitôt.
- La completion routine de l'application s'exécute au niveau d'interruption VBL, ou dans le dispatch du File Manager, comme toute fin d'E/S asynchrone.

**Constaté le 16 octobre 2026** (Snow, Plus, image « 6.0.8 », MambaTest, avec et sans AppleShare) :
- `PBReadAsync` de 100 octets rend `noErr` avec `ioResult` = 1.
- Pendant l'attente, `PBHGetVInfoSync` et `PBGetCatInfoSync` sur le startup volume aboutissent en 2 à 3 ticks, la lecture Mamba restant à 1. Un `GetEOF` synchrone et un second `PBReadAsync` sur Mamba sont servis aussitôt.
- L'attente est ensuite occupée par des appels locaux continus (48 à 72) : le réveil tombe pendant l'un d'eux, le parameter block passe par la FSQueue, et la lecture se termine après **32 ticks**, completion routine appelée une fois, données justes.
- Une seconde lecture async, attente au repos, prend le chemin direct : **30 à 31 ticks**.
- Compteurs du journal : 2 CmdDone différés, 2 parameter blocks sortis de la file, 1 remis en FSQueue. **36 contrôles** au total.
- Avant le correctif de la VBL task, la seconde lecture ne se terminait jamais ; avant le passage par la FSQueue, le réveil reporté de tick en tick avait atteint 155 ticks avec AppleShare.

**Essai rendu déterministe** (17 octobre 2026). Le contrôle « PB remis en tête ou en FSQueue » échouait par intermittence : environ une fois sur cinq, puis trois cases sur six de la matrice.
- **Cause** : sur ce banc, le driver SCSI de System 6 est synchrone et les lectures du cache se terminent pendant l'appel. Même avec deux lectures asynchrones locales toujours en file (1 840 en 30 ticks sur SE/30), le File Manager redevient libre entre deux appels. La branche prise au réveil dépend donc de l'instant.
- **Désormais**, les deux branches sont vérifiées séparément :
  - **File Manager libre** : attente au repos. Le parameter block est remis en tête : 1 CmdDone différé de plus, 1 bloc sorti de la file de plus, aucune remise en FSQueue.
  - **File Manager occupé, simulé** : MambaTest pose lui-même `FSBusy` ($360) entre 20 et 45 ticks, le réveil ayant lieu à 30. Le bloc doit être encore en file à 45 ticks. MambaTest relâche ensuite `FSBusy` et fait un `HGetVInfo` local : le File Manager dépile la FSQueue dans l'ordre, notre bloc d'abord. On vérifie : remise en FSQueue +1, completion routine appelée une fois, données justes.
  - Sous charge réelle, MambaTest ne vérifie plus que la fin de la lecture et ses données, et affiche la branche prise : libre dans 4 cases sur 6, occupé dans 2.
- **Matrice** (Plus et SE/30, sous 6.0.8, 6.0.7 et 7.0.1) : 53 contrôles sur 53 dans chaque case, plus quatre passages sur Plus 6.0.8 sans échec.

Limites :
- seul `Read` est différé, avec des données déjà copiées : le client réseau remplira le tampon au réveil ;
- aucune annulation ni délai maximal ;
- le repli « File Manager gardé occupé », quand d'autres requêtes attendent derrière, n'est pas provoqué par le banc ;
- le passage par la FSQueue n'est éprouvé que par simulation de `FSBusy` ; une charge réelle qui le garantisse demanderait un driver de disque asynchrone ;
- aucun essai avec le Finder pendant une attente, ni sous System 6.0.7.

## Uninstall et coexistence avec AppleShare

**Sources** (lecture seule) :
- `OS/HFS/FileMgrHooks.a` : la chaîne des external file systems n'admet qu'une adresse au sommet de la pile. Un hook qui appelle le précédent par `bsr` « casse le système » ; il faut lui **sauter** dessus avec la pile intacte. MambaTrace le fait depuis le début : il écrit l'ancien hook dans une case sous ses registres, les restaure, puis `rts`.
- `OS/NetBoot/NetBootUtil.a` et `BootUtils.a` : le **NetBoot AppleTalk de la ROM** (1989, démarrage réseau par DDP ; sans rapport avec le NetBoot IP de Mac OS 9 et Mac OS X Server) pose un hook `ToExtFS` provisoire pendant le boot, `myExtFSFilter`, qui n'attend que le `MountVol` du drive 4. Le volume monté, il se unhook en recopiant l'ancienne valeur dans `ToExtFS`, sans vérifier qu'il est en tête de chaîne : c'est sûr pendant le boot seulement. Aucun mécanisme du système ne sort un hook du milieu de la chaîne : chaque hook ne connaît que son prédécesseur.

**Ordre d'installation constaté** : avec AppleShare présent dans le System Folder, `ToExtFS` vaut `$3F8482` avant MambaTrace (code d'AppleShare au-dessus de `BufPtr`). MambaTrace s'installe donc au-dessus d'AppleShare, et les contrôles M1 passent avec AppleShare dans la chaîne.

**Mise en œuvre de l'uninstall** (proposé puis exécuté en émulation) : `Control` du driver `.Mamba` avec `csCode` 128 (`kMambaCsUninstall`, MambaTrace.h).
- Il est refusé avec `fBsyErr` si le volume est monté ou si un CmdDone est en attente.
- Sinon, le drive est sorti de la drive queue (`Dequeue`) et la VBL task de la VBL queue (`VRemove`).
- MambaTrace ne se unhook (ancienne valeur rendue à `ToExtFS`) que si `ToExtFS` le désigne encore. Sinon un autre hook a été chaîné au-dessus et garde notre adresse : MambaTrace reste dans la chaîne et transmet toute requête sans la servir ni la journaliser comme sienne.
- `csParam[0]` dit lequel des deux cas s'est produit. Le code, le journal, le DCE et le driver restent résidents dans les deux cas.

**Constaté le 16 octobre 2026** (Snow, Plus, image « 6.0.8 », MambaTest, avec et sans AppleShare) :
- uninstall refusé (`-47`) tant que le volume est monté, drive toujours présent ;
- requête étrangère : `MountVol` sur un faux drive à `dQFSID` `'XX'` rend `extFSErr` après avoir traversé MambaTrace (réponse journalisée « transmis »), puis AppleShare quand il est là ;
- uninstall sous un hook de test chaîné au-dessus : `noErr`, pas d'unhook, `ToExtFS` inchangé, drive absent, `MountVol` du drive 9 rend `nsDrvErr`, requête étrangère encore transmise ;
- hook de test enlevé puis second uninstall : `noErr`, unhook, `ToExtFS` revenu à l'ancienne valeur (`$FFFFFFFF` sans AppleShare, `$3F8482` avec), requête étrangère rendue `extFSErr` sans passer par MambaTrace ;
- **21 contrôles** sur 21 dans les deux configurations.

Limites : uninstall demandé par l'application de test seulement, sans interface utilisateur, et valable pour la session : le fichier de l'INIT reste dans le System Folder et se recharge au boot suivant ; aucune réinstallation à chaud ; AppleShare présent mais sans volume AFP monté ; Finder non relancé après l'uninstall ; System 6.0.7 non essayé.

## Arborescence et noms

**Sources** (lecture seule) : `OS/HFS/TFSVOL.a` (`DtrmV1`, `OpenWDTrap`, `PickWDCB`, `CloseWDTrap`, `GetWDInfoTrap`, `GetVolInfo`, `SetUpWDCB`), `TFS.a` (table de `_HFSDispatch`), `FSEqu.a`, `FSPrivate.a`, Inside Macintosh IV-99 et IV-155.

- **WDCB** : tableau pointé par `WDCBsPtr` (`$372`), mot de taille puis blocs de 16 octets (`WDVCBPtr`, `WDDirID`, `WDCatHint`, `WDProcID`). WD refnum = offset dans le tableau + `WDRfnMin` (-32767), jusqu'à `WDRfnMax` (-4096). Le bloc d'offset 2 est le WDCB par défaut : `DtrmV1` le prend quand `ioVRefNum` vaut 0.
- **`OpenWD`** : sur un volume externe, la requête arrive au hook ; HFS rend le vRefNum pour la racine et crée un WDCB pour un autre dossier, en recyclant celui du même volume, du même dossier et du même `ioWDProcID`.
- **`SetupWDCB`** (sélecteur `$0D` de `_HFSDispatch`, avec `SetupDef` `$0E` et `ReadWDCB` `$0F`) : appels « raw », ajoutés en septembre et octobre 1985 « for external file system support ». Ils ne passent pas par `FSQueue` et peuvent donc être faits depuis le hook. Avec `ioVRefNum`, `ioWDDirID` et `ioWDProcID`, `SetupWDCB` choisit ou recycle un WDCB et rend le WD refnum.
- **`CloseWD`** : le File Manager appelle l'external file system avec D1 = WDCB « WITHOUT clearing WDCB » ; c'est à lui de mettre `WDVCBPtr` à zéro.
- **`GetWDInfo`** : le File Manager copie lui-même vRefNum, dirID, procID et nom du volume, puis appelle l'external file system (D1 = WDCB, ou 0 pour un vRefNum).
- **`GetVolInfo`** : `TFSVCBTst` compare `vcbSigWord` à `$4244`. Pour un volume à signature HFS, le File Manager remplit le bloc depuis le VCB, puis appelle l'external file system ; A3 désigne le WDCB si l'appel vise un WD, et la variante HFS a déjà remis le vRefNum du volume dans `ioVRefNum`. HFS remplacerait `ioVNmFls` par la valence du dossier ; sur un volume externe, il saute cette étape, que l'external file system doit faire.

**Signature du volume, constaté sous Snow** : avec `vcbSigWord` = `'MM'`, le Finder de System 6 traite le volume comme plat. Il ne l'énumère que par `GetFileInfo` indexé, qui ne voit pas les dossiers, et la fenêtre n'affiche que les fichiers de la racine. Avec `$4244`, il demande `GetVolInfo`, puis énumère par `GetCatInfo` et voit les dossiers. `vcbFSID` = `'MM'` suffit au routage vers le hook.

**Finder Info, constaté sous Snow** :
- sans le bit `fInited` (`$0100`) de `fdFlags` et `frFlags`, le Finder range lui-même les icônes et ignore `fdLocation` ;
- avec ce bit, il respecte les positions ; il lit alors aussi `frView`, et 0 donne une liste « by Name », `$0100` la vue par icônes ;
- `frRect` règle la fenêtre du dossier.

**Mise en œuvre** : table de nœuds en lecture seule (CNID, parent, nom MacRoman, tailles, type/creator, position).
- Dossier de départ : `ioDirID` non nul dans un appel HFS (bit `$0200` de `ioTrap`, ou `_HFSDispatch`), sinon le WDCB désigné par `ioVRefNum` ou le WDCB par défaut, sinon la racine.
- Chemins : nom simple, relatif (`:a:b`, `::` pour le parent) ou complet (`Mamba:a:b`). Un élément de plus de 31 octets rend `bdNamErr` ; rien n'est tronqué.
- Noms comparés comme HFS : casse ignorée, accents significatifs (minuscules MacRoman `$87`–`$9F`, æ, ø, œ ramenées à leur majuscule).
- `GetCatInfo` énumère fichiers et dossiers, `GetFileInfo` les fichiers seulement.
- `OpenWD` passe par `SetupWDCB` avec un parameter block propre à MambaTrace ; `CloseWD` libère le WDCB ; `GetWDInfo` laisse les valeurs du File Manager ; `GetVolInfo` corrige la valence pour un WD.
- Arborescence témoin : racine (Desktop, Dossier, Lisez-moi) ; Dossier (« Été à Cupertino », nom de 31 octets, Sous-dossier) ; Sous-dossier (« Gros fichier », 8 Mo calculés à partir de la position).

**Constaté le 16 octobre 2026** (Snow, Plus, image « 6.0.8 ») :
- MambaTest, **33 contrôles** avec et sans AppleShare : chemin complet jusqu'au gros fichier, énumération de Dossier, `OpenWD` et recyclage du WD refnum (-32717), `GetWDInfo`, `GetVolInfo` sur le WD (valence 3), nom accentué en minuscules via le WD, chemins relatifs et `::`, volume par défaut sur un WD, nom de 31 octets accepté et de 32 refusé (`bdNamErr`), erreurs `dirNFErr` et `fnfErr`, lecture à 6 000 000 et fin de fichier du gros fichier, `CloseWD` puis WD refnum invalide ;
- vrai Finder : fenêtre « Mamba » à deux éléments, « Dossier » en icônes aux positions données avec « Été à Cupertino » bien affiché, « Sous-dossier », Get Info de « Gros fichier » : « 8,388,608 bytes used, 8,192K on disk », dates du 16 octobre 2026, Locked ;
- le Finder n'appelle jamais `OpenWD` en naviguant : il passe par `GetCatInfo` avec des dirID.

Limites : arborescence fixe compilée dans l'INIT ; « Where: » affiche « Mamba, Mamba », volume puis chaîne du driver ; ordre d'énumération de la table et non celui de HFS ; aucune application tierce n'a encore ouvert un fichier de sous-dossier.

## Autres systèmes et SE/30

**Banc** (16 octobre 2026) :
- Images « System 6.0.7 HD » et « System 7.0.1 HD » du dépôt [Infinite Mac](https://github.com/mihaip/infinite-mac/tree/main/Images) (SHA-256 `4a0c33fc…` et `b0132804…`). Ce sont des volumes HFS nus, que [scripts/image-partitionnee.py](../../scripts/image-partitionnee.py) enveloppe dans la carte de partitions et le driver de `boot608.hda`, car Snow exige un disque SCSI partitionné.
- SE/30 : ROM `97221136`, option `--model SE30` et ROM vidéo `se30-video.rom` (32 Ko, même dépôt), que Snow exige pour ce modèle.
- [scripts/matrice-snow.sh](../../scripts/matrice-snow.sh) joue MambaTest sur Plus et SE/30 × 6.0.8, 6.0.7 et 7.0.1, AppleShare présent.
- Sous System 7, `banc-snow.sh` copie l'extension dans `System Folder:Extensions`.

**Constaté** :
- **36 contrôles sur 36 dans les six cases.**
- Sous 7.0.1, `ToExtFS` reste `$FFFFFFFF` même avec AppleShare dans Extensions ; l'image contient aussi le File System Manager et File Sharing.
- Le Finder de 7.0.1 affiche le volume avec l'icône du driver et ouvre sa fenêtre : « 2 items », « 8 MB in disk », « zero K available », cadenas. Sur Plus, l'extension QuickTime de cette image affiche d'abord une alerte (machine non prise en charge).
- Sur SE/30 sous 6.0.8, navigation Finder et Get Info identiques au Plus.
- Sur SE/30, un `Close` d'un fichier Mamba arrive par le code System 6 en RAM (`$143BE`).

**Défaut trouvé par la SE/30** : bus error, cadre d'exception de format B, PC dans `record()` de MambaTrace. Le journal copiait le nom pointé par `ioNamePtr`, que `FSClose` laisse non initialisé (`$6BC4007F`). Sur Plus, l'adresse se replie en 24 bits et la lecture passe ; sur SE/30, elle fait un bus error. Le journal ne lit plus `ioNamePtr` pour les appels par refnum, ni au-delà de `MemTop`.

**Défaut du banc** : snow-runner convertissait les millisecondes en cycles à 7,83 MHz. Sur SE/30 (15,67 MHz), clics, touches et captures arrivaient deux fois trop tôt et les appuis étaient trop brefs pour l'ADB. La conversion dépend désormais du modèle.

## Écriture sur le volume en mémoire

**Sources** (lecture seule) : `OS/HFS/TFSRFN1.a` (`FileWrite`), `TFSRFN2.a` (`TstMod`, `RfNCall`, `FClose`), `TFSDIR1.a` (`PermssnChk`, `FileCreate`), `TFSVOL.a` (`SetVolInfo`, `CVFlgs`) ; `Toolbox/StandardFile/StandardFilePACK.a` (`SniffDisk`) ; Inside Macintosh II-105, IV-158, V-390.

- **Contrôles à la charge de l'external file system.** Pour un appel par refnum, `TstMod` passe par `RfNCall`, qui rend `ExtFSErr` avant le test du bit d'écriture du FCB (`FCBWrtBit`, bit 0 de `fcbMdRByt`) et du verrouillage (`CVFlgs`). L'external file system doit donc rendre lui-même `wrPermErr`, `vLckdErr` (verrou logiciel, bit 15 de `vcbAtrb`) ou `wPrErr` (verrou matériel, bit 7).
- **Ouverture** (`PermssnChk`) : la lecture est toujours accordée. Un fichier verrouillé ouvert avec `ioPermssn` = 0 obtient la lecture seule, une demande d'écriture explicite reçoit `permErr`. Un second écrivain sur le même fork reçoit `opWrErr`, avec le refnum du premier dans `ioRefNum`.
- **Création** (`FileCreate`) : un nom existant rend `dupFNErr`, puis le verrouillage est contrôlé.
- **Écriture au-delà de l'EOF** (`FileWrite`) : la position demandée est respectée (« extend added to cur pos ») ; le Resource Manager s'en sert pour écrire la carte d'un fichier de ressources.
- **`SetVolInfo`** : `CVFlgs` est appelé avant `ExtOffLinCk`. Un volume verrouillé par le bit 15 refuse donc tout `SetVolInfo` suivant, y compris celui qui le déverrouillerait, et cela vaut aussi pour HFS. Sinon, l'external file system reçoit l'appel et doit recopier lui-même dates, verrou logiciel, clump size, date de sauvegarde, numéro de séquence, `vcbFndrInfo` et nom.
- **`vcbFndrInfo` appartient au Finder**, qui l'écrit par `SetVolInfo`. Le repère du journal de MambaTrace, qui s'y trouvait, passe par un `Status` 128 du driver `.Mamba`.
- **`ioACUser`** (octet 31 du bloc `GetCatInfo`) : privilèges AppleShare de l'utilisateur. Standard File les consulte sur un volume externe. Laissé tel quel par l'external file system, l'octet de l'appelant a grisé Save et caché les fichiers dans le dialogue d'enregistrement. MambaTrace l'écrit à 0, soit tous les droits.

**Mise en œuvre** :
- Le volume est déverrouillé. Les nœuds de départ restent fixes : fichiers verrouillés, dossiers ni renommés, ni déplacés, ni supprimés ; leurs Finder Info et dates restent modifiables, pour les positions d'icônes.
- Les fichiers créés et la resource fork du Desktop vivent dans 128 allocation blocks de 512 octets (64 Ko), pris au démarrage dans le system heap (`sysz` porté à 128 Ko). Un fork est une chaîne de blocs ; la table compte 48 nœuds au plus.
- Opérations servies : `Create`, `DirCreate`, `Delete` (`fBsyErr` si le fichier est ouvert ou le dossier non vide), `Rename` (fichier, dossier, volume), `CatMove` (`badMovErr` dans la descendance), `SetFileInfo`, `SetCatInfo`, `SetFilLock`, `RstFilLock`, `Write`, `SetEOF`, `Allocate` et `SetVolInfo`.
- Disque plein : ce qui tient est écrit et l'appel rend `dskFulErr`. Une table pleine rend `dirFulErr`. Rien n'est tronqué en silence.
- Un `Write` async est différé comme un `Read`.

**Défauts trouvés par le vrai Finder** :
1. **Écriture qui réduisait le fork.** Le Finder fait un `Allocate` sur le Desktop (64 blocs pour 1 366 octets), puis le Resource Manager réécrit l'en-tête en début de fork. Le `Write` de MambaTrace ramenait alors l'allocation à l'EOF de cette écriture et libérait les blocs de la carte. Au redémarrage suivant, le Finder annonçait « The disk "Mamba" needs minor repairs ». Désormais, une écriture ne fait que grandir le fork. Le diagnostic a été fait en vidant les allocation blocks et la table des nœuds ([scripts/forks-mambatrace.py](../../scripts/forks-mambatrace.py), adresses publiées dans l'en-tête du journal).
2. **`ioACUser`** non initialisé (voir plus haut).

**Constaté le 16 octobre 2026** (Snow) :
- MambaTest, **51 contrôles** dans les six cases de la matrice (Plus et SE/30 × 6.0.8, 6.0.7, 7.0.1) :
  - création, doublon, nom de 32 octets refusé ; `DirCreate` ;
  - écriture de 3 000 octets sur plusieurs blocs et relecture par un second accès ; `opWrErr` ; `wrPermErr` sur un accès en lecture ;
  - `SetEOF` qui raccourcit puis allonge avec des zéros ; `Allocate` ; écriture en tête après `Allocate` ; resource fork ;
  - `Rename` avec accents ; `CatMove` et ses refus ; verrouillage d'un fichier ; refus de `Delete` ;
  - disque plein à exactement l'espace libre annoncé (56 832 octets), espace intégralement rendu ;
  - renommage du volume ; verrou logiciel par `SetVolInfo`.
- **Vrai Finder 6.0.8 sur Plus** :
  - New Folder (`DirCreate` « Empty Folder » puis `Rename`) et Duplicate (`Create`, `SetCatInfo`, `Open`, `SetEOF`, `Write` async, `FlushFile`) ;
  - copie par glisser de TeachText 1.2 du disque local vers Mamba : resource fork de 19 052 octets, 12 types, 28 ressources, carte cohérente ; le Desktop de Mamba reçoit ses `BNDL`, `FREF` et icônes ;
  - **TeachText lancé depuis Mamba**, document enregistré sur Mamba par le dialogue standard (« Note », 13 octets), Finder relancé sans alerte, « Note » rouvert (« Bonjour Mamba ») puis recopié vers le disque local, où il apparaît comme « TeachText 1.2 document ».

Limites :
- tout est en RAM et se perd au redémarrage ; c'est un banc du contrat, pas un stockage ;
- `FlushFile` et `FlushVol` n'ont rien à garantir ;
- l'écriture partagée (`fsRdWrShPerm`) n'est accordée qu'en l'absence d'autre écrivain ;
- ordre d'énumération de la table, et non de HFS ;
- 64 Ko du bloc de libsmb2 : le Finder en réserve à lui seul 32 Ko pour le Desktop ;
- essais Finder sous 6.0.8 sur Plus seulement.

## Démontage depuis le Finder : `Eject` avant `UnmountVol`

Constaté sous Snow, le 17 octobre 2026 (Plus, System 6.0.8). Quand on glisse le volume à la corbeille, le Finder :
1. ferme le Desktop ;
2. appelle **`Eject`** (A017) ;
3. démonte (`UnmountVol`), seulement si `Eject` a réussi.

Les deux volumes de Mamba rendaient `paramErr` à `Eject` : le Finder rouvrait le Desktop et gardait le volume. `Eject` et `Offline` réussissent maintenant sans rien changer. Il n'y a rien à éjecter, et le volume reste monté et en ligne jusqu'à `UnmountVol`.

Commande : `MAMBA_RETIRER=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=40 scripts/banc-snow.sh --finder --drag 470,100,470,305,26000 --dump-deref 3F2,-4,41D0`. Le journal montre `Eject` 0 puis `UnmountVol` 0, et « Mamba » disparaît du bureau. MambaTest contrôle que `Eject` réussit et laisse le volume monté.

Pour lire le journal décodé avec `grep`, poser `LC_ALL=C` : les noms MacRoman ne sont pas de l'UTF-8.

## Blocage du montage par `NoMacDskErr`

Constaté le 16 octobre 2026 avec la version de MambaTrace qui sert le volume (M1, non validée) : `PBMountVol` sur la disquette marquée entre dans le hook, qui lit le bloc 0 par `_Read` puis insère son VCB et rend `noErr` ; ensuite le Mac boucle en ROM (`$403010`), sur une adresse de maillon aberrante (`$60C860C8`), sans nouveau trap. L'ancienne version d'observation se bloque aussi avec le MambaTest actuel : le défaut ne vient pas du service M1.

Hypothèse principale, non prouvée : le code System 6 en `$E1CE` range son adresse de retour dans une case unique (`$E1C6`) ; la lecture imbriquée faite dans le hook, en plein CmdDone, la réécrit. Au premier tour de boucle, A1 vaut `$E1C6` et D0 contient des octets d'instruction (`$4EF90002`), ce qui concorde.

**Conception révisée, validée (section M1 ci-dessus) :** ne plus détourner `NoMacDskErr` ni faire d'entrée-sortie imbriquée dans le hook. MambaTrace inscrira son propre drive avec `dQFSID` = `'MM'`, et `PBMountVol` sur ce drive montera le volume en mémoire de M1 sans disquette. `Open` utilisera le FCB fourni dans D1.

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
