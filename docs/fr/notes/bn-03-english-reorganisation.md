# BN-03 · Réorganisation du code en anglais

[English](../../en/notes/bn-03-english-reorganisation.md)

Révision de base `4a8eb84`, changement publié en `ded907d`. Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo. Statut : exécuté en émulation.

## Objet

Le code, les commentaires, les scripts et les messages des programmes passent en anglais, et les fichiers trop longs sont découpés selon leur responsabilité. Le comportement ne devait pas changer ; cette note consigne la vérification.

## Organisation obtenue

- `src/extension/` : l'INIT, découpé en installation, hook, driver `.Mamba`, CmdDone différé, trace log et appels du File Manager. `ram_volume/` contient le volume en mémoire du profil de diagnostic, `smb_volume/` le volume SMB (session, catalogue, listage, métadonnées, fichiers).
- `src/net/` : transport MacTCP (`tcp_stream.c`) et sockets pour libsmb2 (`socket_shim.c`).
- `src/memory/` : le bloc de libsmb2 (`block_allocator.c`) et la redirection de `malloc`.
- `src/smb2port/` : configuration de libsmb2.
- `src/test_app/` : MambaTest, auparavant un fichier de 2 438 lignes, désormais un module par groupe d'essais ; `tests.h` les énumère.
- `scripts/` : scripts renommés et traduits (`snow-bench.sh`, `network-bench.sh`, `snow-matrix.sh`, `trace-log.py`…) ; `tests/host/`.

Le rapport de MambaTest s'écrit entre `MAMBA-BEGIN` et `MAMBA-END`, avec une ligne `PASS` ou `FAIL` par contrôle, puis `summary RAM volume: …` et `summary total: …`. Les fichiers déposés par le banc dans le System Folder s'appellent « Mamba Host », « Mamba Account » et « Mamba Connect » ; les variables correspondantes sont `MAMBA_HOST`, `MAMBA_ACCOUNT` et `MAMBA_CONNECT`.

## Vérification

| Essai | Commande | Résultat |
| --- | --- | --- |
| Construction | `cmake --build build/retro68` | trois cibles, sans avertissement |
| Tests sur l'hôte | `tests/host/run.sh` | allocateur et table d'extensions réussis |
| Matrice | `scripts/snow-matrix.sh` | 53/53 dans les six cases (Plus et SE/30 × 6.0.8, 6.0.7, 7.0.1) |
| Banc réseau, diagnostic | `scripts/network-bench.sh`, puis `MAMBA_MACHINE=SE30` | 93/93 sur Plus et sur SE/30, sous 6.0.8 |
| Banc réseau, production | `MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh` | 40/40 sur Plus et sur SE/30, sous 6.0.8 |
| Vrai Finder | `MAMBA_FINDER=1`, Plus, commande de [SM-03](sm-03-smb-volume.md) avec `Lisez-moi.txt` en 346,105 | volume « temoin » monté, fenêtre de 7 éléments, `Dossier-400` ouvert, `Lisez-moi.txt` lu par TeachText |

Les résultats sont identiques à ceux obtenus avant la réorganisation.

## Limites

Ne sont pas traduits : `tools/snow-runner`, qui écrit toujours `serie-a.log` et `ecran-MS.png`, le dossier `experiments/`, et les dossiers locaux `build/snow/reseau` et `build/snow/systemes`, conservés pour ne pas déplacer les images du poste.

## Révisions

| Date | Révision |
| --- | --- |
| 18 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
