# MM-02 · Mémoire sur un Plus de 4 Mo

[English](../../en/notes/mm-02-memory-on-4mb-plus.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Constaté le 17 octobre 2026 sous Snow (Plus, 4 Mo, System 6.0.8), avec le `sysz` de 512 Ko. MambaTest mesure la taille du system heap, sa place libre (`FreeMem`) et son plus grand bloc libre (`MaxBlock`).

| Configuration | System heap | Libre (plus grand bloc) | Libre pour les applications |
| --- | ---: | ---: | ---: |
| Image réseau (MacTCP, DaynaPORT, AppleTalk), sans Mamba | 325 288 | 12 778 (11 824) | 3 477 506 |
| Image réseau, avec Mamba, au démarrage | 833 192 | 27 170 (26 216) | 2 969 602 |
| Même session, après démontage et libération du bloc de libsmb2 | 833 192 | 188 854 (163 848) | inchangé |
| Même session, après une nouvelle connexion | 833 192 | 24 998 (24 608) | inchangé |
| Image de base, sans Mamba | 165 794 | 15 974 (15 910) | — |
| Image de base, avec Mamba | 669 516 | 26 190 (25 910) | — |

- **Coût de Mamba** : le `sysz` agrandit le system heap d'environ 496 Ko, que **les applications perdent** (3,40 → 2,90 Mo libres). Le system heap garde ensuite environ 27 Ko libres d'un seul tenant, plus qu'avant Mamba : la marge du `sysz` couvre l'INIT et ses réservations.
- **Libération du bloc de libsmb2** : elle rend environ 160 Ko au system heap, d'un seul tenant, mais **pas aux applications**. Sous System 6, le system heap ne rétrécit pas après le démarrage. Cette place ne sert qu'aux drivers, desk accessories et polices chargés ensuite, et à une nouvelle connexion de Mamba.
- **Après une nouvelle connexion**, il reste environ 2 Ko de moins qu'au démarrage : fragmentation, ou allocation de MacTCP pendant la session. Ce n'est pas expliqué, et à surveiller sur plusieurs cycles.
- **Répartition des 512 Ko** : code et données 186 Ko, BSS 70 Ko (dont la table des nœuds, environ 47 Ko), allocation blocks du volume en mémoire 64 Ko, bloc de libsmb2 128 Ko, pile privée 32 Ko.
- **Pistes pour un profil de production**, non faites :
  - sans le volume en mémoire, qui ne sert qu'au diagnostic (64 Ko d'allocation blocks, plus son code et sa table) ;
  - une pile privée de 8 Ko (2,3 Ko utilisés) ;
  - un bloc ramené près de son pic mesuré (73 Ko).
  - Ordre de grandeur : un `sysz` d'environ 350 Ko, soit 150 Ko de plus pour les applications. À mesurer.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code MM-02 ; liens et noms de fichiers mis à jour. |
| 18 octobre 2026 | Les coûts mesurés ici ont augmenté avec le repli AppleDouble : voir [MF-03](mf-03-streams-without-aapl-and-appledouble.md). |
| 19 octobre 2026 | Les coûts mesurés ici ont augmenté avec la place gardée pour MacTCP : voir [CH-02](ch-02-chooser-connection.md). |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
