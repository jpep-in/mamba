# M5 : où et quand faire tourner le client SMB

Note de décision, 17 octobre 2026. Statut : **option C retenue**, exécutée en émulation par les expériences E1 à E3 ci-dessous ; le passage à B reste conditionné aux critères de fin de note.

## Problème

Le volume Mamba doit être servi par SMB : chaque requête du File Manager (`GetCatInfo`, `Open`, `Read`…) devient une ou plusieurs requêtes SMB par libsmb2, sur le transport MacTCP asynchrone ([libsmb2 sur MacTCP](libsmb2-mactcp.md)). Trois contraintes, constatées dans ce dépôt :

1. **Pas d'arrière-plan sous System 6 sans MultiFinder.** Seuls l'extension, ses drivers et ses tâches d'interruption tournent pendant que le Finder ou une application est actif. libsmb2 doit donc vivre dans le code résident.
2. **Une requête synchrone bloque l'application dans le File Manager.** L'appelant d'un `PBReadSync` boucle sur `ioResult` sans appeler `SystemTask`. Un driver qui ne reçoit du temps que par `accRun` (`dNeedTime`) ne tourne donc pas pendant cette attente.
3. **Le hook s'exécute dans `CmdDone`**, avec le File Manager occupé ; une réentrée dans le File Manager y est interdite. Les routines de fin de MacTCP et les VBL tasks s'exécutent au niveau d'interruption, où le Memory Manager est interdit.

libsmb2 alloue beaucoup : de 225 à 643 allocations par session, avec des pics de 34 à 81 Ko sur l'hôte ([sonde](../../experiments/libsmb2/README.md)). Ses chemins de code font aussi appel à `time()`, et à stdio pour `NTLM_USER_FILE`.

## Options

**A. Temps périodique du driver** (`accRun` par `SystemTask`). Simple, mais exclu par la contrainte 2 : une lecture synchrone attendrait indéfiniment.

**B. Tout au niveau d'interruption**, à la manière d'AppleShare sur ATP. libsmb2 est poussée par les routines de fin de MacTCP et par une VBL task, avec un allocateur privé et sans aucun trap qui déplace la mémoire. C'est la seule voie qui sert aussi les appels asynchrones sans bloquer. Coûts :
- tout le code de libsmb2 tourne au niveau d'interruption, y compris le hachage NTLM et la signature ;
- il faut une pile privée (cadres de plus de 2 Ko) ;
- tout chemin qui appelle un trap interdit doit être neutralisé.

**C. Pompage synchrone dans le hook, puis B pour l'asynchrone.**
- Pour une requête synchrone, le hook (niveau application, File Manager occupé) fait tourner libsmb2 et MacTCP jusqu'à la réponse, avec un délai borné, puis rend le résultat comme aujourd'hui.
- Les routines de fin de MacTCP continuent de tourner pendant ce temps : la boucle ne fait que constater leur état.
- libsmb2 alloue dans un **bloc** qui lui est propre, un nonrelocatable block pris au démarrage dans le system heap et sous-alloué par Mamba, sans appel au Memory Manager pendant la requête.
- Les autres volumes attendent pendant ce temps, comme pour toute requête synchrone d'un volume lent.
- Les requêtes asynchrones sont d'abord servies de la même façon, avec un CmdDone immédiat, puis passent à B.

## Proposition

Commencer par **C**, parce qu'elle donne vite un volume réel et que ses briques servent aussi à B. Les trois serviront de toute façon :
- le bloc de libsmb2, sans Memory Manager ;
- libsmb2 liée dans l'INIT ;
- la connexion portée par le driver `.Mamba`.

La connexion au partage est d'abord demandée par une application : un `Control` du driver `.Mamba`, à la manière du Chooser pour AppleShare. Elle n'est pas faite au démarrage, où MacTCP n'est pas forcément prêt.

## Expériences

- **E1, bloc de libsmb2.** Allocateur à premier ajustement avec fusion des blocs libres, sur un bloc fixe. Tests purs sur l'hôte : motifs d'allocation, fusion, échec propre quand le bloc est plein. Puis la session MambaTest entièrement dans le bloc de libsmb2 : pic, fragmentation, nombre d'échecs.
  - **Résultat, 17 octobre 2026.** Tests sur l'hôte réussis (`tests/host/run.sh`, sous AddressSanitizer et UBSan). Dans MambaTest, `malloc`, `free`, `realloc`, `calloc` et les variantes `_r` de newlib sont détournés vers le bloc de libsmb2 ([malloc_redirect.c](../../src/memory/malloc_redirect.c)) ; la carte de liaison confirme que ce `malloc` est retenu.
  - Session complète (NTLMSSP, énumération, lecture de 64 Ko) dans un bloc de 256 Ko : 136 allocations, 136 libérations, aucun échec, pic de **19 160 octets**, bloc cohérent et vide à la fin.
  - Les sockets (environ 13 Ko chacune) et le tampon de flux MacTCP (32 Ko) sont encore pris par `NewPtr` : à réserver au démarrage dans le code résident.
- **E2, résident.** libsmb2, tcp_stream, l'adaptateur et le bloc de libsmb2 liés dans MambaTrace. Mesurer la taille du code et du BSS, le `sysz` nécessaire, et le system heap restant sur un Plus de 4 Mo.
  - **Résultat, 17 octobre 2026.** libsmb2, tcp_stream, l'adaptateur et le bloc de libsmb2 sont liés dans MambaTrace ([smb_volume](../../src/extension/smb_volume)).
    - L'extension passe à 124 Ko de code, 34 Ko de données et 23 Ko de BSS. Le `sysz` est porté à 448 Ko : allocation blocks du volume (64 Ko), bloc de libsmb2 (128 Ko), pile privée (32 Ko). Sur le Plus de 4 Mo, il reste 38 Ko libres dans le system heap.
    - Le `Control` 129 du driver `.Mamba`, appelé par MambaTest, connecte l'extension au partage témoin (NTLMSSP) en 840 ticks, sur la pile privée ; le mot de passe est effacé de la structure.
    - **Piège constaté** : sur la pile privée, logée dans le system heap, le « stack sniffer » de la VBL (`VerticalRetraceMgr.a`) arrête le Mac sur « stack collision with heap » (`dsStknHeap`), car la pile est sous `ApplZone->bkLim`. Comme le SCSI Manager 4.3 d'Apple, on garde `StkLowPt` et on le met à zéro le temps du travail sur la pile privée.
- **E3, volume SMB.** Second volume, servi par SMB : énumération de la racine, `Open` et `Read` de `temoin-64k.txt` par MambaTest, puis affichage et ouverture par le Finder. Mesurer la plus longue attente dans le hook et la pile utilisée.
  - **Résultat, 17 octobre 2026**, en émulation (Snow, Plus et SE/30, System 6.0.8, révision de base 3d1196f plus ce changement). Rien n'a été exécuté sur matériel, ni sous 6.0.7 ou 7.0.1 : le banc réseau n'a qu'une image 6.0.8.
  - **Volume** ([smb_volume](../../src/extension/smb_volume)). Après la connexion (`Control` 129), MambaTrace monte un second volume sur son propre drive (dQFSID `'MM'`) :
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
    | Pic de le bloc de libsmb2 (sur 128 Ko) | 110 972 o | 110 972 o |

    Les durées sont celles de Snow, faussées par son NAT ([libsmb2 sur MacTCP](libsmb2-mactcp.md#durées--ce-que-snow-fausse)) ; elles ne valent que pour comparer. La plus longue requête est le listage de `Dossier-200`. La lecture par `FSRead` coûte une requête SMB par bloc de 4 Ko (lecture anticipée ajoutée en E3 bis).
  - **Limites constatées** :
    - **bloc** : le pic vient du listage de 200 entrées, que libsmb2 garde entier en mémoire jusqu'à `smb2_closedir` (réglé par E3 bis ci-dessous) ;
    - **CmdDone différé** : le contrôle « remise en FSQueue » dépend de l'instant du réveil de la VBL task par rapport aux appels de MambaTest. Il a échoué une fois sur cinq passages, une fois MacTCP actif ;
    - **pas encore faits** : WDCB de sous-dossier (`OpenWD` hors racine rend `dirNFErr`), resource forks, Finder Info serveur, perte réseau, déconnexion au démontage. Une taille de plus de 2 Go est encore ramenée à `$7FFFFFFF` ;
    - la capacité affichée (32 Mo) vient de valeurs fixes du VCB, pas du serveur.
  - **`sysz`** porté à 512 Ko pour le code du volume SMB et sa table de nœuds.
- **E3 bis, listage par morceaux et lecture anticipée.** Même jour, même banc.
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
    | Pic de le bloc de libsmb2 (octets) | 110 972 | 72 572 | 110 972 | 72 572 |
    | Plus longue requête dans le hook (ticks) | 1 122 | 1 303 | 568 | 810 |

  - **Pic du bloc de libsmb2.** Juste après la connexion, qui comprend le listage de la racine au montage, il est déjà de 64 580 octets. Le flux MacTCP (tampon de 32 Ko) et les tampons de la socket en font l'essentiel. Le listage de `Dossier-200` n'ajoute plus qu'environ 8 Ko : un dossier plus grand est désormais borné par la table de 512 nœuds, et non plus par le bloc de libsmb2.
  - **Plus longue requête.** Elle reste le listage de `Dossier-200`, qui demande désormais deux réponses QUERY_DIRECTORY au lieu d'une ; les durées de Snow ne valent que pour comparer.
  - MambaTest passe toujours 74 contrôles sur 74, sur Plus et SE/30. Dans le vrai Finder, `Dossier-200` s'ouvre avec ses 200 éléments (double-clic en 120,128).
- **E4, sous-dossiers et métadonnées Macintosh.** Même jour, même banc ; 80 contrôles sur 80, sur Plus et sur SE/30.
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
    - Le Samba témoin reçoit `fruit:resource = stream` et ce fichier ([entrypoint.sh](../../experiments/libsmb2/samba/entrypoint.sh)).
  - **Piège constaté** : dans une requête composée, libsmb2 ne lit pas forcément les données d'un READ dans le buffer fourni ; `rep->data` les désigne toujours.
  - **Lots** :
    - le Finder qui ouvre un dossier interroge chaque fichier ;
    - les métadonnées sont donc lues par lots de 8 fichiers du même dossier, toutes les requêtes en vol ensemble.
    - Deux obstacles sont apparus, mesurés puis corrigés :
      - **`SMB2_MAX_VECTORS`** : chaque `smb2_pdu` porte deux tableaux de 256 iovecs, environ 6 Ko sur 68000. Un lot épuisait le bloc de libsmb2, 127 Ko sur 128. Le correctif [0002](../../patches/libsmb2/0002-max-vectors-configurable.patch) le rend réglable, et CMake le fixe à 32. Une chaîne de Mamba en emploie une dizaine ; la boucle d'écriture de `socket.c` ne vérifie pas cette borne pour une requête composée.
        - Pic après connexion : 65 → 51 Ko.
        - Pile privée utilisée : 5,3 → 2,3 Ko.
      - **Un `TCPSend` à la fois** : MacTCP envoie depuis le buffer de l'appelant et n'achève `TCPSend` qu'à l'acquittement. L'adaptateur n'acceptait donc qu'une requête par aller-retour. Il a maintenant un second tampon de 8 Ko, qui accumule pendant l'envoi en cours ([socket_shim.c](../../src/net/socket_shim.c)).
    - La capture `--pcap` montre ensuite chaque lot parti en une seule rafale d'environ 5 Ko.
  - **Coût** :
    - sous Snow, environ 0,75 s réelle par lot, imputable au NAT : `Dossier-200` s'ouvre entre 300 et 418 s émulées, contre moins de 25 s sans métadonnées ;
    - pic du bloc de libsmb2 : 98 Ko sur 128 (connexion, deux tampons d'envoi, un lot).
    - **À faire** : l'extension AAPL `readdirattr` de macOS et `vfs_fruit` rendrait le Finder Info dans la réponse à QUERY_DIRECTORY, en une requête par dossier. libsmb2 ne la demande pas. Un serveur sans AAPL garderait les lots.
  - **Échecs passagers constatés** : une connexion libsmb2 de MambaTest refusée par le relais (ECONNREFUSED) juste après la fermeture de la précédente, une fois sur SE/30 ; et le contrôle de la remise en FSQueue, déjà noté. Les deux ont réussi au passage suivant.
  - Délai dépassé pendant un lot : le lot est abandonné, et aucun autre ne part tant que ses réponses ne sont pas arrivées. Les fichiers concernés gardent le type d'après l'extension.
- **E4 bis, table d'extensions.** Un fichier venu d'un système moderne, ou d'un partage dont le serveur ne garde pas de métadonnées Mac, n'a pas de Finder Info.
  - Mamba reprend donc la règle de Basilisk II sur un hôte macOS ([file_types.c](../../src/extension/file_types.c)) :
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
- **E5, performances de l'ouverture d'un dossier.** Même jour, même banc. Trois changements, chacun mesuré.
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
    | Lots de Finder Info (E4) | 175 à 290 s | 25 lots de 8 fichiers |
    | AAPL, sans positions | 80 à 100 s | aucun : le listage a eu lieu à l'ouverture de la racine |
    | AAPL et positions | **8 à 15 s** | aucun |

    La capture `--pcap` a montré qu'avec AAPL, il n'y a plus aucun trafic après le double-clic. Le temps restant était du calcul local. L'historique des traps de Snow n'a pas permis d'en désigner l'auteur : le même motif `_UnionRect` apparaît dans la boucle d'attente du Finder. C'est la mesure avec et sans positions qui tranche.
  - TeachText ouvre toujours `Lisez-moi.txt` ; MambaTest passe 81 contrôles sur 81.
  - L'essai de débit brut ignorait en silence un échec de connexion (un essai manquant au bilan, constaté une fois). Il est maintenant compté comme échec.
  - **Reste à mesurer** : la part de l'ouverture qui revient à Mamba (énumération dans le hook) et celle du Finder (dessin de 200 icônes), sur matériel de préférence.
- **E6, éviction dans la table des nœuds.** Même jour, même banc ; 85 contrôles sur 85, sur Plus et sur SE/30.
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

- **E7, déconnexion, libération du bloc de libsmb2 et perte réseau.** Même jour, même banc.
  - **Démontage = déconnexion** :
    - `UnmountVol` vide la table des nœuds, termine la session si elle vit encore (délai de 5 s) et détruit le contexte libsmb2, ce qui ferme la socket et rend le flux MacTCP.
    - **Le bloc de libsmb2 (128 Ko) et la pile privée (32 Ko) reviennent ensuite au system heap.** Le hook ne doit pas appeler le Memory Manager : la libération se fait donc dans l'`accRun` du driver `.Mamba`, que `SystemTask` appelle en contexte application tant que `dNeedTime` ($2000 de `dCtlFlags`) est posé, c'est-à-dire seulement quand une libération attend.
    - Le `Control` de connexion réserve de nouveau le bloc de libsmb2 et la pile, en contexte application.
    - Pour le code résident, `MambaMalloc` est compilé avec `MAMBA_BLOCK_NO_LAZY` : sans bloc, `malloc` rend NULL et n'appelle jamais `NewPtr`.
  - **Dans le vrai Finder** : on glisse le volume à la corbeille, et le volume disparaît ; relancer MambaTest (mode connexion) le fait revenir.
    - **Piège constaté** : le Finder ferme le Desktop, appelle **`Eject`**, puis démonte. Nous répondions `paramErr` à `Eject`, et le Finder s'arrêtait là. `Eject` et `Offline` réussissent désormais sans rien faire, puisqu'il n'y a rien à éjecter sur un volume réseau.
    - Le driver accepte aussi `Control` `ejectCode` (7), et le drive se déclare « disque en place, non éjectable » (octet d'état 8, IM II-128). Ni l'un ni l'autre n'a suffi seul ; ils restent par cohérence.
  - **Perte réseau** :
    - une erreur de transport, ou une requête sans réponse dans son délai, déclare la connexion perdue ;
    - plus aucune requête ne part ; toute opération qui irait sur le réseau rend aussitôt `ioErr`, et les métadonnées déjà lues restent servies ;
    - le démontage reste possible ;
    - pas de reconnexion automatique, puisque le mot de passe est effacé après la connexion : on démonte, puis on se reconnecte.
  - **Sûreté** : `smb2_destroy_context` appelle le rappel de chaque requête en attente (`SMB2_STATUS_SHUTDOWN`). Tous les contextes d'attente sont donc statiques, une seule requête du File Manager étant servie à la fois. Une requête n'est abandonnée qu'en déclarant la connexion perdue, de sorte qu'aucun rappel tardif ne vise une pile réutilisée.
  - **Délai par requête** : ramené de 30 à 15 s (`kRequestTicks`), le temps pendant lequel un Mac attend une requête synchrone sans réponse.
  - **Banc** : `scripts/tcp-relay.py` écoute un port de contrôle (port SMB + 1). « c » coupe les connexions en cours (RST, serveur tombé) ; « m » les rend muettes (câble arraché).
  - **Résultats MambaTest** : 91 contrôles sur 91 sur Plus. Sur SE/30, tous les contrôles d'E7 passent, mais un échec passager différent est apparu à chacun des deux passages.
    - Après le démontage, session fermée et bloc rendu (« reserve 0 ») ; une nouvelle connexion le réserve de nouveau.

    | Perte simulée | Première ouverture | Suivante | Ensuite |
    | --- | --- | --- | --- |
    | Coupure (RST) | `ioErr` en 54 ticks (Plus), 15 (SE/30) | `ioErr` en 0–1 tick | catalogue servi, démontage, bloc rendu |
    | Muet | `ioErr` après 901 ticks, le délai de 15 s (1 801 à 30 s) | `ioErr` en 0 tick | idem |
  - **Échec passager non expliqué** (deux fois sur SE/30, jamais sur Plus) : la connexion libsmb2 de MambaTest, ouverte juste après la NEGOTIATE faite à la main, échoue au bout d'environ 25 s (« Socket connect failed with 111 »), sans atteindre le relais. Une capture `--pcap` d'un passage réussi montre que MacTCP prend un nouveau port local à chaque connexion : l'hypothèse d'une réutilisation de port est écartée. Il reste un SYN sans réponse dans le NAT de Snow, non prouvé.
  - **Journal de MambaTrace** :
    - il devient circulaire et garde les 400 entrées les plus récentes, celles qui expliquent la fin d'un essai ;
    - `scripts/trace-log.py` suit le nouvel en-tête (`smb_ready`) et l'ordre circulaire. Il ignorait `smb_ready` et décodait donc avec 2 octets de décalage.
  - **Essai MambaTest corrigé** : un tampon de flux de 1 Ko pour l'ordre au relais rendait `invalidLength` (-23006) ; MacTCP en veut au moins 4 Ko.
  - Le volume en mémoire « Mamba » refusait `Eject` de la même façon. C'est corrigé, et il se démonte aussi depuis le Finder ([détail](interface-externe-system6.md#démontage-depuis-le-finder--eject-avant-unmountvol)).
  - **Instabilité récurrente** : le contrôle « remise en FSQueue » du CmdDone différé échouait par intermittence. Il est maintenant déterministe : branche « File Manager libre » au repos, branche « occupé » avec `FSBusy` simulé ([détail](interface-externe-system6.md#appel-asynchrone-et-cmddone-différé)).

- **E8, mémoire sur un Plus de 4 Mo.** Constaté le 17 octobre 2026 sous Snow (Plus, 4 Mo, System 6.0.8), avec le `sysz` de 512 Ko. MambaTest mesure la taille du system heap, sa place libre (`FreeMem`) et son plus grand bloc libre (`MaxBlock`).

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
    - sans le volume en mémoire, qui ne sert qu'au diagnostic (environ 64 Ko du bloc de libsmb2, plus son code et sa table) ;
    - une pile privée de 8 Ko (2,3 Ko utilisés) ;
    - un bloc ramenée près de son pic mesuré (73 Ko).
    - Ordre de grandeur : un `sysz` d'environ 350 Ko, soit 150 Ko de plus pour les applications. À mesurer.
- **E9, profil de production.** Même jour, même banc.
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
  - **Mesures** : pile utilisée 2,2 Ko sur 12, bloc au pic 73 Ko sur 112 (avec AAPL). Sans AAPL, le pic mesuré en E4 était de 98 Ko : la marge reste suffisante.
  - **Vrai Finder** avec `Mamba.bin` : seul « temoin » est sur le bureau, et `Dossier-200` s'ouvre avec ses 200 documents.

**Critères pour passer à B** : si une requête synchrone tient le File Manager trop longtemps (attente de plusieurs secondes visible dans le Finder), ou si les appels asynchrones des applications choisies l'exigent.
