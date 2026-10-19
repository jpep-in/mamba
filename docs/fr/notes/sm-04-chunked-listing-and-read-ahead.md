# SM-04 · Listage par morceaux et lecture anticipée

[English](../../en/notes/sm-04-chunked-listing-and-read-ahead.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Même jour, même banc.

- **Listage** par l'API raw de libsmb2, sans modifier la bibliothèque :
  - `smb2_cmd_create_async`, puis `smb2_cmd_query_directory_async` avec des réponses d'au plus 16 Ko, puis `smb2_cmd_close_async` ;
  - chaque réponse est décodée par `smb2_decode_fileidfulldirectoryinformation` directement dans la table des nœuds, et libérée avec la PDU.
  - Avant, `smb2_opendir` demandait des réponses de 64 Ko (`DEFAULT_OUTPUT_BUFFER_LENGTH`) et gardait toute la liste jusqu'à `smb2_closedir`.
  - Les entrées arrivent maintenant dans l'ordre du serveur : `smb2_opendir` les inversait, en ajoutant chacune en tête de liste. Les positions dans le Finder changent donc (`Dossier-200` en deuxième).
- **Lecture anticipée** :
  - un tampon de 16 Ko, pris dans le bloc de libsmb2 au premier usage, partagé par les fichiers ouverts et invalidé à leur fermeture ;
  - une lecture plus courte le remplit depuis sa position ; une plus longue va directement dans le buffer de l'appelant.

  | | Plus avant | Plus après | SE/30 avant | SE/30 après |
  | --- | ---: | ---: | ---: | ---: |
  | Lecture de 64 Ko par `FSRead` de 4 Ko (ticks) | 4 180 | 1 483 | 1 926 | 896 |
  | Requêtes SMB de toute la série | 19 | 14 | 19 | 14 |
  | Pic du bloc de libsmb2 (octets) | 110 972 | 72 572 | 110 972 | 72 572 |
  | Plus longue requête dans le hook (ticks) | 1 122 | 1 303 | 568 | 810 |

- **Pic du bloc de libsmb2.** Juste après la connexion, qui comprend le listage de la racine au montage, il est déjà de 64 580 octets. Le flux MacTCP (tampon de 32 Ko) et les tampons de la socket en font l'essentiel. Le listage de `Dossier-200` n'ajoute plus qu'environ 8 Ko : un dossier plus grand est désormais borné par la table de 512 nœuds, et non plus par le bloc de libsmb2.
- **Plus longue requête.** Elle reste le listage de `Dossier-200`, qui demande désormais deux réponses QUERY_DIRECTORY au lieu d'une ; les durées de Snow ne valent que pour comparer.
- MambaTest passe toujours 74 contrôles sur 74, sur Plus et SE/30. Dans le vrai Finder, `Dossier-200` s'ouvre avec ses 200 éléments (double-clic en 120,128).

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code SM-04 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
