# Volume et File Manager

[English](../../en/how-it-works/file-manager.md)

Cette page décrit le contrat qui lie un système de fichiers externe au File Manager du System 6, et la manière dont Mamba le remplit : réception des requêtes, reconnaissance de ses volumes, réponses et transmission des requêtes qui ne le concernent pas.

## Notions du Macintosh

**Parameter block.** Une application appelle le File Manager par un trap (`_Read`, `_Open`, `_GetCatInfo`…) en lui passant dans A0 l'adresse d'un parameter block. Ce bloc décrit la requête : volume (`ioVRefNum`), fichier ouvert (`ioRefNum`), nom, tampon, position. Le File Manager y écrit le résultat (`ioResult`) et les valeurs demandées. Les appels du package HFS passent tous par le trap `_HFSDispatch` (`$A260`), avec un selector dans D0.

**FSQueue.** Le File Manager traite une requête à la fois. Les requêtes reçues forment une file, la FSQueue, dont l'en-tête se trouve en mémoire basse (`$360`) ; son mot de flags, `FSBusy`, indique qu'une requête est en cours. La requête en tête de file est exécutée ; à sa fin, la routine `CmdDone` poste le résultat, retire la requête, appelle la completion routine éventuelle et lance la suivante.

**Drive queue, VCB et FCB.** Un volume monté est décrit par un VCB (Volume Control Block), chaîné dans la VCB queue. Chaque fichier ouvert occupe un FCB (File Control Block) dans un tableau commun à tous les volumes ; son `ioRefNum` est l'offset de ce FCB dans le tableau. Un volume se monte sur un drive, inscrit dans la drive queue. Un working directory (WDCB) associe un numéro de volume fictif à un dossier ; le Finder et Standard File s'en servent comme d'un raccourci vers un dossier.

**Routage vers un système de fichiers externe.** Un drive dont le champ `dQFSID` est non nul n'appartient pas à HFS : `MountVol` sur ce drive n'est pas traité par HFS. De même, toute requête qui vise un volume dont `vcbFSID` est non nul, ou un fichier ouvert sur un tel volume, échoue dans HFS avec `extFSErr`. Dans ce cas, `CmdDone` appelle la routine désignée par `ToExtFS` avant de terminer la requête. Le File Manager a rangé le VCB visé dans `ReqstVol` (`$3EE`).

**Ce que reçoit le hook** (sources ROM et Inside Macintosh II, [contrat](../notes/fs-02-external-file-system-contract.md)) :

| Registre | Contenu |
| --- | --- |
| D0 | `extFSErr` (-58) pour un trap ordinaire, le selector pour `_HFSDispatch` |
| A0 | Parameter block de l'appelant |
| D1 | FCB libre préparé par le File Manager, pour `Open` seulement |
| A3 | WDCB visé, pour `GetVolInfo` sur un working directory |
| Pile | Adresse de retour dans `CmdDone` |

Le hook rend son résultat dans D0 : `noErr` ou une erreur si la requête est traitée, `extFSErr` si elle ne l'est pas. Il ne peut modifier que D1, D2, A0 et A1. Il s'exécute sur la pile du File Manager, à l'intérieur du traitement de la FSQueue : il ne doit ni rappeler le File Manager, ni appeler le Memory Manager.

**Chaîne de hooks.** Plusieurs systèmes de fichiers externes peuvent coexister, AppleShare par exemple. Chacun conserve l'adresse précédente de `ToExtFS` et y saute pour transmettre une requête qui ne le concerne pas. Ce saut doit laisser la pile et les registres intacts : un appel par `bsr` décalerait la pile et « casserait le système », selon le commentaire de `FileMgrHooks.a`.

## Conception de Mamba

```mermaid
flowchart TD
    Start["CmdDone appelle ToExtFS"] --> Mount{"MountVol sur un drive<br/>de Mamba ?"}
    Mount -- oui --> Serve["Volume concerné :<br/>monte le VCB"]
    Mount -- non --> Mine{"ReqstVol désigne<br/>un VCB de Mamba ?"}
    Mine -- oui --> Answer["Volume concerné :<br/>sert la requête"]
    Mine -- non --> Pass["Saut vers l'ancien hook,<br/>registres intacts"]
    Answer --> Result{"Appel asynchrone<br/>à différer ?"}
    Result -- non --> Return["D0 = résultat, rts vers CmdDone"]
    Result -- oui --> Defer["CmdDone différé<br/>(Appels asynchrones)"]
```

**Entrée du hook.** L'entrée, écrite en assembleur dans [hook.c](../../../src/extension/hook.c), réserve sous les registres sauvegardés une case de saut. Elle appelle ensuite `mamba_hook_dispatch`, qui rend 0 pour transmettre, 1 pour une requête traitée, 2 pour un appel asynchrone différé. Pour transmettre, l'ancienne valeur de `ToExtFS` est écrite dans la case de saut, les registres sont restaurés, et `rts` saute à l'ancien hook avec la pile d'origine. Si aucun hook ne précédait Mamba, la requête reçoit `extFSErr`.

**Reconnaissance des requêtes.** Chaque volume Mamba possède son drive (`dQFSID` = `'MM'`) et son VCB (`vcbFSID` = `'MM'`). Une requête lui revient si c'est un `MountVol` sur son drive, ou si `ReqstVol` désigne son VCB. Les appels par refnum (`Read`, `Close`, `GetEOF`…) portent `ioVRefNum` 0 : seul `ReqstVol`, rempli d'après le FCB, désigne alors le volume.

**Montage.** Le montage n'effectue aucune lecture de disque : le volume prépare son VCB et l'insère dans la VCB queue. Le VCB porte la signature HFS `$4244` : avec une autre signature, le Finder traite le volume comme plat et n'en voit pas les dossiers ([arborescence et noms](../notes/fs-05-tree-and-names.md)).

**Ouverture.** Pour `Open` et `OpenRF`, le File Manager a choisi un FCB libre et l'a passé dans D1. Mamba y écrit le numéro de fichier, le VCB, la taille et les droits d'accès, puis place dans `ioRefNum` l'offset de ce FCB.

**Working directories.** `OpenWD` crée ou réutilise un WDCB par l'appel `SetupWDCB` (selector `$0D` de `_HFSDispatch`), ajouté en 1985 pour les systèmes de fichiers externes ; cet appel ne passe pas par la FSQueue et peut donc être fait depuis le hook. `CloseWD` efface le WDCB reçu dans D1. `GetVolInfo` sur un working directory rend la valence du dossier, que le File Manager ne calcule pas pour un volume externe.

**Répertoire par défaut.** `HSetVol` (`$A215`) arrive au hook une fois le volume déterminé : HFS ne résout pas le chemin d'un volume externe. Le volume résout lui-même le dossier désigné par `ioVRefNum`, `ioDirID` et `ioNamePtr`, rend `dirNFErr` si c'est un fichier, puis appelle `SetupDef` (selector `$0E` de `_HFSDispatch`), l'appel « raw » prévu en 1985 pour les systèmes de fichiers externes à côté de `SetupWDCB`. `SetupDef` remplit `DefVCBPtr`, le WDCB par défaut (volume, dirID, `ioWDProcID`, sans catalog hint) et `DefVRefNum`, qui reçoit le vRefNum du volume et jamais un WD refnum, comme sur un volume HFS. `HGetVol` et `GetVol` sont ensuite servis par le File Manager seul, et un nom relatif avec `ioVRefNum` 0 part du dossier par défaut ([HSetVol](../notes/fs-08-hsetvol-default-directory.md)).

**Contrôles à la charge du volume.** Pour un volume externe, le File Manager ne vérifie ni les droits d'écriture du FCB, ni le verrouillage du volume : il transmet la requête avant ces tests ([écriture](../notes/fs-06-writing-on-ram-volume.md)). Mamba rend lui-même `wrPermErr`, `wPrErr` ou `vLckdErr`. Il écrit aussi 0 dans `ioACUser`, l'octet des privilèges AppleShare que rend `GetCatInfo` : laissé tel quel, l'octet de l'appelant a grisé le bouton Save de Standard File. Le volume SMB, en lecture seule, rend `wPrErr` à toute opération de modification.

**Positionnement et mode newline.** Pour un fichier ouvert sur un volume externe, le `_Read` de la ROM traduit le refnum et transmet la requête à `ToExtFS` avant de la positionner : ni les contrôles de `Seek` ni la boucle de recherche du caractère de fin de ligne ne s'exécutent. Chaque volume de Mamba les fait lui-même, comme HFS sous System 6.0.8. Un `ioReqCount` négatif donne `paramErr`. Une position négative donne `posErr` et devient malgré tout la marque. Une position au-delà de l'EOF logique ramène la marque et `ioPosOffset` à l'EOF et donne `eofErr`. Quand le bit 7 de `ioPosMode` est mis, la lecture s'arrête après le caractère que porte l'octet de poids fort de `ioPosMode` ; `ioActCount` compte ce caractère et le résultat est `noErr`. `SetFPos` suit les mêmes règles qu'une lecture de zéro octet ; `GetFPos` rend la marque telle quelle, avec `noErr`. Sur un compte négatif, HFS écrit dans la marque un registre que `Seek` n'a pas encore chargé ; Mamba laisse la marque inchangée ([cas limites de la lecture](../notes/fs-09-read-edge-cases.md)).

**Appels servis par le File Manager seul.** Certaines requêtes n'atteignent jamais le hook : `GetVInfo` est servi depuis le VCB, et un démontage refusé pour fichier ouvert est décidé par le File Manager. Les champs du VCB font donc partie de l'interface ([observation](../notes/fs-01-toextfs-observation.md)).

## Choix

**Un drive propre plutôt que la reprise d'un disque non Macintosh.** La première approche réclamait une disquette refusée par HFS (`noMacDskErr`) et lisait son bloc 0 depuis le hook. Le Macintosh se bloquait ensuite en ROM, vraisemblablement parce que la lecture imbriquée écrasait une adresse de retour du File Manager ([blocage](../notes/fs-03-mount-hang-nomacdskerr.md)). Mamba inscrit désormais son propre drive, à `dQFSID` non nul : `MountVol` arrive au hook sans aucune entrée-sortie. Cette conception n'a pas à être réexaminée tant que le montage n'exige aucune lecture.

**Aucune entrée-sortie du File Manager depuis le hook.** Le hook s'exécute pendant `CmdDone` ; une requête imbriquée y est interdite. Les seules exceptions sont les appels « raw » prévus pour cet usage, `SetupWDCB` et `SetupDef`.

**Saut plutôt qu'appel vers l'ancien hook.** La transmission laisse au hook suivant exactement la pile et les registres qu'il aurait reçus du File Manager. Vérifié avec AppleShare présent et avec un hook de test chaîné au-dessus de Mamba ([coexistence](../notes/fs-07-uninstall-and-appleshare.md)).

**Refus précoce de l'écriture.** Sur un volume HFS verrouillé, `Open` en écriture réussit et l'erreur n'apparaît qu'à l'écriture. Le volume SMB refuse dès l'ouverture, ce qui informe l'application plus tôt ; TeachText ouvre alors le document en lecture seule ([Finder réel](../notes/fn-01-real-finder.md)).

## Limites

- Les registres préservés attendus et le comportement du dispatch n'ont été vérifiés que sur les ROM du Plus et de la SE/30, sous émulation.
- La coexistence avec un volume AFP effectivement monté par AppleShare n'est pas encore essayée.
- La liste complète des appels servis par le File Manager sans passer par le hook reste à établir.


## Notes

- [FS-01 · Observation de `ToExtFS` sous System 6](../notes/fs-01-toextfs-observation.md)
- [FS-02 · Contrat d'un external file system d'après les sources](../notes/fs-02-external-file-system-contract.md)
- [FS-03 · Blocage du montage par `NoMacDskErr`](../notes/fs-03-mount-hang-nomacdskerr.md)
- [FS-04 · Volume en mémoire servi en lecture seule (M1)](../notes/fs-04-ram-volume-read-only.md)
- [FS-05 · Arborescence et noms](../notes/fs-05-tree-and-names.md)
- [FS-06 · Écriture sur le volume en mémoire](../notes/fs-06-writing-on-ram-volume.md)
- [FS-07 · Uninstall et coexistence avec AppleShare](../notes/fs-07-uninstall-and-appleshare.md)
- [FS-08 · `HSetVol` et répertoire par défaut](../notes/fs-08-hsetvol-default-directory.md)
- [FS-09 · Cas limites de `_Read` : compte, position, mode newline](../notes/fs-09-read-edge-cases.md)
