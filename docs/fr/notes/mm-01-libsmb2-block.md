# MM-01 · Bloc de libsmb2

[English](../../en/notes/mm-01-libsmb2-block.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Allocateur à premier ajustement avec fusion des blocs libres, sur un bloc fixe. Tests purs sur l'hôte : motifs d'allocation, fusion, échec propre quand le bloc est plein. Puis la session MambaTest entièrement dans le bloc de libsmb2 : pic, fragmentation, nombre d'échecs.

- **Résultat, 17 octobre 2026.** Tests sur l'hôte réussis (`tests/host/run.sh`, sous AddressSanitizer et UBSan). Dans MambaTest, `malloc`, `free`, `realloc`, `calloc` et les variantes `_r` de newlib sont détournés vers le bloc de libsmb2 ([malloc_redirect.c](../../../src/memory/malloc_redirect.c)) ; la carte de liaison confirme que ce `malloc` est retenu.
- Session complète (NTLMSSP, énumération, lecture de 64 Ko) dans un bloc de 256 Ko : 136 allocations, 136 libérations, aucun échec, pic de **19 160 octets**, bloc cohérent et vide à la fin.
- Les sockets (environ 13 Ko chacune) et le tampon de flux MacTCP (32 Ko) sont encore pris par `NewPtr` : à réserver au démarrage dans le code résident.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code MM-01 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
