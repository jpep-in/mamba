# MF-01 · Sous-dossiers et métadonnées Macintosh

[English](../../en/notes/mf-01-subfolders-and-metadata.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Même jour, même banc ; 80 contrôles sur 80, sur Plus et sur SE/30.

- **WDCB** :
  - `OpenWD` hors de la racine passe par `SetupWDCB` (`_HFSDispatch` $0D), comme sur le volume en mémoire ;
  - `CloseWD` efface le WDCB reçu dans D1 ;
  - `GetVolInfo` rend la valence du dossier du WDCB reçu dans A3, désormais transmis à MambaSMB ;
  - le dossier de départ d'une requête vient du WD refnum ou du WDCB par défaut.
  - Vérifié par MambaTest sur `Dossier-200` : recyclage du WDCB, `GetWDInfo`, valence 200, `GetFInfo` relatif au WD, `CloseWD`.
- **Finder Info et resource fork**, d'après la représentation de Samba `vfs_fruit` et du client SMB de macOS :
  - flux `AFP_AfpInfo` : 60 octets, « AFP\0 », version `$00000100`, écrite en big-endian, puis le Finder Info à l'offset 16 ;
  - flux `AFP_Resource` : la resource fork, dont la taille vient de la réponse au CREATE.
  - Chaque fichier coûte deux requêtes composées (CREATE, READ, CLOSE et CREATE, CLOSE), faites au premier besoin.
  - Des `fdFlags`, seuls l'invisibilité, le bundle et le nom verrouillé sont gardés : `fInited` et la position viennent d'un autre Finder.
  - Le témoin `Avec-ressources`, sans extension, ressort en `TEXT`/`ttxt`. Sa resource fork de 333 octets est lue par `OpenRF`, et **la ressource `'STR '` 128 est lue par le Resource Manager** (`OpenRFPerm`, `Get1Resource`).
  - Dans le vrai Finder, il a l'icône de document TeachText.
  - Le Samba témoin reçoit `fruit:resource = stream` et ce fichier ([entrypoint.sh](../../../scripts/samba/entrypoint.sh)).
- **Piège constaté** : dans une requête composée, libsmb2 ne lit pas forcément les données d'un READ dans le buffer fourni ; `rep->data` les désigne toujours.
- **Lots** :
  - le Finder qui ouvre un dossier interroge chaque fichier ;
  - les métadonnées sont donc lues par lots de 8 fichiers du même dossier, toutes les requêtes en vol ensemble.
  - Deux obstacles sont apparus, mesurés puis corrigés :
    - **`SMB2_MAX_VECTORS`** : chaque `smb2_pdu` porte deux tableaux de 256 iovecs, environ 6 Ko sur 68000. Un lot épuisait le bloc de libsmb2, 127 Ko sur 128. Le correctif [0002](https://github.com/jpep-in/mamba/blob/bf42907/patches/libsmb2/0002-max-vectors-configurable.patch) le rend réglable, et CMake le fixe à 32. Une chaîne de Mamba en emploie une dizaine ; la boucle d'écriture de `socket.c` ne vérifie pas cette borne pour une requête composée.
      - Pic après connexion : 65 → 51 Ko.
      - Pile privée utilisée : 5,3 → 2,3 Ko.
    - **Un `TCPSend` à la fois** : MacTCP envoie depuis le buffer de l'appelant et n'achève `TCPSend` qu'à l'acquittement. L'adaptateur n'acceptait donc qu'une requête par aller-retour. Il a maintenant un second tampon de 8 Ko, qui accumule pendant l'envoi en cours ([socket_shim.c](../../../src/net/socket_shim.c)).
  - La capture `--pcap` montre ensuite chaque lot parti en une seule rafale d'environ 5 Ko.
- **Coût** :
  - sous Snow, environ 0,75 s réelle par lot, imputable au NAT : `Dossier-200` s'ouvre entre 300 et 418 s émulées, contre moins de 25 s sans métadonnées ;
  - pic du bloc de libsmb2 : 98 Ko sur 128 (connexion, deux tampons d'envoi, un lot).
  - **À faire** : l'extension AAPL `readdirattr` de macOS et `vfs_fruit` rendrait le Finder Info dans la réponse à QUERY_DIRECTORY, en une requête par dossier. libsmb2 ne la demande pas. Un serveur sans AAPL garderait les lots.
- **Échecs passagers constatés** : une connexion libsmb2 de MambaTest refusée par le relais (ECONNREFUSED) juste après la fermeture de la précédente, une fois sur SE/30 ; et le contrôle de la remise en FSQueue, déjà noté. Les deux ont réussi au passage suivant.
- Délai dépassé pendant un lot : le lot est abandonné, et aucun autre ne part tant que ses réponses ne sont pas arrivées. Les fichiers concernés gardent le type d'après l'extension.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code MF-01 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
| 15 décembre 2026 | Patch repris par libsmb2 en amont et retiré du dépôt : lien vers sa dernière version dans l'historique ([SM-14](sm-14-libsmb2-7.md)). |
