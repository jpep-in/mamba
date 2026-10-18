# FS-02 · Contrat d'un external file system d'après les sources

[English](../../en/notes/fs-02-external-file-system-contract.md)

Lecture des sources ROM SuperMario (9 février 1994) et d'Inside Macintosh II, sans reprise de code. Statut : constaté dans les sources.

Lu le 16 octobre 2026, en lecture seule et sans reprise de code : sources ROM SuperMario du 9 février 1994 (`reference/supermario` d'Okapia, code Apple sans licence) et Inside Macintosh II, « Using an External File System » (II-128 à II-129). La ROM de 1994 est postérieure à celle du Plus ; ses commentaires décrivent toutefois un contrat stable depuis 1985-1987.

- **Point d'appel** (`OS/HFS/TFS.a`, `cd_CkExtFS`) : dans **`CmdDone`**, si le résultat vaut `ExtFSErr`, ou `NoMacDskErr` pour `_MountVol` après remise à zéro de `ReqstVol` (`$3EE`). Le hook est appelé par `jsr` : l'adresse de retour est la suite de CmdDone, qui poste ensuite `D0` dans `ioResult`, retire la requête de la file et appelle la completion routine. Le code System 6 en `$E1CE` est un remplacement de ce passage.
- **Entrées** (`OS/HFS/FileMgrHooks.a`, `ExtFSHookPatch`) : `D0.w` = `ExtFSErr` ou selector pour `$Ax60`, A0 = bloc de l'appelant, **D1 = FCB libre préparé par le File Manager, pour `Open` seulement**, A3 = WDCB éventuel. Le mot `ioTrap` est restauré avant l'appel.
- **Registres** : d'après le chapitre 21 non publié d'Inside Macintosh IV cité par ce commentaire, un external file system ne peut modifier que **D1, D2, A0 et A1**.
- **Résultat** : 0 si l'appel est traité, `ExtFSErr` s'il ne l'est pas ; une autre erreur est rendue telle quelle.
- **Drives** : `FindDrive` (`OS/HFS/TFSVOL.a`) renvoie `ExtFSErr` quand **`dQFSID`** est non nul ; Inside Macintosh II demande à l'external file system d'inscrire ses drives dans la drive queue. `MountVol` sur un tel drive arrive donc au hook sans que HFS lise le disque ni alloue de VCB.
- **Structures** (IM II) : l'external file system fournit son VCB, chaîné à la VCB queue, et un FCB par access path ; `SetVol`, `GetVol` et `GetVolInfo` sont servis par le File Manager.
- **Asynchrone et réentrance** (`FileMgrHooks.a`) : pour un appel async, AppleShare mémorise l'adresse de retour, retire le bloc de la file, libère `FSBusy`, puis saute plus tard à l'adresse mémorisée. CmdDone doit donc rester réentrant.

## Montage, ouverture et refnums

Lu dans `TFSVOL.a`, `TFSDIR1.a`, `TFSDIR3.a` et `TFSRFN2.a` (SuperMario, 1994) :

- **`FindDrive`** : renvoie `ExtFSErr` si `dQFSID` du drive est non nul (modification du 1er juin 1983, donc antérieure aux ROM du Plus). `MountVol` part alors dans CmdDone sans lire le disque ni allouer de VCB.
- **Volume ciblé** : la résolution du volume (`DtrmVol`) et celle d'un refnum (`RfNCall`) rangent le VCB dans **`ReqstVol`** (`$3EE`) ; `CkExtFS` renvoie `ExtFSErr` si `vcbFSID` est non nul, et `ExtOffLinCk` renvoie `VolOffLinErr` si `vcbDrvNum` vaut 0. L'external file system reconnaît donc ses requêtes par `ReqstVol` = son VCB. Pour `MountVol`, `ReqstVol` est remis à zéro et le drive se lit dans `ioVRefNum`.
- **Refnum valide** (`CkFileRfn`) : (numéro mod `FSFCBLen`) = 2, numéro inférieur à la longueur du tampon de FCB, `fcbFlNum` non nul ; sinon `rfNumErr` ou `fnOpnErr`, sans appel à l'external file system.
- **`Open`** (`FileOpen`) : le File Manager choisit un FCB libre (sinon `tmfoErr`), écrit son offset dans `ioRefNum` et son adresse dans D1, puis cherche le fichier. Pour un volume externe, il **remet `ioRefNum` à zéro** (`OpnErrExit`) avant CmdDone : l'external file system écrit `ioRefNum` = D1 − `FCBSPtr` et remplit le FCB, déjà mis à zéro au moins dans la ROM de 1994.
- **Volume protégé** : `Open` en écriture réussit sur un volume HFS verrouillé, l'erreur n'arrivant qu'à l'écriture. Mamba refuse plus tôt (`wPrErr` dès l'ouverture en écriture), choix assumé pour un volume en lecture seule.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code FS-02 ; liens et noms de fichiers mis à jour. |
