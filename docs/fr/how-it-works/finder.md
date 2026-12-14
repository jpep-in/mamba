# Finder

[English](../../en/how-it-works/finder.md)

Le Finder est le premier client d'un volume Mamba. Il ne se contente pas de lire des fichiers : il exige un fichier Desktop, place les icônes, interroge le driver du drive et suit une séquence précise pour démonter. Cette page décrit ce que le Finder du System 6 attend d'un volume externe, tel qu'observé sous émulation, et ce que Mamba lui fournit.

## Notions du Macintosh

**Fichier Desktop.** Sur un volume hiérarchique, le Finder du System 6 conserve dans un fichier de ressources invisible, « Desktop », la liste des applications du volume, leurs icônes et les commentaires des fichiers (Inside Macintosh IV-243). Le reste de l'affichage vient du File Manager. Sur un volume verrouillé, le Finder ne peut pas créer ce fichier.

**Finder Info.** Chaque fichier porte 16 octets d'informations destinées au Finder : type et creator, flags (`fdFlags`), position de l'icône dans la fenêtre (`fdLocation`) et dossier. Chaque dossier porte l'équivalent pour sa fenêtre : rectangle (`frRect`), flags (`frFlags`), position et mode d'affichage (`frView`). Le bit `fInited` (`$0100`) des flags indique que le Finder a déjà placé l'objet.

**Enumération.** Le Finder parcourt un dossier par index : il demande l'élément 1, 2, 3… jusqu'à l'erreur `fnfErr`, par `GetCatInfo` sur un volume hiérarchique ou par `GetFileInfo` sur un volume plat.

## Ce que le Finder demande, observé

Les comportements suivants ont été constatés sous Snow avec le Finder du System 6.0.8, sur un Plus ([Finder réel](../notes/fn-01-real-finder.md), [arborescence et noms](../notes/fs-05-tree-and-names.md)) :

- **Desktop obligatoire.** Sans fichier Desktop sur un volume verrouillé, le Finder demande de déverrouiller le disque. Avec un fichier de ressources vide, il juge le volume « à réparer ». Il accepte le volume dès que la resource fork du Desktop contient la ressource `'STR '` 0, « Finder 1.0 ».
- **Écritures tentées.** Le Finder essaie d'agrandir le Desktop (`SetEOF`, `Allocate`) et tolère le refus `wPrErr` d'un volume verrouillé.
- **Signature du volume.** Avec la signature HFS `$4244` dans le VCB, le Finder demande `GetVolInfo`, énumère par `GetCatInfo` et voit les dossiers. Avec une autre signature, il traite le volume comme plat et n'affiche que les fichiers de la racine.
- **Positions des icônes.** Sans le bit `fInited`, le Finder place lui-même les icônes. Sur un volume verrouillé, il ne peut pas enregistrer ces positions et recommence le calcul à chaque ouverture de la fenêtre.
- **Icône du volume.** Le Finder demande l'icône au driver du drive (`Control` 21 et 22) ; sans driver, il affiche une disquette. Cette icône n'existe qu'en noir et blanc. Le Finder de System 7 dessine à la place l'icône personnalisée du volume quand le dossier racine porte le drapeau `kHasCustomIcon` (`frFlags` `$0400`) : il la lit dans les ressources `ICN#`, `icl8` et `icl4` −16455 du fichier invisible « Icon\r » de la racine (Inside Macintosh: More Macintosh Toolbox, 9-24).
- **Démontage.** Quand le volume est glissé vers la corbeille, le Finder ferme le Desktop, appelle `Eject`, puis `UnmountVol` seulement si `Eject` a réussi ([démontage](../notes/fn-02-eject-before-unmountvol.md)).
- **Ouverture et lancement.** Le Finder prévient que chaque document du volume est verrouillé, puis lance son application, qu'elle soit sur le disque de démarrage ou sur le volume lui-même. Au lancement d'une application du volume, il appelle `HSetVol` sur ce volume ; quand l'application se termine, il ne rouvre pas la fenêtre du volume, dont il n'a pas pu enregistrer l'état ([FN-04](../notes/fn-04-document-types-and-applications.md)).

## Conception de Mamba

**Desktop synthétisé.** Le volume SMB présente à sa racine un fichier invisible « Desktop », de type `FNDR` et de creator `ERIK`, absent du serveur. Sa resource fork de 322 octets, construite dans [desktop_file.c](../../../src/extension/desktop_file.c), contient la seule ressource `'STR '` 0 « Finder 1.0 », sur le modèle du premier élément d'un Desktop créé par le Finder. Aucune autre ressource n'est nécessaire à l'affichage du volume.

**Icône en couleur sous System 7.** Sous System 7 ou plus (`SysVersion` ≥ `$0700`), le volume SMB présente aussi à sa racine un fichier invisible « Icon\r », de type `icon` et de creator `MACS`, absent du serveur, et son dossier racine porte `kHasCustomIcon`. La resource fork de 2 150 octets, servie depuis la mémoire comme celle du Desktop, contient l'`ICN#`, l'`icl8` et l'`icl4` −16455 de l'icône du volume ; [make-icons.py](../../../scripts/make-icons.py) la génère depuis les mêmes sources que l'icône du fichier « Mamba » ([custom_icon.h](../../../src/extension/custom_icon.h)). Sous System 6, ni le fichier ni le drapeau ne sont présentés : ce bit de `frFlags` y avait un autre usage pour le Finder. Le fichier, le drapeau et la lecture de l'icône par le Resource Manager sont vérifiés en émulation , et le rendu en couleur sur le LC émulé en 256 couleurs, pas encore sur matériel ([FN-07](../notes/fn-07-volume-colour-icon.md)).

**Volume verrouillé.** Le VCB du volume SMB porte le bit de verrouillage logiciel et matériel. Le Finder affiche un cadenas dans la fenêtre, et TeachText prévient que le document ne pourra pas être enregistré.

**Positions calculées.** Mamba fournit pour chaque fichier le bit `fInited` et une position calculée d'après son rang dans le listage : une grille de 6 colonnes, au pas de 64 points. Chaque dossier reçoit un rectangle de fenêtre et la vue en liste par nom (`frView` = `$0200` ; `$0100` donne les icônes, `$0300` la liste par date), plus lisible pour un dossier d'une centaine d'éléments. Les positions restent fournies pour le cas où l'utilisateur repasse en icônes par le menu « View » ([FN-05](../notes/fn-05-list-view-by-name.md)). Les flags venus du serveur sont filtrés : seuls l'invisibilité, le bundle et le verrouillage du nom sont conservés, la position calculée par un autre Finder n'ayant pas de sens ici.

**Icône.** Le driver `.Mamba` rend une icône originale de disque réseau (voir [Driver `.Mamba`](driver.md)).

**`Eject` et `Offline`.** Ces deux appels réussissent sans effet : le volume reste monté et en ligne jusqu'à `UnmountVol`.

## Choix

**Positions fournies par Mamba.** L'ouverture d'un dossier de 200 fichiers durait 80 à 100 secondes émulées sans aucun trafic réseau ; avec `fInited` et la grille, elle tombe à 8 à 15 secondes. La capture réseau et la mesure avec et sans positions montrent que le temps restant était le calcul des positions par le Finder ([FN-03](../notes/fn-03-folder-opening-performance.md)). À réexaminer si le volume devient inscriptible : le Finder pourrait alors enregistrer ses propres positions.

**Desktop minimal en mémoire.** Le volume étant verrouillé, le Finder ne peut pas créer son Desktop ; un fichier synthétisé de 322 octets suffit et ne coûte aucune requête au serveur.

## Limites

- Les essais dans le vrai Finder ont été menés sous System 6.0.8 sur un Plus et, pour l'ouverture des documents, sur une SE/30 ; le Finder de System 7.0.1 a seulement été vu afficher le volume en mémoire.
- `HSetVol` n'est servi par aucun des deux volumes : Mamba répond `paramErr`. Le lancement d'une application du volume aboutit malgré ce refus ([FN-04](../notes/fn-04-document-types-and-applications.md)).
- Le Desktop synthétisé ne contient pas les `BNDL`, `FREF` et icônes des applications du partage : une application présente sur le volume SMB n'y montre pas son icône propre.
- Les commentaires saisis dans la fenêtre d'informations du Finder ne peuvent pas être enregistrés : ils résident dans le Desktop, ici synthétisé et verrouillé.


## Notes

- [FN-01 · Le volume dans le vrai Finder](../notes/fn-01-real-finder.md)
- [FN-02 · Démontage depuis le Finder : `Eject` avant `UnmountVol`](../notes/fn-02-eject-before-unmountvol.md)
- [FN-03 · Performances de l'ouverture d'un dossier](../notes/fn-03-folder-opening-performance.md)
- [FN-04 · Types de documents et application lancée depuis le partage](../notes/fn-04-document-types-and-applications.md)
- [FN-05 · Vue en liste par nom](../notes/fn-05-list-view-by-name.md)
- [FN-06 · Copies non verrouillées](../notes/fn-06-copies-not-locked.md)
- [FN-07 · Icône en couleur du volume sous System 7](../notes/fn-07-volume-colour-icon.md)
- [FS-05 · Arborescence et noms](../notes/fs-05-tree-and-names.md)
