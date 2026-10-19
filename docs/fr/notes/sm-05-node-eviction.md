# SM-05 · Éviction dans la table des nœuds

[English](../../en/notes/sm-05-node-eviction.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Même jour, même banc ; 85 contrôles sur 85, sur Plus et sur SE/30.

- **Le problème** : 512 nœuds pour tout le volume, réservés au démarrage, sans retrait. Une fois remplis, le dossier suivant rendait `memFullErr`.
- **Éviction LRU** :
  - chaque dossier porte une date d'usage, un compteur mis à jour à chaque `list_dir` ;
  - quand la table est pleine, les fichiers du dossier listé le moins récemment utilisé sont oubliés, et il sera relu à la demande ;
  - jamais évincés : les dossiers (leurs dirID sont dans les WDCB, les fenêtres du Finder et Standard File), les fichiers ouverts (FCB), le Desktop, et le dossier en cours de listage.
  - À la relecture, les enfants gardés sont reconnus par FileId, ou par nom, et réutilisés.
- **IDs stables** :
  - dérivés du FileId de 64 bits ;
  - **Samba rend des FileId nuls à un client AAPL** (constaté ; vraisemblablement `fruit:zero_file_id`, non vérifié dans les sources). Dans ce cas, l'ID est un FNV-1a 32 bits du dirID parent et du nom côté serveur, donc stable d'une relecture à l'autre, sauf renommage ;
  - une collision bascule sur une numérotation de repli au-delà de `$40000000`, et elle est comptée.
- **Index par ID** : `node_by_id`, appelé à chaque requête, passe d'un parcours des 512 nœuds à une table de hachage de 256 chaînes.
- **Valences différées** :
  - SMB ne donne pas le nombre d'éléments d'un dossier sans le lister ;
  - `fill_dir` listait donc chaque sous-dossier rencontré dans l'énumération de son parent : ouvrir la racine lisait `Dossier-200` et `Dossier-400` en entier, et provoquait deux évictions inutiles ;
  - désormais, un sous-dossier jamais lu rend une valence 0 dans l'énumération de son parent, et n'est listé que s'il est désigné directement ;
  - dans le vrai Finder, `Dossier-200` s'ouvre toujours avec ses 200 éléments.
- **Démontage** : la table est vidée, et les noms UTF-8 et le tampon de lecture anticipée reviennent au bloc de libsmb2 (71 → 55 Ko occupés). La table reste dans le BSS de l'INIT et le bloc de libsmb2 dans le system heap, que System 6 ne rend pas aux applications. Libérer le bloc de libsmb2 et les tampons MacTCP relève de la déconnexion, prochaine étape.
- **Fermeture d'une fenêtre du Finder** : le File Manager n'en sait rien, car l'énumération par index est sans état. Le LRU en tient lieu : un dossier qui n'est plus affiché n'est plus interrogé et vieillit.
- **MambaTest**, avec le témoin `Dossier-400` ajouté au Samba :
  - 609 entrées pour 512 nœuds ;
  - un fichier ouvert de `Dossier-200` reste lisible pendant l'éviction ;
  - `Fichier-150.txt` garde son ID après relecture ;
  - le bloc de libsmb2 revient au démontage.

  Série MambaTest : 2 évictions, 599 nœuds oubliés (4 et 1 199 avant les valences différées), 18 requêtes SMB au lieu de 30, plus longue requête 1 683 → 1 114 ticks (Plus).
- **Mémoire** : le BSS de MambaTrace passe à 70 Ko ; la table vaut maintenant environ 47 Ko (nœuds d'environ 92 octets). Code et données font 186 Ko. La marge restante dans le `sysz` de 512 Ko est d'environ 30 Ko, à surveiller.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code SM-05 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
