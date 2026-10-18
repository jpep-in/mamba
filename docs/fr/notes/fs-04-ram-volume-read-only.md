# FS-04 · Volume en mémoire servi en lecture seule (M1)

[English](../../en/notes/fs-04-ram-volume-read-only.md)

Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, image « 6.0.8 » (`SysEnvirons` : `$0607`). Sans AppleShare. Statut : exécuté en émulation.

Constaté le 16 octobre 2026 sous Snow, Mac Plus, image « 6.0.8 » (`SysEnvirons` : `$0607`), sans AppleShare :

```bash
MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/snow-bench.sh
```

[MambaTrace](../../../src/extension) inscrit au démarrage le drive 9, sans driver, avec `dQFSID` = `'MM'`, et se chaîne à `ToExtFS`. `PBMountVol` sur ce drive monte le volume « Mamba » (`vRefNum` -77) sans aucune lecture. Les requêtes sont reconnues par `ReqstVol`, et `Open` remplit le FCB passé dans D1. Les 13 contrôles de MambaTest passent :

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

Limites : mode « nouvelle ligne » de `Read` ignoré, aucun appel asynchrone essayé (fait depuis : [appel asynchrone](as-01-asynchronous-read.md)), aucune désinstallation de l'extension, Finder et applications tierces non essayés.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code FS-04 ; liens et noms de fichiers mis à jour. |
