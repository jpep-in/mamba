# MF-02 · Table d'extensions

[English](../../en/notes/mf-02-extension-table.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Un fichier venu d'un système moderne, ou d'un partage dont le serveur ne garde pas de métadonnées Mac, n'a pas de Finder Info.

- Mamba reprend donc la règle de Basilisk II sur un hôte macOS ([file_types.c](../../../src/extension/file_types.c)) :
  1. Finder Info du serveur si type et créateur sont non nuls ;
  2. sinon, la table extension → type/créateur ;
  3. sinon, `????`.
- La table est celle de Basilisk II, recopiée en entier : 57 entrées, même ordre, la première correspondance l'emporte. Source : tableau `e2t_translation` de [extfs_unix.cpp](https://github.com/cebix/macemu/blob/master/BasiliskII/src/Unix/extfs_unix.cpp), (C) 1997-2008 Christian Bauer, GPL-2.0-or-later. Dernier commit du fichier : `e1693eb92bcf13101f55da460b315fd48028c4ed`, 29 juillet 2016.
- Seul écart : la comparaison ignore la casse ASCII, pour « .JPG » ou « .TXT », fréquents sur un partage. Basilisk utilise `strcmp`.
- Vérifié :
  - tests sur l'hôte (`tests/host/test_file_types.c`) ;
  - MambaTest : `Archive.sit` → `SIT!`/`SITx`, `PHOTO.JPG` → `JPEG`/`ogle`, deux témoins sans Finder Info ajoutés au Samba ; 81 contrôles sur 81.
- **Ajouts de Mamba**, consultés après la table de Basilisk II (38 entrées) :
  - formats texte courants aujourd'hui, ouverts par TeachText : `.md`, `.json`, `.xml`, `.csv`, `.log`, `.yml`, `.py`, `.sh`, `READ.ME`… ;
  - formats Macintosh d'époque : Compact Pro `.cpt`, Disk Copy 4.2 `.image`, MacPaint `.mac`.
  - `.a` est écarté : c'est surtout une bibliothèque statique.
  - Vérifié par les tests sur l'hôte seulement ; pas encore repassé en émulation.
  - **Limites** : TeachText s'arrête à 32 Ko de texte, et Mamba ne convertit pas les fins de ligne : un fichier en LF s'affiche sur une seule ligne.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code MF-02 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
