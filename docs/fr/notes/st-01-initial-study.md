# ST-01 · Étude initiale des pistes

[English](../../en/notes/st-01-initial-study.md)

Étude documentaire et inventaire du poste, préalable au premier code. Référence de besoin : [brief initial](https://github.com/jpep-in/mamba/blob/4673f40/Mamba_Codex_Brief.md). Statut : constaté dans les sources, proposé.

## Objectif et état au 16 octobre 2026

Permettre au Mac Plus et au SE/30 sous **System 6** (base 6.0.8, 6.0.7 essayé régulièrement, 7.0.1 en contrôle) de monter un partage SMB2/3 comme un volume Finder, avec un client exécuté sur le Macintosh. Une passerelle MacIP de transport reste possible sur LocalTalk ; la traduction AFP ↔ SMB ne fait pas partie de cette architecture.

Cette intervention produit les consignes et la planification. Le dépôt possédait déjà un commit initial (`535226f`, `Initial commit`) et un fichier `LICENSE` contenant la GPLv3 ; le brief était non suivi. Aucune application Mamba, extension résidente, preuve de montage ou intégration SMB n'a été construite ni exécutée pendant cette étude.

Statuts employés : **constaté** désigne une lecture ou une commande exécutée ; **proposé** désigne une orientation à tester ; **à vérifier** désigne une inconnue. Un jalon reste ouvert tant que son critère d'acceptation n'a pas été exécuté avec succès.

**Ordre de travail : M0 → M1 → M2 → M3 → M4 → M5 → M6 → M7 → M8.** La recherche documentaire SMB peut éclairer M0 ; le portage du protocole attend la preuve du volume System 6. Les mesures de mémoire et de réactivité commencent dès M0 et se poursuivent à chaque jalon.

## Ce que Shufflepuck permet de reprendre

Audit ciblé du dépôt `../../shufflepuck-cybercafe`, observé à `7bbe988` avec son contenu de travail présent. Les fichiers ont été lus ; ses commandes de build et ses scripts d'installation n'ont pas été lancés.

| Élément examiné | Constat | Adaptation à Mamba |
| --- | --- | --- |
| `AGENTS.MD` | C/Toolbox, priorité System 6/68000, changements ciblés, coût des chemins fréquents | Discipline conservée ; règles de fidélité au jeu, projection, rendu et Ghidra écartées |
| `CMakePresets.json`, `CMakeUserPresets.json` | Ninja, preset partagé et configuration locale de Retro68 | Reprendre la séparation ; garder les chemins du poste dans un preset local non suivi |
| `CMakeLists.txt` | CMake 3.16 minimum, C, `-O2` en Release, cible code et cible de packaging distinctes | Commencer par une application de diagnostic ; définir les noms et ressources Mamba |
| Packaging Rez | `Retro68APPL.r`, ressources assemblées séparément, sorties `.bin`, `.APPL`, `.dsk`, AppleDouble | Préserver les deux forks ; vérifier les formats produits plutôt que déduire leur validité de leur extension |
| Ressources Finder/version | `BNDL`, `FREF`, icône et `vers` ; numéro de build calculé par CMake | Reprendre la méthode si utile, avec identifiants propres à Mamba et ressources minimales |
| `scripts/launch-minivmac.sh` | Lance `LaunchAPPL`, accepte différents produits, configuration explicite, travail temporaire | Écrire un petit lanceur Mamba indépendant si cette voie fonctionne sur la cible retenue |
| `.LaunchAPPL.cfg` | Mac II, ROM `MacII.ROM`, `System_608.dsk`, autoquit System 6 | Référence de fonctionnement ; ajouter un profil **Mac Plus/6.0.7** avant toute revendication de compatibilité |
| `scripts/minivmac-disks.sh` | Vérifie les images ouvertes, travaille sur copies, copie MacBinary avec `hcopy -m`, relit les forks et métadonnées | Reprendre ces garanties, sans les disques Alice/Bob, chemins `Cyber`, profils ou journaux du jeu |
| Options de diagnostic | Sources de télémétrie conditionnelles, désactivées par défaut | Compteurs mémoire/latence et journal différé ; aucune écriture File Manager récursive depuis un hook |
| Essais sur matériel | Pas de procédure complète de déploiement Mac réel identifiée dans les fichiers ciblés | Établir et exécuter une procédure Mamba ; la présence de `.dsk` ne constitue pas un résultat matériel |

Le README Shufflepuck contient aussi des instructions d'installation anciennes et une procédure Boost à revérifier. Elles ne justifient pas une reconstruction de la toolchain existante. L'architecture du jeu, son réseau AppleTalk, ses assets et ses optimisations de rendu ne sont pas des composants Mamba.

### Environnement constaté

| Vérification exécutée depuis la racine Mamba | Résultat réel |
| --- | --- |
| `rtk --version` | RTK 0.46.0 |
| `rtk proxy cmake --version` | CMake 4.3.3 |
| `rtk proxy ninja --version` | Ninja 1.13.1 |
| `rtk proxy ../Retro68-build/toolchain/bin/m68k-apple-macos-gcc --version` | GCC 12.2.0, commande réussie |
| Inspection du fichier toolchain utilisé par Shufflepuck | Présent dans `../Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake` |
| Vérification de `toolchain/bin/Rez` et `toolchain/bin/LaunchAPPL` | Fichiers présents et exécutables ; lancement non testé |
| Préprocesseur GCC, commande ci-dessous | `short` 2 octets ; `int`, `long`, `size_t`, pointeur 4 octets ; big-endian ; macro `__mc68000__` |
| Recherche `ToExtFS`, `FSFCBLen`, `vcbFSID` dans `multiversal/CIncludes/Multiverse.h` | Définitions présentes ; cela ne valide ni les conventions ni le montage sous System 6 |
| Inventaire ciblé `MacTCP.h` dans Retro68/InterfacesAndLibraries, toolchain installée et multiversal | Aucun fichier trouvé ; disponibilité des interfaces MacTCP à résoudre avant M3 |

Le relevé ABI a été effectué par un script Python lançant exactement cette commande, puis filtrant les macros de taille, d'endianness et de CPU :

```sh
rtk proxy ../Retro68-build/toolchain/bin/m68k-apple-macos-gcc -dM -E -x c /dev/null
```

Il s'agit des options par défaut du compilateur, sans headers ni options de cible supplémentaires. Refaire le contrôle avec la configuration définitive et vérifier les conventions Toolbox. Le checkout Retro68 local est à `83b9c8d2c5` ; il ne prouve pas à lui seul la provenance exacte du binaire installé. Enregistrer cette provenance lors de M0.

## Sources analysées : apport et limites

Les liens amont ci-dessous ont été consultés à la date de l'étude. Les branches `master`/`main` sont des références documentaires mouvantes : enregistrer un SHA et les licences exactes avant toute intégration. L'analyse est ciblée sur les points bloquants, pas un audit exhaustif de ces projets. Les dépôts amont utiles à l'étude sont catalogués dans [`scripts/fetch-reference.sh`](../../../scripts/fetch-reference.sh) et clonés à la demande dans `reference/`, hors Git ; le script affiche la révision clonée, à citer avec toute conclusion qui en découle.

Complément local du 16 octobre 2026 : cinq manuels de la bibliothèque de l'utilisateur ont été sélectionnés et copiés dans `docs/references/manuals/`. Leur [index de lecture](../../references/manuals/README.md) donne les pages utiles, les limites de version et les empreintes de contrôle. Les PDF restent locaux et sont exclus du suivi Git.

### File Manager historique

- **[Inside Macintosh II, section « Using an External File System », II-129](https://puyoman.net/documentation/Inside_Macintosh.pdf)** : l'extrait indexé décrit l'articulation entre `ToExtFS`, drive queue, VCB queue et FCB. C'est un point de départ ancien, antérieur au HFS des cibles. Le PDF complet n'a pas pu être récupéré par l'outil ; les registres, structures et retours restent à documenter sur une source intégrale.
- **Inside Macintosh IV, copie locale** (`Inside_Macintosh_Volume_IV_1986.pdf`, hors Git, voir les [manuels de référence](../../references/manuals/README.md)) : le PDF intégral est désormais disponible ; les pages pertinentes ont été lues et IV-182 / page PDF 192 a été vérifiée visuellement. « Using an External File System » confirme que l'interface de la version 128K ROM demande un document Apple séparé. Les structures en mémoire figurent en IV-176–182 et le Chooser en IV-216 et suivantes. **Rechercher le complément Apple fait partie de M0**, plutôt que déduire l'interface HFS du seul volume II. Le [lien amont](https://vintageapple.org/inside_o/pdf/Inside_Macintosh_Volume_IV_1986.pdf) reste une référence de provenance.
- **Inside Macintosh III** et **Inside Macintosh V** (`Inside_Macintosh_Volume_III_1985.pdf` et `Inside_Macintosh_Volume_V_1986.pdf`, hors Git) : copies locales utiles respectivement aux résumés historiques du File Manager et aux extensions de partage/AppleShare. Le volume V, V-376 / page PDF 381, conditionne les extensions décrites à la présence du logiciel AppleShare. Leur disponibilité doit donc être vérifiée sur la configuration réelle.
- **[Inside Macintosh: Files, 1992](https://vintageapple.org/inside_r/pdf/Files_1992.pdf)** : sections 2-76 et suivantes sur les structures en mémoire, 2-80 sur `vcbFSID`, résumé 2-301 sur `ToExtFS`. Le livre avertit de la variabilité des structures internes et couvre aussi des interfaces postérieures à System 6. Utiliser ces descriptions avec une vérification de version, pas comme garantie globale de disponibilité.
- **[Basilisk II, `extfs.cpp`, `InstallExtFS`](https://github.com/cebix/macemu/blob/master/BasiliskII/src/extfs.cpp)** : vérifie la présence de FSM et une version au moins 1.2, utilise des services de gestion VCB et des opérations propres à l'émulateur. Sa structure peut aider à dresser la liste des opérations ; son installation n'est pas une solution native pour Mamba.

**Conclusion de recherche :** la voie externe historique mérite un prototype, mais le contrat exact HFS/System 6 et le chaînage AppleShare ne sont pas établis. Aucun de ces documents, isolément, ne clôt M0 ou M1.

### Transport et bibliothèque SMB

- **[MacTCP Cookbook, develop no 6, printemps 1991, pages imprimées 46–69](https://vintageapple.org/develop/pdf/develop-06_9104_Spring_1991.pdf)** : décrit MacTCP via `PBControl`, les blocs `TCPiopb`, création/libération de flux et commandes asynchrones. Le [miroir HTML du brief](https://preserve.mactech.com/articles/develop/issue_06/p46-69_Falkenburg_text_.html) n'a pas pu être ouvert ; les passages utiles ont été consultés dans le PDF. Transformer ce modèle en transport borné et testable, sans reprendre automatiquement la couche de commodité de l'article.
- **[Retro68](https://github.com/autc04/Retro68)** et sa copie locale : `LaunchAPPL/Server/MacTCPStream.{h,cc}` fournit un exemple concret de `TCPCreate`, `TCPPassiveOpen`, `TCPRcv` et `TCPSend`. Le fichier local mélange lecture asynchrone, envoi synchrone et attente active à la destruction. Utiliser les appels comme repères ; concevoir séparément ouverture cliente, erreurs, annulation et progrès hors de l'application.
- **[libsmb2, README](https://github.com/sahlberg/libsmb2/blob/master/README)** : recommande son API asynchrone et documente NTLMSSP, Kerberos optionnel, signature et chiffrement. C'est le premier candidat ; aucune compatibilité MacTCP/68000 n'est démontrée. La connexion à un partage connu précédera découverte et énumération des partages.
- **[libsmb2, interface d'événements](https://github.com/sahlberg/libsmb2/blob/master/include/smb2/libsmb2.h)** et **[transport `socket.c`](https://github.com/sahlberg/libsmb2/blob/master/lib/socket.c)** : les fonctions `smb2_get_fd`, `smb2_which_events`, `smb2_service` s'articulent avec des descripteurs ; le transport utilise notamment sockets, résolution d'adresses et E/S vectorisées. **Déduction :** remplacer seulement `poll()` ne suffit pas. Évaluer un backend MacTCP localisé ou une couche de compatibilité restreinte, sans réécrire le protocole.
- **[smb2fs, README AmigaOS 3](https://github.com/salass00/smb2fs/blob/master/README-OS3)** : dépend d'AmiTCP et de filesysbox, propose lecture seule et traitement des pertes de connexion. Sa configuration indique une pile de 65 536 octets. C'est un comparateur de portage et de gestion d'erreurs ; les besoins mémoire de Mamba doivent être mesurés indépendamment. Le README général vise aussi AmigaOS 4 et ne doit pas être confondu avec ce port.
- **[Microsoft, spécification MS-SMB2](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-smb2/5606ad47-5ee0-437a-817e-70c366052962)** : index officiel vérifié, utile pour sélectionner la révision protocolaire et les sections à consulter pendant M4. Le corps complet de la spécification n'a pas été analysé dans cette intervention.
- **[libsmb2, COPYING](https://github.com/sahlberg/libsmb2/blob/master/COPYING)** : décrit LGPL 2.1 pour la bibliothèque et des licences distinctes pour d'autres parties. Le dépôt [smb2fs](https://github.com/salass00/smb2fs) affiche GPL-2.0. Vérifier les fichiers effectivement repris et les conditions de redistribution, notamment si liaison statique ; aucune source tierce n'est importée ici.

## Enseignements de la note AppleTalk / SMB

La note locale fournie, `../mac68k-rpi-circle/archive-fr/research_notes/appletalk_smb_gateway_projects.md` depuis la racine du poste de travail, est une synthèse de pistes. Les rôles retenus ci-dessous ont été confrontés aux sources amont. Ce chemin vers le dépôt voisin sert à retrouver la note sur le poste de travail ; les sources externes sont liées directement pour conserver une planification utilisable ailleurs.

| Piste | Enseignement pour Mamba | Usage proposé et limite |
| --- | --- | --- |
| [macipgw / Netatalk](https://netatalk.io/manual/en/macipgw.8) | Fournit le chemin IP à travers AppleTalk ; [l'ancien dépôt](https://github.com/jasonking3/macipgw) annonce son intégration à Netatalk v4 | Candidat au banc Mac Plus/LocalTalk. Vérifier routage, configuration MacTCP et passage de TCP 445 ; le Mac reste le client SMB |
| [TashTalk / tashtalkd](https://github.com/lampmerchant/tashtalk) | Interface LocalTalk et pont vers LToUDP | Relier un vrai Mac au banc moderne ; ne remplace pas une passerelle MacIP |
| [TashRouter](https://github.com/lampmerchant/tashrouter) | Route AppleTalk entre TashTalk, LToUDP et EtherTalk | Candidat de topologie et de tests entre émulation et matériel ; son routage AppleTalk ne suffit pas à rendre IP accessible |
| Netatalk / AppleShare | La note identifie un environnement AFP de comparaison | Tester la coexistence avec un volume AppleShare et distinguer défaut réseau et défaut Mamba ; pas de dépendance AFP dans le client |
| [Samba `vfs_fruit`](https://www.samba.org/samba/docs/current/man-html/vfs_fruit.8.html) | Documente `AFP_AfpInfo`, `AFP_Resource`, AppleDouble et différents stockages des métadonnées | Construire des fichiers témoins avec forks ; comparer ce qui est exposé par macOS, Samba et NAS, sans imposer une configuration unique |
| [TailTalk](https://github.com/FeralFirmware/TailTalk) | Pile AppleTalk moderne en Rust/Tokio | Éventuel outil côté hôte ; aucune raison de la porter sur le Macintosh pour M0–M5 |
| MacIPRpi, Netatalk Client, WebOne, WRP, TimeLord | La note couvre aussi distribution, AFP client et services Web/temps | Pistes périphériques, non réévaluées individuellement ici ; aucune dépendance du chemin critique Mamba |

Deux chemins de banc sont **proposés**, sans supposer le matériel disponible :

```text
SE/30 équipé Ethernet → MacTCP/IP → serveur SMB2/3 de test

Mac Plus → MacTCP/MacIP → LocalTalk → interface/pont/routeur AppleTalk
         → macipgw → IP → serveur SMB2/3 de test
```

TashTalk, tashtalkd et TashRouter sont des possibilités selon les liaisons retenues, pas une chaîne obligatoirement composée des trois. Vérifier aussi les fonctions réseau de la version précise de Mini vMac : le nom de l'émulateur ne garantit pas LToUDP ou un accès réseau.

**Enseignement architectural :** réutiliser l'infrastructure de transport et les fichiers témoins. Un montage AFP via Netatalk ne valide ni un montage SMB natif ni l'interface File Manager de Mamba. La réannonce des machines et partages entre protocoles, envisagée dans la note, n'est pas un prérequis.

## Hypothèses, expériences et décisions à prendre

| Priorité | Inconnue | Expérience ou recherche ciblée | Condition pour continuer |
| --- | --- | --- | --- |
| P0 | Contrat externe HFS sous 6.0.7 | Retrouver le document Apple cité en IV-182 ; confronter headers, documentation et traces des appels sur une copie système | Documenter registres, pile, erreurs, entrées couvertes et différences Plus/SE/30 |
| P0 | Montage complet | Prototype sans réseau : drive/volume, références, catalogue et un fichier ; appels depuis Finder et application tierce | Volume réellement énuméré et fichier réellement lu, pas seulement un hook appelé |
| P0 | Chaînage AppleShare | Avant/après installation, ordres d'installation inversés, volumes locaux et AFP actifs | Aucune interception des requêtes étrangères ni modification des données locales |
| P0 | Résidence et progrès des E/S | Lancer une autre application, quitter l'outil de montage, déclencher lecture lente et annulation | Code/données valides ; stratégie d'exécution démontrée hors de la boucle du diagnostic |
| P0 | Mémoire en contexte résident | Constaté dans Retro68 : `libretro/malloc.c` appelle `NewPtr` dans la zone courante, donc dans le tas de l'application appelante ; `libretro/relocate.c` exige une ressource de code verrouillée et n'alloue le BSS en system heap que si le code est sous `ApplZone`. Proposé : bloc fixe en system heap (`sysz`), allocateur substitué à l'édition de liens, compteur d'appels au Memory Manager pendant les appels File Manager | Aucun déplacement de mémoire pendant un appel File Manager : une application peut passer un handle déréférencé comme tampon |
| P0 | Appels « shared environment » et `PBGetVolParms` | IM V-386 : sous System 6, ces appels sont installés par un patch INIT de `HFSDispatch` contenu dans le fichier AppleShare et ne servent que les volumes externes. Comparer le Finder avec et sans AppleShare ; choisir les bits `vMAttrib` (IM V-392 : `bExtFSVol`, `bNoSysDir`, `bNoBootBlks`, `bHasNewDesk`…) et le traitement du fichier Desktop | Comportement documenté dans les deux configurations ; décision sur un patch `HFSDispatch` propre à Mamba et sa coexistence avec celui d'AppleShare |
| P0 | Observation d'AppleShare | Traceur chaîné devant `ToExtFS` et `HFSDispatch`, journal en RAM, pendant que le Finder utilise un volume AFP (Netatalk) ; `boot608.hda` contient le client AppleShare de 1989 ; compléter par l'historique des traps de Snow | Séquence réelle des appels, conventions de registres, synchrones et asynchrones, consignées dans la [note d'interface](fs-01-toextfs-observation.md). Premiers constats du 16 octobre 2026 : `ToExtFS` initialisé à `$FFFFFFFF` par la ROM, installé par AppleShare, appelé avec `D0 = extFSErr` sur un disque non Macintosh |
| P1 | ABI Retro68 / Toolbox / callbacks | Vérifier signatures, tailles/offsets et petits points d'entrée assembleur si nécessaires. Les ressources de code Retro68 (`--mac-flat`) sont relogées en place : leurs globales sont adressées en absolu, sans A5 (déduit des sources, à exécuter) | Tests sur 68000 ; absence de dépendance implicite à l'A5 de l'application |
| P1 | Interfaces MacTCP et réseau disponibles | `MacTCP.h` est absent de la toolchain : multiversal n'a pas de définitions MacTCP et `universal/CIncludes` ne contient que 6 fichiers bouchons. Choisir entre Universal Interfaces d'Apple, non redistribuables, et déclarations propres à Mamba ; inventorier versions MacTCP, cartes, passerelle et profils d'émulation | Configuration documentée et échange TCP minimal reproductible |
| P1 | Réseau du banc Snow | Constaté dans `nat/src/lib.rs` (v1.5.0) : le NAT ouvre côté hôte une socket vers l'adresse exacte visée par l'invité ; la passerelle `10.0.0.1` n'est pas traduite. Essayer MacTCP vers `127.0.0.1`, sinon publier le Samba témoin sur l'adresse locale du Mac. Driver DaynaPORT sous System 6 : la documentation Snow teste la 7.5.3, des utilisateurs de BlueSCSI emploient la 1.2.2 sous 6.0.8 | Échange TCP reproductible entre l'invité et le Samba témoin |
| P1 | Correspondance des identifiants | dirID et numéros de fichier HFS sur 32 bits ; SMB travaille par chemins et `FileId` sur 64 bits. Table bornée, stable pendant un montage ; établir qui gère les working directories pour un volume externe | Aucun identifiant réutilisé pendant un montage ; plafond mémoire de la table fixé |
| P1 | Énumération dans le Finder | Le Finder énumère par index (`PBGetCatInfo`, `ioFDirIndex`) : cache de dossier obligatoire. Le Finder Info coûte une requête par fichier sans l'extension AAPL (`fruit:aapl`, macOS) ; sinon requêtes composées. Estimation : 200 fichiers à 100 ms d'aller-retour sur MacIP, environ 20 s | Temps d'ouverture d'un dossier témoin mesuré sur Snow, par serveur |
| P1 | Limites de System 6 | Volume HFS de 2 Go au plus et compteurs de blocs sur 16 bits : plafonner taille et espace libre annoncés ; fichiers de plus de 2 Go refusés ou masqués explicitement. Dates : FILETIME UTC vers secondes depuis 1904 en heure locale, division 64 bits logicielle (pas de `DIVU.L` sur 68000), source du fuseau horaire à trouver | Aucun débordement dans le Finder ; conversion de dates testée sur l'hôte |
| P1 | Portabilité et coût de libsmb2 | Sonde de compilation faite ([sonde de libsmb2](st-02-libsmb2-probe.md)) ; mesure hôte du pic mémoire, des allocations et de la taille liée par Retro68 ; puis mesure sur cible après M1/M2 | Budget résident fixé avant M4 et respecté sur la plus petite cible |
| P1 | Sécurité des serveurs | Relever dialecte, authentification, signature et chiffrement réellement requis. Microsoft a annoncé le 30 janvier 2026 la désactivation par défaut du NTLM réseau dans la prochaine version majeure de Windows Server et des clients associés, avec IAKerb et Local KDC ; Kerberos est lourd sur 68000 | Succès avec la politique conservée ou limite explicitement documentée ; macOS et Samba prioritaires, Windows sans garantie à terme |
| P1 | Forks et noms distants | Fichiers témoins, MacRoman, collisions, noms longs, forks et dates sur chaque serveur. Noms : 31 caractères avec suffixe stable, `:` ↔ U+F022 (convention SFM, à vérifier), formes NFC et NFD vers MacRoman. Métadonnées : flux `AFP_AfpInfo` et `AFP_Resource` comme le client macOS, AppleDouble en repli | Lecture fiable en M5 ; aller-retour complet avant validation M6 |
| P2 | Sécurité au démarrage | Désactivation de Mamba par une touche au démarrage, MacsBug dans les images de banc, dès M1 | Un démarrage sans Mamba reste possible après une installation défaillante |
| P2 | Messages et exécution différée | Disponibilité sur Plus du Deferred Task Manager, documenté en IM V pour les interruptions de slot, et du Notification Manager pour les erreurs signalées par le code résident | Mécanismes vérifiés sous System 6.0.7 sur Plus, ou alternative retenue |

L'architecture résidente reste une décision ouverte : une application de montage peut servir de lanceur, mais son tas et sa boucle d'événements ne sont pas une solution au cycle de vie du volume. Le choix INIT/driver/autre mécanisme doit découler des expériences System 6.

Si l'interface native reste inexploitable, consigner les preuves et rechercher une autre voie native compatible avec le brief. Ne pas transformer silencieusement Mamba en passerelle AFP ou en application de transfert. Un driver de blocs et une image HFS pourraient servir d'expérience de contrôle ; ils ne résolvent pas automatiquement la représentation de fichiers SMB.

### Précédents et orientations

Revue des pistes du 16 octobre 2026.

**Précédents, constatés dans les sources citées :**
- La note technique Apple [NW16](https://developer.apple.com/library/archive/technotes/nw/nw_16.html) (septembre 1992) décrit le client AppleShare comme un external file system : File Manager, puis external file system AppleShare, puis driver `.XPP`.
- InterCon NFS/Share montait des volumes NFS par MacTCP sous Finder 6.0.7 ([sun-managers, 1993](https://www.cs.toronto.edu/sunmanagers/1993/0450.html)) ; il était jugé lent face à EtherShare ([1995](https://sunmanagers.org/1995/0444.html)). Un système de fichiers réseau TCP tiers a donc existé sous System 6.
- Annonce Microsoft sur NTLM : [BleepingComputer, 30 janvier 2026](https://www.bleepingcomputer.com/news/microsoft/microsoft-to-disable-ntlm-by-default-in-future-windows-releases/).

**Orientations proposées :**
- **À garder.** L'external file system natif reste la seule voie conforme au brief. Le driver de blocs avec image HFS sur le partage sert de contrôle et de repli. FSM 1.2 sera une seconde couche d'accroche pour System 7.5 et suivants : la couche File Manager de Mamba doit rester séparable du reste.
- **Références à lire.** executor (licence MIT) et supermario (code Apple sans licence, lecture seule autorisée par l'utilisateur le 16 octobre 2026, sans reprise de code) ; la copie d'Okapia est dans `../mac68k-rpi-circle/reference/supermario`.
- **SMB.** Dialectes 2.0.2 et 2.1 avec signature HMAC-SHA256 d'abord, puis 3.0.2 et 3.1.1 ; chiffrement seulement après mesure, sur SE/30. Pas d'oplocks ni de leases au départ, pour n'avoir aucune demande du serveur à traiter au repos. Reconnexion à la demande plutôt que maintien périodique de la session.
- **À écarter.** Passerelle AFP ↔ SMB, SMB1, Kerberos sur 68000 pour l'instant, découverte DNS-SD multicast avant la saisie manuelle. TailTalk, WebOne, WRP, MacIPRpi et Netatalk Client restent hors du chemin critique.
- **Bancs.** Snow est le banc principal ([M0](bn-01-snow-bench-and-diagnostic.md)). Mini vMac reste un secours sans réseau, QEMU `q800` sert à System 7, et BlueSCSI ou ZuluSCSI en mode DaynaPORT Wi-Fi au Plus réel.

## Matrice de validation à constituer

Toutes les lignes d'exécution ci-dessous sont **non exécutées pour Mamba** au 16 octobre 2026.

| Axe | Cas prioritaires | Preuve attendue |
| --- | --- | --- |
| Hôte | Builds propres, transformations de noms, conversions, parseurs de métadonnées et limites de tailles | Commande, assertions pertinentes, code de sortie ; ne valide pas Toolbox |
| Émulation | Mac Plus et SE/30 sous 6.0.8 (base), 6.0.7 et 7.0.1 en contrôle, mémoire déclarée | Capture, scénario et version précise ; tracer les opérations File Manager utiles |
| Matériel | Plus et SE/30, RAM et réseau inventoriés | Lecture réelle, latence et mémoire ; identifier les cas non disponibles |
| Coexistence | Disque local, AppleShare, Mamba ; montages/démontages et ordre d'installation | Même contenu local et AFP avant/après, erreurs et références cohérentes |
| Serveurs | macOS, Windows, Samba/NAS, versions et politiques enregistrées | Dialecte/authentification/signature/chiffrement négociés, résultat par serveur |
| Défaillances | Réseau perdu, hôte muet, accès refusé, mémoire insuffisante, volume occupé | Expiration bornée, complétion unique, absence d'accès après libération |
| Fichiers | Texte, document avec ressources, noms accentués, dossiers, fichier trop grand | Comparaison exacte ; comportement explicite pour limites non supportées |

Pour chaque résultat : date, commit et diff éventuel, commande exacte, options de build, produit utilisé, configuration de la cible, scénario, résultat attendu/observé et limitation. Les captures et images restent hors Git si elles contiennent ROM, système Apple, données privées ou secrets.

## Séquence de travail prévue

L'état courant et l'étape suivante détaillée sont tenus à jour dans REPRISE.md (depuis réparti dans la [roadmap](../roadmap.md) et les pages de contribution) ; l'avancement par jalon, dans la [roadmap](../roadmap.md). La séquence ci-dessous est celle du 16 octobre 2026, conservée pour l'historique.

1. Créer le squelette de diagnostic et ses presets, sans installer de hook.
2. Exécuter configuration, compilation et vérification des produits ; noter les éventuels blocages de toolchain réels.
3. Préparer une copie du profil Plus/System 6.0.7 et lancer le diagnostic ; établir le transfert vers une machine réelle.
4. Compléter le contrat externe HFS à partir du document Apple manquant et d'expériences ciblées ; décider du mode de résidence.
5. Réaliser le volume mémoire M1 et ses essais de coexistence avant d'engager le transport SMB.

Les noms exacts des cibles CMake et des scripts Mamba restent à définir dans cette séquence. Les commandes Shufflepuck ne sont pas présentées comme déjà disponibles dans Mamba.

## Limites de cette étude et traçabilité

Les outils locaux ont été interrogés sans configuration ni build applicatif. Les sources Shufflepuck, Retro68 et la note de mac68k-rpi-circle ont été lues sans modification. Aucune ROM, image système, dépendance tierce ou configuration de serveur n'a été installée.

La consultation Web initiale a fourni les passages techniques indiqués. Certains liens avaient échoué : PDF historique intégral, PDF IV trop volumineux, miroir HTML MacTCP et quelques accès directs à des fichiers amont. Le volume IV a ensuite été obtenu dans la bibliothèque locale de l'utilisateur et ses passages pertinents consultés ; la limite d'accès à ce volume est levée. Pour les autres sources concernées, les conclusions restent limitées aux extraits explicitement indiqués. Une tentative `rtk proxy curl -fsSL https://vintageapple.org/inside_o/` a retourné le code 6 (résolution DNS indisponible depuis le shell) ; les consultations Web utiles ont utilisé l'outil dédié.

La preuve décisive, **un volume Mamba natif, monté et lu sous System 6**, est apportée en émulation (base 6.0.8, puis matrice 6.0.7 et 7.0.1 ; voir M1 et M5 dans la [roadmap](../roadmap.md)). Il manque la validation sur matériel. Ce document organise les expériences qui doivent l'apporter ; il ne la présuppose pas.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code ST-01 ; liens et noms de fichiers mis à jour. |
| 21 octobre 2026 | Liens vers les PDF hors Git et vers le dépôt voisin remplacés par leurs noms de fichiers : ils étaient cassés dans toute copie neuve et dans les worktrees. |
| 3 novembre 2026 | Brief initial retiré du dépôt, cité à la révision `4673f40` ; chemins du poste remplacés par des chemins relatifs au dépôt. |
