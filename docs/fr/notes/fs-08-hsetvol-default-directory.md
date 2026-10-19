# FS-08 · `HSetVol` et répertoire par défaut

[English](../../en/notes/fs-08-hsetvol-default-directory.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8 ; 6.0.7 et 7.0.1 en contrôle. Révision de base `0d59620` plus ce changement. Statut : exécuté en émulation.

## Objet

Au lancement de TeachText depuis le partage, le Finder appelle `HSetVol` sur le volume SMB, et Mamba répondait `paramErr` ([FN-04](fn-04-document-types-and-applications.md)). Cette note établit, d'après les sources, ce qu'un external file system doit faire de cet appel, puis vérifie la réponse de Mamba sur le volume en mémoire et sur le volume SMB.

## Sources

Lues dans `OS/HFS/TFSVOL.a`, `TFSDIR3.a`, `TFS.a` et les en-têtes `FSEqu.a`, `FSPrivate.a` du dépôt d'étude, en lecture seule ; aucune ligne n'en est reprise. Constaté dans les sources :

- **Aiguillage.** `SetVolTrap` passe à `SetDir` quand le bit HFS du trap est levé ; `SetDir` est aussi le selector 3 de `_HFSDispatch`. La variante non HFS (`SetVol`) est traitée entièrement par le File Manager, sans jamais atteindre un volume externe.
- **Résolution.** `SetDir` appelle `FndFilName`. Celui-ci détermine le volume par `DtrmV3` (nom de volume, sinon `ioVRefNum` : drive, vRefNum, WD refnum, ou 0 pour le WDCB par défaut), retient le dirID du WDCB éventuel, ou `ioDirID` si le nom ne porte pas de préfixe de volume. Puis `ExtOffLinCk` range le VCB dans `ReqstVol` et rend `extFSErr` pour un volume dont `vcbFSID` est non nul, avant toute lecture du catalogue. `CmdDone` appelle alors `ToExtFS` : le volume externe reçoit la requête avec le chemin non résolu.
- **Effet attendu** (`SetDefDir`, `SetDefWDCB`) : un dossier, sinon `dirNFErr` ; `DefVRefNum` (`$384`, `FSPrivate.a`) reçoit le vRefNum du volume, jamais le WD refnum fourni, car le dossier peut avoir été atteint par un chemin relatif à ce WD ; `DefVCBPtr` (`$352`, `FSEqu.a`) reçoit le VCB ; le WDCB par défaut, à l'offset 2 du tableau `WDCBsPtr`, reçoit `WDVCBPtr`, `WDDirID`, `WDCatHint` à 0 et `WDProcID` copié de `ioWDProcID` (offsets 0, 4, 8, 12 d'après `FSEqu.a`).
- **Appel prévu pour l'external file system.** `SetupDef`, selector `$0E` de `_HFSDispatch`, ajouté le 26 septembre 1985 « for external FS support » à côté de `SetupWDCB` (`$0D`). Il ne passe pas par `FSQueue`, n'accepte que `ioVRefNum`, `ioDirID` et `ioWDProcID`, et fait exactement l'effet ci-dessus. Mamba l'emploie, comme il emploie déjà `SetupWDCB` pour `OpenWD`, plutôt que d'écrire lui-même en mémoire basse.
- **Réponse.** Aucune convention propre : le hook rend son résultat dans D0 et `CmdDone` le poste. `HGetVol` (`GetDir`) et `GetVol` ne consultent que `DefVRefNum` et le WDCB par défaut ; ils n'atteignent pas le volume externe.

## Mise en œuvre

[smb_volume.c](../../../src/extension/smb_volume/smb_volume.c) et [ram_catalog_calls.c](../../../src/extension/ram_volume/ram_catalog_calls.c) servent le trap `$15` (variante HFS) et le selector 3 : le dossier est résolu par la même routine que les autres appels par nom, un fichier donne `dirNFErr`, puis `set_default_directory` ([file_manager.c](../../../src/extension/file_manager.c)) appelle `SetupDef` sur un parameter block statique de l'extension, avec le vRefNum du volume, le dirID trouvé et le `ioWDProcID` de l'appelant.

MambaTest vérifie, sur chaque volume : `HSetVol` à la racine, puis sur un dossier nommé ; après chacun, `HGetVol` rend le vRefNum du volume dans `ioVRefNum` et `ioWDVRefNum` et le dirID attendu, `GetVol` le même vRefNum et le nom du volume ; un fichier ouvert par son seul nom avec `ioVRefNum` 0 est lu dans ce dossier. Sur le volume en mémoire, `HSetVol` relatif à un WD rend aussi le vRefNum et non le WD refnum, et un fichier ou un nom absent sont refusés (`dirNFErr`, `fnfErr`) sans changer le répertoire par défaut. Sur le volume SMB, le dossier est aussi désigné par son seul dirID, et un fichier est refusé. Le répertoire par défaut d'origine est rétabli après chaque groupe.

## Résultats

Matrice des systèmes (`scripts/snow-matrix.sh`, volume en mémoire, profil de diagnostic) : code de sortie 0 dans les six cases, 57 contrôles sur 57 dans chacune.

| Machine | 6.0.8 | 6.0.7 | 7.0.1 |
| --- | --- | --- | --- |
| Plus | 57/57 | 57/57 | 57/57 |
| SE/30 | 57/57 | 57/57 | 57/57 |

Relevé, identique dans les six cases : `HGetVol vref=-77 volume=-77 dir=2` après la racine, `dir=20` après `Dossier`, `dir=22` après `Sous-dossier` relatif au WD, `GetVol vref=-77` à chaque fois ; ouverture par nom relatif, 23 octets lus ; fichier refusé par -120, nom absent par -43, dirID inchangé.

Banc réseau (`scripts/network-bench.sh`, Samba témoin) : code de sortie 0 dans les quatre essais. Les trois contrôles SMB nouveaux passent partout : `HGetVol` rend `-78` et le dirID de `Dossier-200` après `HSetVol` par nom et par dirID, `Fichier-150.txt` est lu par son seul nom (12 octets), un fichier est refusé par -120.

| Profil | Plus | SE/30 |
| --- | --- | --- |
| Diagnostic (`MambaTrace.bin`) | 118/118 | 118/118 |
| Production (`Mamba.bin`) | 61/61 | 61/61 |

Avant ce changement, ces profils comptaient 111 et 58 contrôles ([FN-04](fn-04-document-types-and-applications.md)) ; l'écart correspond aux sept contrôles du profil de diagnostic et aux trois du profil de production.

**Vrai Finder.** L'essai B de FN-04 a été refait sur Plus et SE/30, avec le relevé du hook. La fenêtre du volume s'ouvrant désormais en liste par nom ([FN-05](fn-05-list-view-by-name.md)), `TeachText 1.2` est double-cliqué sur sa ligne, en 100,216, au lieu de 272,165 ; le relevé est pris sur `41D0` octets, car `FD0` n'en contient que les 95 premières entrées :

```bash
MAMBA_FINDER=1 MAMBA_SECONDS=215 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --screenshot-at 105000 --double-click 100,216,110000 --screenshot-at 145000 --keys "150000,{cmd-W}" --keys "155000,{cmd-O}" --screenshot-at 172000 --double-click 162,195,175000 --click 149,219,195000 --screenshot-at 210000 --dump-deref 3F2,-4,41D0
```

| Constat | Plus | SE/30 |
| --- | --- | --- |
| Code de sortie | 0 | 0 |
| `A215 SetVol`, vRefNum -78, juste avant l'`OpenRF` de `TeachText 1.2` : réponse | 0 (entrée 85) | 0 (entrée 86) |
| TeachText lancé depuis le partage, fenêtre « Untitled » | constaté | constaté |
| Dialogue d'ouverture sur « temoin », `Lisez-moi.txt` ouvert, « Fichier temoin Mamba. » | constaté | constaté |

Les autres réponses négatives du relevé ne viennent pas de ce changement : `GetVolParms` (-50, appel non servi), `GetCatInfo` de `TeachText 1.2` hors de son dossier (-43), `Open` de `Lisez-moi.txt` en écriture (-54, puis ouverture en lecture seule), `OpenRF` de « Untitled » (-43).

## Limites

- Exécuté en émulation seulement.
- Aucune application essayée ne dépend du répertoire par défaut posé par le Finder : le lancement de TeachText aboutissait déjà malgré le refus.
- `HSetVol` sur un volume Mamba suit la règle de HFS : après un `HSetVol` sur un dossier, `GetVol` rend le vRefNum du volume, et un `SetVol` sur cette valeur ramène le répertoire par défaut à la racine. C'est le comportement de HFS, que des applications anciennes connaissent mal.

## Révisions

| Date | Révision |
| --- | --- |
| 19 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
