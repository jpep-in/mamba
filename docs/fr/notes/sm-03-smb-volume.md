# SM-03 · Volume SMB

[English](../../en/notes/sm-03-smb-volume.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Second volume, servi par SMB : énumération de la racine, `Open` et `Read` de `temoin-64k.txt` par MambaTest, puis affichage et ouverture par le Finder. Mesurer la plus longue attente dans le hook et la pile utilisée.

- **Résultat, 17 octobre 2026**, en émulation (Snow, Plus et SE/30, System 6.0.8, révision de base 3d1196f plus ce changement). Rien n'a été exécuté sur matériel, ni sous 6.0.7 ou 7.0.1 : le banc réseau n'a qu'une image 6.0.8.
- **Volume** ([smb_volume](../../../src/extension/smb_volume)). Après la connexion (`Control` 129), MambaTrace monte un second volume sur son propre drive (dQFSID `'MM'`) :
  - `vRefNum` -78, signature `$4244`, verrouillé (`vcbAtrb` `$8080`), nommé d'après le partage ;
  - le hook lui passe `MountVol` sur ce drive et toute requête dont `ReqstVol` désigne son VCB ;
  - servis : `GetCatInfo`, `GetFileInfo`, `Open`, `OpenRF`, `Read`, `GetEOF`, `GetFPos`, `SetFPos`, `Close`, `GetVolInfo`, `UnmountVol`, `OpenWD` de la racine ;
  - toute écriture rend `wPrErr`.
- **Nœuds** :
  - une table de 512 nœuds, dossiers listés à la demande par `smb2_opendir` ;
  - noms UTF-8 vers MacRoman (ASCII et Latin-1). Un nom avec `:` ou de plus de 31 octets est écarté et compté, pas tronqué ;
  - le nom UTF-8 n'est gardé, dans le bloc de libsmb2, que s'il diffère du nom MacRoman ;
  - table ou bloc plein : la liste partielle est retirée et le dossier rend `memFullErr`, plutôt qu'une valence fausse ;
  - type et créateur d'après l'extension (`.txt` → `TEXT`/`ttxt`), en attendant `AFP_AfpInfo` ;
  - le fichier `Desktop` exigé par le Finder sur un volume verrouillé est synthétisé.
- **MambaTest** (`scripts/network-bench.sh`) : 74 contrôles sur 74, sur Plus comme sur SE/30. On y vérifie :
  - l'énumération de la racine, et la valence 200 de `Dossier-200` ;
  - la lecture de `temoin-64k.txt` par `FSRead` (blocs de 4 Ko), `cksum` 1434117245 ;
  - le refus d'écriture ;
  - le démontage, refusé tant qu'un fichier est ouvert ;
  - le refus de l'uninstall tant que le volume est monté.
- **Les essais réseau passent désormais avant ceux du volume en mémoire**, qui finissent par l'uninstall. L'uninstall retire aussi le drive SMB.
- **Finder réel.** `MAMBA_FINDER=1 scripts/network-bench.sh` garde le vrai Finder et place MambaTest à la racine, en mode connexion seule (fichier « Mamba Connect », à la manière du Chooser). Un double-clic sur MambaTest connecte et monte, puis rend la main au Finder ; l'icône « temoin » apparaît sur le bureau. On constate ensuite :
  - la fenêtre du volume : cadenas, 3 éléments, icônes TeachText ;
  - `Dossier-200` ouvert avec ses 200 éléments ;
  - `Lisez-moi.txt` ouvert par double-clic. Le Finder, puis TeachText 1.2, préviennent que le document est verrouillé, puis TeachText affiche « Fichier temoin Mamba. ».

  Commande du dernier essai (18 octobre 2026 ; avec sept éléments à la racine du partage, `Lisez-moi.txt` est en 346,105) :
  ```
  MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin MAMBA_FINDER=1 MAMBA_SECONDS=205 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --double-click 346,105,125000 --click 113,167,165000 --click 149,219,185000 --screenshot-at 203000
  ```
- **Mesures**, par le `Status` 129 du driver `.Mamba`, après les essais de MambaTest :

  | | Plus | SE/30 |
  | --- | ---: | ---: |
  | Pile privée touchée (sur 32 Ko) | 5 676 o | 5 756 o |
  | Plus longue requête dans le hook | 1 122 ticks | 568 ticks |
  | Lecture de 64 Ko par `FSRead` | 4 180 ticks | 1 926 ticks |
  | Pic du bloc de libsmb2 (sur 128 Ko) | 110 972 o | 110 972 o |

  Les durées sont celles de Snow, faussées par son NAT ([libsmb2 sur MacTCP](nt-02-libsmb2-on-mactcp.md#durées--ce-que-snow-fausse)) ; elles ne valent que pour comparer. La plus longue requête est le listage de `Dossier-200`. La lecture par `FSRead` coûte une requête SMB par bloc de 4 Ko (lecture anticipée ajoutée en SM-04).
- **Limites constatées** :
  - **bloc** : le pic vient du listage de 200 entrées, que libsmb2 garde entier en mémoire jusqu'à `smb2_closedir` (réglé par SM-04 ci-dessous) ;
  - **CmdDone différé** : le contrôle « remise en FSQueue » dépend de l'instant du réveil de la VBL task par rapport aux appels de MambaTest. Il a échoué une fois sur cinq passages, une fois MacTCP actif ;
  - **pas encore faits** : WDCB de sous-dossier (`OpenWD` hors racine rend `dirNFErr`), resource forks, Finder Info serveur, perte réseau, déconnexion au démontage. Une taille de plus de 2 Go est encore ramenée à `$7FFFFFFF` ;
  - la capacité affichée (32 Mo) vient de valeurs fixes du VCB, pas du serveur.
- **`sysz`** porté à 512 Ko pour le code du volume SMB et sa table de nœuds.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code SM-03 ; liens et noms de fichiers mis à jour. |
| 18 octobre 2026 | La racine du partage a changé depuis : les coordonnées actuelles des essais dans le Finder sont dans [FN-04](fn-04-document-types-and-applications.md). |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
