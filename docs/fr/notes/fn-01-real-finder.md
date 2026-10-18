# FN-01 · Le volume dans le vrai Finder

[English](../../en/notes/fn-01-real-finder.md)

Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, image « 6.0.8 » (`SysEnvirons` : `$0607`). Sans AppleShare, vrai Finder. Statut : exécuté en émulation.

## Ce que disent les sources

- **`OpenWD`** (`TFSVOL.a`, `OpenWDTrap`) passe par `FndFilName` : sur un volume externe, la requête arrive au hook avec `ExtFSErr` (selector 1 de `_HFSDispatch`). Pour la racine, HFS rend le `vRefNum` du volume sans créer de WDCB ; MambaTrace fait de même. `CloseWD` et `GetWDInfo` renvoient `ExtFSErr` quand le WDCB vise un volume à `vcbFSID` non nul, avec `ReqstVol` rempli et D1 sur le WDCB.
- **Fichier Desktop** (Inside Macintosh IV-243) : sur un volume hiérarchique, le Finder garde dans le fichier de ressources « Desktop » la liste des applications et les commentaires ; le reste vient du File Manager.

## Constaté sous Snow

Le 16 octobre 2026, Plus, image « 6.0.8 », sans AppleShare, vrai Finder, journal lu depuis l'hôte :

```bash
MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=30 scripts/snow-bench.sh --finder --dump-deref 3F2,-4,FD0
```

```bash
python3 -I scripts/trace-log.py build/snow/banc/execution/memoire-deref-0003F2.bin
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

## Fenêtre du volume et ouverture du témoin

snow-runner envoie désormais clics, doubles-clics et frappes à des instants de temps émulé (`--click`, `--double-click`, `--keys`, `--screenshot-at`). Constaté le 16 octobre 2026, même banc :

```bash
MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=20 scripts/snow-bench.sh --finder --double-click 472,103,25000 --double-click 120,123,30000 --screenshot-at 29000 --screenshot-at 33000 --dump-deref 3F2,-4,FD0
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

## Ouverture du témoin par TeachText

TeachText 1.2 (30 avril 1988, `APPL`/`ttxt`), extrait de l'image MacPack de l'utilisateur (`MacPack-20240825-RC1/boot.dsk`, `:Utilities:Text/PDF:TeachText:`) vers `build/snow/applications/`, hors Git, et installé à la racine du disque de démarrage par `MAMBA_APPLICATIONS`. Constaté le 16 octobre 2026 :

```bash
MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=25 scripts/snow-bench.sh --finder --double-click 472,103,25000 --double-click 120,123,30000 --click 113,167,38000 --click 149,219,44000 --screenshot-at 50000 --dump-deref 3F2,-4,FD0
```

| Étape | Requêtes au volume | Écran |
| --- | --- | --- |
| Double-clic sur « Lisez-moi » (Finder) | `FlushVol` ×2, `Close` du Desktop | Alerte du Finder « The document "Lisez-moi" is locked; you will not be able to save any changes. » |
| Lancement de TeachText | `GetFileInfo` « Lisez-moi » ; `Open` en écriture (-44) | Alerte de TeachText « This document or its disk is locked… » |
| Ouverture en lecture | `Open` (`ioRefNum` 378), `GetEOF`, **un seul `Read`** du fichier entier | Fenêtre « Lisez-moi » avec le texte du témoin |
| Ressources du document | `OpenRF`, `GetEOF` (0), `Close`, deux fois | — |

Le texte s'affiche correctement ; les fins de ligne LF du motif apparaissent comme des carrés, le Macintosh attendant CR. Le Finder ferme son fichier Desktop avant de lancer l'application, et tous les `Close` passent par le code System 6 en RAM (retour `$E21C`).

**M1 est donc constaté en émulation de bout en bout :** volume monté au démarrage, affiché et ouvert par le Finder, document lu par une application tierce de 1988 par les appels normaux du File Manager.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code FN-01 ; liens et noms de fichiers mis à jour. |
