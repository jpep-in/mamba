# FN-03 · Performances de l'ouverture d'un dossier

[English](../../en/notes/fn-03-folder-opening-performance.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Même jour, même banc. Trois changements, chacun mesuré.

- **AAPL `readdirattr`.** Le premier CREATE de la connexion, le listage de la racine au montage, porte un create context `AAPL` de 24 octets :
  - commande `SERVER_QUERY` ;
  - bitmap `SERVER_CAPS` ;
  - capacité client `SUPPORTS_READ_DIR_ATTR`.

  Format relevé dans Samba 4.19 : `libcli/smb/smb2_create_ctx.h`, `vfs_fruit.c` (`check_aapl`), `smb2_trans2.c` (`smbd_marshall_dir_entry`). Si le serveur rend ce bit, les listages passent en `FILE_ID_BOTH_DIRECTORY_INFORMATION`, décodée par Mamba. La zone du nom court y porte :
  - la taille de la resource fork (8 octets) ;
  - 16 octets de Finder Info compressé : type, créateur, flags, puis extended flags et date.

  Il n'y a plus de requête par fichier. Un serveur sans AAPL garde les lots. Samba accepte : `readdirattr 1`, sur Plus et SE/30. Série MambaTest : **40 → 18 requêtes SMB**, pic du bloc de libsmb2 **98 → 73 Ko**, plus longue requête 1 280 → 1 055 ticks.
- **Énumération linéaire.** `child_at` reprend après le dernier index servi (curseur invalidé à chaque changement de table), et `node_new` part d'un indice d'emplacement libre. L'énumération par index de 200 fichiers ne parcourt plus 200 fois la table de 512 nœuds.
- **Positions d'icônes.** Le volume est verrouillé, donc le Finder ne peut pas écrire les positions qu'il calcule, et recommence à chaque ouverture. Mamba donne maintenant `fInited`, une grille de 6 colonnes au pas de 64 points d'après le rang dans le listage, une vue par icônes (`frView` $0100) et un rectangle de fenêtre.

  | Ouverture de `Dossier-200` dans le Finder (Plus, temps émulé après le double-clic) | Durée | Trafic après le double-clic |
  | --- | ---: | --- |
  | Lots de Finder Info (MF-01) | 175 à 290 s | 25 lots de 8 fichiers |
  | AAPL, sans positions | 80 à 100 s | aucun : le listage a eu lieu à l'ouverture de la racine |
  | AAPL et positions | **8 à 15 s** | aucun |

  La capture `--pcap` a montré qu'avec AAPL, il n'y a plus aucun trafic après le double-clic. Le temps restant était du calcul local. L'historique des traps de Snow n'a pas permis d'en désigner l'auteur : le même motif `_UnionRect` apparaît dans la boucle d'attente du Finder. C'est la mesure avec et sans positions qui tranche.
- TeachText ouvre toujours `Lisez-moi.txt` ; MambaTest passe 81 contrôles sur 81.
- L'essai de débit brut ignorait en silence un échec de connexion (un essai manquant au bilan, constaté une fois). Il est maintenant compté comme échec.
- **Reste à mesurer** : la part de l'ouverture qui revient à Mamba (énumération dans le hook) et celle du Finder (dessin de 200 icônes), sur matériel de préférence.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code FN-03 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
