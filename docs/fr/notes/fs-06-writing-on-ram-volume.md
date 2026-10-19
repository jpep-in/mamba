# FS-06 · Écriture sur le volume en mémoire

[English](../../en/notes/fs-06-writing-on-ram-volume.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, 6.0.7 et 7.0.1 ; vrai Finder sur Plus sous 6.0.8. Statut : exécuté en émulation.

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
1. **Écriture qui réduisait le fork.** Le Finder fait un `Allocate` sur le Desktop (64 blocs pour 1 366 octets), puis le Resource Manager réécrit l'en-tête en début de fork. Le `Write` de MambaTrace ramenait alors l'allocation à l'EOF de cette écriture et libérait les blocs de la carte. Au redémarrage suivant, le Finder annonçait « The disk "Mamba" needs minor repairs ». Désormais, une écriture ne fait que grandir le fork. Le diagnostic a été fait en vidant les allocation blocks et la table des nœuds ([scripts/ram-volume-forks.py](../../../scripts/ram-volume-forks.py), adresses publiées dans l'en-tête du journal).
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
- 64 Ko d'allocation blocks : le Finder en réserve à lui seul 32 Ko pour le Desktop ;
- essais Finder sous 6.0.8 sur Plus seulement.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code FS-06 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
