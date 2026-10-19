# MM-03 · Profil de production

[English](../../en/notes/mm-03-production-profile.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Même jour, même banc.

- **Construction** : la cible CMake `Mamba` construit l'extension `Mamba.bin` depuis les mêmes sources, avec `MAMBA_PRODUCTION`. `MambaTrace` reste le profil de diagnostic.
- **Ce que change le profil** :
  - sans volume en mémoire : la constante `kMemoryVolume` vaut 0, et `--gc-sections` retire le code qui n'est plus appelé ;
  - journal de 32 entrées au lieu de 400, sa capacité étant désormais écrite dans l'en-tête ;
  - pile privée de 12 Ko ;
  - bloc de libsmb2 de 112 Ko ;
  - `sysz` de 360 Ko.
- **Tailles** : code et données 172 Ko (contre 188), BSS 48 Ko (contre 69).
- **Banc** : `MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh` donne 40 contrôles sur 40 sur Plus et sur SE/30 ; les essais du volume en mémoire sont sautés.

| Plus 4 Mo, image réseau | System heap | Libre (plus grand bloc) | Libre pour les applications |
| --- | ---: | ---: | ---: |
| Sans Mamba | 325 288 | 12 778 (11 824) | 3 477 506 |
| Diagnostic, `MambaTrace` | 833 192 | 27 170 (26 216) | 2 969 602 |
| **Production, `Mamba`** | **679 046** | **12 778 (11 824)** | **3 123 744** |
| Production, après libération du bloc de libsmb2 | 679 046 | 137 598 (126 984) | inchangé |

- **Coût pour les applications** : environ 346 Ko au lieu de 496 Ko, **soit 150 Ko de gagnés**.
- Le system heap garde après démarrage exactement la place libre qu'il avait sans Mamba (12 778 octets) : le `sysz` couvre l'extension, sans plus. Sur SE/30 : 20 880 octets libres.
- **Mesures** : pile utilisée 2,2 Ko sur 12, bloc au pic 73 Ko sur 112 (avec AAPL). Sans AAPL, le pic mesuré en MF-01 était de 98 Ko : la marge reste suffisante.
- **Vrai Finder** avec `Mamba.bin` : seul « temoin » est sur le bureau, et `Dossier-200` s'ouvre avec ses 200 documents.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code MM-03 ; liens et noms de fichiers mis à jour. |
| 18 octobre 2026 | Les coûts mesurés ici ont augmenté avec le repli AppleDouble : voir [MF-03](mf-03-streams-without-aapl-and-appledouble.md). |
| 19 octobre 2026 | Les coûts mesurés ici ont augmenté avec la place gardée pour MacTCP : voir [CH-02](ch-02-chooser-connection.md). |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
