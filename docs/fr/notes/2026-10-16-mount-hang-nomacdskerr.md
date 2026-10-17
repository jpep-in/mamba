# Blocage du montage par `NoMacDskErr`

[English](../../en/notes/2026-10-16-mount-hang-nomacdskerr.md)

Note du 16 octobre 2026. Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, image « 6.0.8 » (`SysEnvirons` : `$0607`). Statut : exécuté en émulation ; cause non prouvée.

Constaté le 16 octobre 2026 avec la version de MambaTrace qui sert le volume (M1, non validée) : `PBMountVol` sur la disquette marquée entre dans le hook, qui lit le bloc 0 par `_Read` puis insère son VCB et rend `noErr` ; ensuite le Mac boucle en ROM (`$403010`), sur une adresse de maillon aberrante (`$60C860C8`), sans nouveau trap. L'ancienne version d'observation se bloque aussi avec le MambaTest actuel : le défaut ne vient pas du service M1.

Hypothèse principale, non prouvée : le code System 6 en `$E1CE` range son adresse de retour dans une case unique (`$E1C6`) ; la lecture imbriquée faite dans le hook, en plein CmdDone, la réécrit. Au premier tour de boucle, A1 vaut `$E1C6` et D0 contient des octets d'instruction (`$4EF90002`), ce qui concorde.

**Conception révisée, validée (voir [le volume en mémoire](2026-10-16-ram-volume-read-only.md)) :** ne plus détourner `NoMacDskErr` ni faire d'entrée-sortie imbriquée dans le hook. MambaTrace inscrira son propre drive avec `dQFSID` = `'MM'`, et `PBMountVol` sur ce drive montera le volume en mémoire de M1 sans disquette. `Open` utilisera le FCB fourni dans D1.
