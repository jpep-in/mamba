# FS-07 · Uninstall et coexistence avec AppleShare

[English](../../en/notes/fs-07-uninstall-and-appleshare.md)

Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, image « 6.0.8 » (`SysEnvirons` : `$0607`). Avec et sans AppleShare. Statut : exécuté en émulation.

**Sources** (lecture seule) :
- `OS/HFS/FileMgrHooks.a` : la chaîne des external file systems n'admet qu'une adresse au sommet de la pile. Un hook qui appelle le précédent par `bsr` « casse le système » ; il faut lui **sauter** dessus avec la pile intacte. MambaTrace le fait depuis le début : il écrit l'ancien hook dans une case sous ses registres, les restaure, puis `rts`.
- `OS/NetBoot/NetBootUtil.a` et `BootUtils.a` : le **NetBoot AppleTalk de la ROM** (1989, démarrage réseau par DDP ; sans rapport avec le NetBoot IP de Mac OS 9 et Mac OS X Server) pose un hook `ToExtFS` provisoire pendant le boot, `myExtFSFilter`, qui n'attend que le `MountVol` du drive 4. Le volume monté, il se unhook en recopiant l'ancienne valeur dans `ToExtFS`, sans vérifier qu'il est en tête de chaîne : c'est sûr pendant le boot seulement. Aucun mécanisme du système ne sort un hook du milieu de la chaîne : chaque hook ne connaît que son prédécesseur.

**Ordre d'installation constaté** : avec AppleShare présent dans le System Folder, `ToExtFS` vaut `$3F8482` avant MambaTrace (code d'AppleShare au-dessus de `BufPtr`). MambaTrace s'installe donc au-dessus d'AppleShare, et les contrôles M1 passent avec AppleShare dans la chaîne.

**Mise en œuvre de l'uninstall** (proposé puis exécuté en émulation) : `Control` du driver `.Mamba` avec `csCode` 128 (`kMambaCsUninstall`, mamba_api.h).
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

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code FS-07 ; liens et noms de fichiers mis à jour. |
