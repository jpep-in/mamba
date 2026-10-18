# FS-05 · Arborescence et noms

[English](../../en/notes/fs-05-tree-and-names.md)

Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, image « 6.0.8 » (`SysEnvirons` : `$0607`). Statut : exécuté en émulation.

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

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code FS-05 ; liens et noms de fichiers mis à jour. |
