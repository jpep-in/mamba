# Mamba — planification technique et étude des pistes

Date de l'étude : **16 octobre 2026**. Référence de besoin : [Mamba_Codex_Brief.md](../Mamba_Codex_Brief.md). Consignes de développement : [AGENTS.md](../AGENTS.md).

## 1. Objectif et état réel

Permettre au Mac Plus et au SE/30 sous **System 6** (base 6.0.8, 6.0.7 essayé régulièrement, 7.0.1 en contrôle) de monter un partage SMB2/3 comme un volume Finder, avec un client exécuté sur le Macintosh. Une passerelle MacIP de transport reste possible sur LocalTalk ; la traduction AFP ↔ SMB ne fait pas partie de cette architecture.

Cette intervention produit les consignes et la planification. Le dépôt possédait déjà un commit initial (`535226f`, `Initial commit`) et un fichier `LICENSE` contenant la GPLv3 ; le brief était non suivi. Aucune application Mamba, extension résidente, preuve de montage ou intégration SMB n'a été construite ni exécutée pendant cette étude.

Statuts employés : **constaté** désigne une lecture ou une commande exécutée ; **proposé** désigne une orientation à tester ; **à vérifier** désigne une inconnue. Un jalon reste ouvert tant que son critère d'acceptation n'a pas été exécuté avec succès.

**Ordre de travail : M0 → M1 → M2 → M3 → M4 → M5 → M6 → M7 → M8.** La recherche documentaire SMB peut éclairer M0 ; le portage du protocole attend la preuve du volume System 6. Les mesures de mémoire et de réactivité commencent dès M0 et se poursuivent à chaque jalon.

## 2. Ce que Shufflepuck permet de reprendre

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
| `rtk proxy /Users/john/git-repositories/Retro68-build/toolchain/bin/m68k-apple-macos-gcc --version` | GCC 12.2.0, commande réussie |
| Inspection du fichier toolchain utilisé par Shufflepuck | Présent dans `/Users/john/git-repositories/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake` |
| Vérification de `toolchain/bin/Rez` et `toolchain/bin/LaunchAPPL` | Fichiers présents et exécutables ; lancement non testé |
| Préprocesseur GCC, commande ci-dessous | `short` 2 octets ; `int`, `long`, `size_t`, pointeur 4 octets ; big-endian ; macro `__mc68000__` |
| Recherche `ToExtFS`, `FSFCBLen`, `vcbFSID` dans `multiversal/CIncludes/Multiverse.h` | Définitions présentes ; cela ne valide ni les conventions ni le montage sous System 6 |
| Inventaire ciblé `MacTCP.h` dans Retro68/InterfacesAndLibraries, toolchain installée et multiversal | Aucun fichier trouvé ; disponibilité des interfaces MacTCP à résoudre avant M3 |

Le relevé ABI a été effectué par un script Python lançant exactement cette commande, puis filtrant les macros de taille, d'endianness et de CPU :

```sh
rtk proxy /Users/john/git-repositories/Retro68-build/toolchain/bin/m68k-apple-macos-gcc -dM -E -x c /dev/null
```

Il s'agit des options par défaut du compilateur, sans headers ni options de cible supplémentaires. Refaire le contrôle avec la configuration définitive et vérifier les conventions Toolbox. Le checkout Retro68 local est à `83b9c8d2c5` ; il ne prouve pas à lui seul la provenance exacte du binaire installé. Enregistrer cette provenance lors de M0.

## 3. Sources analysées : apport et limites

Les liens amont ci-dessous ont été consultés à la date de l'étude. Les branches `master`/`main` sont des références documentaires mouvantes : enregistrer un SHA et les licences exactes avant toute intégration. L'analyse est ciblée sur les points bloquants, pas un audit exhaustif de ces projets. Les dépôts amont utiles à l'étude sont catalogués dans [`scripts/fetch-reference.sh`](../scripts/fetch-reference.sh) et clonés à la demande dans `reference/`, hors Git ; le script affiche la révision clonée, à citer avec toute conclusion qui en découle.

Complément local du 16 octobre 2026 : cinq manuels de la bibliothèque de l'utilisateur ont été sélectionnés et copiés dans `docs/references/manuals/`. Leur [index de lecture](references/manuals/README.md) donne les pages utiles, les limites de version et les empreintes de contrôle. Les PDF restent locaux et sont exclus du suivi Git.

### File Manager historique

- **[Inside Macintosh II, section « Using an External File System », II-129](https://puyoman.net/documentation/Inside_Macintosh.pdf)** : l'extrait indexé décrit l'articulation entre `ToExtFS`, drive queue, VCB queue et FCB. C'est un point de départ ancien, antérieur au HFS des cibles. Le PDF complet n'a pas pu être récupéré par l'outil ; les registres, structures et retours restent à documenter sur une source intégrale.
- **[Inside Macintosh IV, copie locale](references/manuals/Inside_Macintosh_Volume_IV_1986.pdf)** : le PDF intégral est désormais disponible ; les pages pertinentes ont été lues et IV-182 / page PDF 192 a été vérifiée visuellement. « Using an External File System » confirme que l'interface de la version 128K ROM demande un document Apple séparé. Les structures en mémoire figurent en IV-176–182 et le Chooser en IV-216 et suivantes. **Rechercher le complément Apple fait partie de M0**, plutôt que déduire l'interface HFS du seul volume II. Le [lien amont](https://vintageapple.org/inside_o/pdf/Inside_Macintosh_Volume_IV_1986.pdf) reste une référence de provenance.
- **[Inside Macintosh III](references/manuals/Inside_Macintosh_Volume_III_1985.pdf)** et **[Inside Macintosh V](references/manuals/Inside_Macintosh_Volume_V_1986.pdf)** : copies locales utiles respectivement aux résumés historiques du File Manager et aux extensions de partage/AppleShare. Le volume V, V-376 / page PDF 381, conditionne les extensions décrites à la présence du logiciel AppleShare. Leur disponibilité doit donc être vérifiée sur la configuration réelle.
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

## 4. Enseignements de la note AppleTalk / SMB

La [note locale fournie](../../mac68k-rpi-circle/archive-fr/research_notes/appletalk_smb_gateway_projects.md) est une synthèse de pistes. Les rôles retenus ci-dessous ont été confrontés aux sources amont. Le lien vers ce dépôt voisin sert à retrouver la note sur le poste de travail ; les sources externes sont liées directement pour conserver une planification utilisable ailleurs.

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

## 5. Hypothèses, expériences et décisions à prendre

| Priorité | Inconnue | Expérience ou recherche ciblée | Condition pour continuer |
| --- | --- | --- | --- |
| P0 | Contrat externe HFS sous 6.0.7 | Retrouver le document Apple cité en IV-182 ; confronter headers, documentation et traces des appels sur une copie système | Documenter registres, pile, erreurs, entrées couvertes et différences Plus/SE/30 |
| P0 | Montage complet | Prototype sans réseau : drive/volume, références, catalogue et un fichier ; appels depuis Finder et application tierce | Volume réellement énuméré et fichier réellement lu, pas seulement un hook appelé |
| P0 | Chaînage AppleShare | Avant/après installation, ordres d'installation inversés, volumes locaux et AFP actifs | Aucune interception des requêtes étrangères ni modification des données locales |
| P0 | Résidence et progrès des E/S | Lancer une autre application, quitter l'outil de montage, déclencher lecture lente et annulation | Code/données valides ; stratégie d'exécution démontrée hors de la boucle du diagnostic |
| P0 | Mémoire en contexte résident | Constaté dans Retro68 : `libretro/malloc.c` appelle `NewPtr` dans la zone courante, donc dans le tas de l'application appelante ; `libretro/relocate.c` exige une ressource de code verrouillée et n'alloue le BSS en system heap que si le code est sous `ApplZone`. Proposé : bloc fixe en system heap (`sysz`), allocateur substitué à l'édition de liens, compteur d'appels au Memory Manager pendant les appels File Manager | Aucun déplacement de mémoire pendant un appel File Manager : une application peut passer un handle déréférencé comme tampon |
| P0 | Appels « shared environment » et `PBGetVolParms` | IM V-386 : sous System 6, ces appels sont installés par un patch INIT de `HFSDispatch` contenu dans le fichier AppleShare et ne servent que les volumes externes. Comparer le Finder avec et sans AppleShare ; choisir les bits `vMAttrib` (IM V-392 : `bExtFSVol`, `bNoSysDir`, `bNoBootBlks`, `bHasNewDesk`…) et le traitement du fichier Desktop | Comportement documenté dans les deux configurations ; décision sur un patch `HFSDispatch` propre à Mamba et sa coexistence avec celui d'AppleShare |
| P0 | Observation d'AppleShare | Traceur chaîné devant `ToExtFS` et `HFSDispatch`, journal en RAM, pendant que le Finder utilise un volume AFP (Netatalk) ; `boot608.hda` contient le client AppleShare de 1989 ; compléter par l'historique des traps de Snow | Séquence réelle des appels, conventions de registres, synchrones et asynchrones, consignées dans la [note d'interface](notes/interface-externe-system6.md). Premiers constats du 16 octobre 2026 : `ToExtFS` initialisé à `$FFFFFFFF` par la ROM, installé par AppleShare, appelé avec `D0 = extFSErr` sur un disque non Macintosh |
| P1 | ABI Retro68 / Toolbox / callbacks | Vérifier signatures, tailles/offsets et petits points d'entrée assembleur si nécessaires. Les ressources de code Retro68 (`--mac-flat`) sont relogées en place : leurs globales sont adressées en absolu, sans A5 (déduit des sources, à exécuter) | Tests sur 68000 ; absence de dépendance implicite à l'A5 de l'application |
| P1 | Interfaces MacTCP et réseau disponibles | `MacTCP.h` est absent de la toolchain : multiversal n'a pas de définitions MacTCP et `universal/CIncludes` ne contient que 6 fichiers bouchons. Choisir entre Universal Interfaces d'Apple, non redistribuables, et déclarations propres à Mamba ; inventorier versions MacTCP, cartes, passerelle et profils d'émulation | Configuration documentée et échange TCP minimal reproductible |
| P1 | Réseau du banc Snow | Constaté dans `nat/src/lib.rs` (v1.5.0) : le NAT ouvre côté hôte une socket vers l'adresse exacte visée par l'invité ; la passerelle `10.0.0.1` n'est pas traduite. Essayer MacTCP vers `127.0.0.1`, sinon publier le Samba témoin sur l'adresse locale du Mac. Driver DaynaPORT sous System 6 : la documentation Snow teste la 7.5.3, des utilisateurs de BlueSCSI emploient la 1.2.2 sous 6.0.8 | Échange TCP reproductible entre l'invité et le Samba témoin |
| P1 | Correspondance des identifiants | dirID et numéros de fichier HFS sur 32 bits ; SMB travaille par chemins et `FileId` sur 64 bits. Table bornée, stable pendant un montage ; établir qui gère les working directories pour un volume externe | Aucun identifiant réutilisé pendant un montage ; plafond mémoire de la table fixé |
| P1 | Énumération dans le Finder | Le Finder énumère par index (`PBGetCatInfo`, `ioFDirIndex`) : cache de dossier obligatoire. Le Finder Info coûte une requête par fichier sans l'extension AAPL (`fruit:aapl`, macOS) ; sinon requêtes composées. Estimation : 200 fichiers à 100 ms d'aller-retour sur MacIP, environ 20 s | Temps d'ouverture d'un dossier témoin mesuré sur Snow, par serveur |
| P1 | Limites de System 6 | Volume HFS de 2 Go au plus et compteurs de blocs sur 16 bits : plafonner taille et espace libre annoncés ; fichiers de plus de 2 Go refusés ou masqués explicitement. Dates : FILETIME UTC vers secondes depuis 1904 en heure locale, division 64 bits logicielle (pas de `DIVU.L` sur 68000), source du fuseau horaire à trouver | Aucun débordement dans le Finder ; conversion de dates testée sur l'hôte |
| P1 | Portabilité et coût de libsmb2 | Sonde de compilation faite ([ci-dessous](#sonde-libsmb2-et-décision)) ; mesure hôte du pic mémoire, des allocations et de la taille liée par Retro68 ; puis mesure sur cible après M1/M2 | Budget résident fixé avant M4 et respecté sur la plus petite cible |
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
- **Bancs.** Snow est le banc principal ([M0](#m0--infrastructure-et-faisabilité)). Mini vMac reste un secours sans réseau, QEMU `q800` sert à System 7, et BlueSCSI ou ZuluSCSI en mode DaynaPORT Wi-Fi au Plus réel.

### Sonde libsmb2 et décision

Compilation d'essai du 16 octobre 2026, hors dépôt et **sans exécution** : libsmb2 `4cce7691d2281dc9ecf0e5fa4d8d2f4860031df2`, GCC 12 de Retro68, `-m68000 -Os -ffunction-sections -fdata-sections`, sources amont inchangées.

| Mesure | Résultat | Statut |
| --- | --- | --- |
| Compilation des 53 `lib/*.c` | 49/53 sans complément ; 53/53 avec un en-tête de déclarations d'environ 110 lignes. Échecs initiaux : `socket.c`, `sync.c`, `libsmb2.c` (sockets et `poll` absents du SDK), `aes.c` (`aes.h` n'inclut pas `<stdint.h>`) | Constaté |
| Taille totale | Code 127 104 o, données constantes 38 377 o, noms MacsBug 14 240 o, `.data` 208 o, `.bss` 24 o | Constaté, avec le script de liens m68k générique et non celui de Retro68 |
| Client lecture seule | 120,7 Ko sans modification ; 96,4 Ko en neutralisant serveur et commandes d'écriture par `--wrap` ; 74 Ko sans la table d'erreurs NT | Constaté sur des binaires de mesure non exécutables |
| Objets et pile | `struct smb2_context` 4 060 o ; `struct smb2_pdu` 6 368 o par requête en vol ; jusqu'à 2 164 o de pile dans `smb2_read_data` | Constaté statiquement |
| Symboles à fournir | 15 fonctions réseau/POSIX absentes ; 10 suffisent en lecture seule : `socket`, `connect`, `getsockopt`, `setsockopt`, `fcntl`, `close`, `readv`, `writev`, `getaddrinfo`, `freeaddrinfo`. Les helpers libgcc 64 bits sont présents | Constaté |
| Allocations | Environ 265 sites (`malloc` 71, `calloc` 120, `strdup` 30, `realloc` 1, `smb2_alloc_*` 42), tous via la libc et donc substituables à l'édition de liens | Constaté ; substitution non essayée |
| Alignement | Aucune structure `packed` ; 13 lectures UTF-16 par `uint16_t *` calculé depuis le tampon reçu, dont 9 côté client. Un décalage impair envoyé par le serveur provoquerait une erreur d'adresse sur 68000 ; trois fonctions à corriger | Déduit du code, non exécuté |
| Liaison Retro68 `--mac-flat`, API lecture seule | Ressource plate de 174 002 o ; 137 541 o avec le `printf` entier de newlib et sans noms MacsBug, sources inchangées. Objets libsmb2 : 82 308 o de code et 30 840 o de données constantes, dont 23 168 o pour la table d'erreurs NT | Constaté, ressource non exécutable ([détail](../experiments/libsmb2/README.md#résultats-du-16-octobre-2026)) |
| Dépendances libc | `asprintf`, `sprintf`, `snprintf`, `vsnprintf` tirent le `printf` flottant de newlib (environ 26 Ko de code) ; `init.c` lit `NTLM_USER_FILE` par `fopen`/`fgets`, donc stdio, à neutraliser pour un hook File Manager | Constaté dans la carte d'édition de liens |
| Sessions hôte, Samba 4.19.9 | Dialectes 2.02, 2.10, 3.02 et 3.1.1, avec et sans signature : lecture exacte de 64 Ko, aucune fuite. Pics transitoires dominés par les requêtes en cours (quatre pendant un `stat`) ; `smb2_opendir` charge tout le dossier (202 entrées : 73,6 Ko sur l'hôte, plus un bloc contigu de 22,5 Ko) ; Finder Info lu par `AFP_AfpInfo` ; allocation refusée gérée proprement | Constaté sur l'hôte 64 bits ([détail](../experiments/libsmb2/README.md#sessions-hôte-contre-le-samba-témoin--constaté)) |

**Décision : libsmb2 adaptée est la voie principale.** Sources amont intactes en sous-module, adaptateur MacTCP pour les dix fonctions de transport sur le modèle `smb2_net_*` déjà employé par libsmb2 pour Wii/GameCube/NDS, allocateur sur un bloc fixe substitué à l'édition de liens, correctifs d'alignement et d'élagage minimes dans `patches/libsmb2/`. Motifs : la valeur de libsmb2 tient dans ses encodeurs et décodeurs, NTLMSSP, signature, crédits et requêtes composées, éprouvés contre des serveurs réels ; le brief exclut une réimplémentation prématurée du protocole ; la taille relevée paraît compatible avec un Mac Plus de 4 Mo.

**Repli : fork réduit.** Reprendre les primitives autonomes (MD4, MD5, HMAC, SHA, AES, ASN.1, UTF-16, horodatages, environ 15,5 Ko) et le codage des commandes utiles avec un modèle mémoire propre, seulement si la mesure sur cible dépasse le budget résident ou si l'adaptateur exige de réécrire au-delà du rôle de `socket.c`. La sonde, qui recommandait ce fork en voie principale, estimait un client minimal à 22–32 Ko de code ; cette estimation n'est pas une mesure.

**Estimation à confirmer, sans engagement :** 110–160 Ko de code et données constantes, 20–30 Ko de contexte et requêtes, 8–16 Ko de tampon de flux MacTCP, soit 150–250 Ko résidents hors caches. Un Mac Plus de 1 ou 2,5 Mo ne serait alors pas une cible.

Contraintes valables quelle que soit l'implémentation : le client SMB ne s'exécute qu'au niveau tâche ; un hook File Manager tourne sur la pile de l'application appelante, d'où une pile privée probable ; aucun appel au Memory Manager pendant un appel File Manager, une application pouvant passer un handle déréférencé comme tampon.

La taille liée par Retro68 et les sessions hôte contre Samba sont mesurées. Conséquences pour l'adaptation : ramener `SMB2_MAX_VECTORS` à une valeur basse, énumérer les dossiers en flux par l'API bas niveau plutôt que par `smb2_opendir`, appeler `smb2_set_sign()` pour signer (annoncer `SIGNING_REQUIRED` ne suffit pas). Restent les sessions contre macOS et un NAS, puis la mesure des correctifs. Procédure et résultats : [experiments/libsmb2](../experiments/libsmb2/README.md).

## 6. Jalons et critères d'acceptation

### M0 — Infrastructure et faisabilité

- [x] Lire le brief et adapter les consignes Shufflepuck dans `AGENTS.md`.
- [x] Auditer les fichiers de build, ressources et scripts de test pertinents de Shufflepuck, sans modification.
- [x] Vérifier l'existence du dépôt et des outils locaux ; consigner leurs versions réelles.
- [x] Établir cette planification avec sources et inconnues.
- [ ] Créer un squelette minimal C/Retro68/CMake, README et exclusions des produits générés.
- [ ] Configurer puis compiler une application de diagnostic Toolbox : fenêtre minimale, version système/machine/mémoire avec API compatible, fermeture propre ; aucun hook installé.
- [ ] Produire et inspecter application, ressources et disque ; lancer sous Mac Plus/System 6.0.7, puis SE/30 si disponible.
- [ ] Documenter le banc : ROM et système détenus localement, modèle émulé, RAM, version d'émulateur et transfert matériel.
- [ ] Établir une note d'interface externe System 6 sourcée, y compris ABI, montage et chaînage ; lister ce qui exige encore le prototype M1. [Note ouverte](notes/interface-externe-system6.md) ; le chemin des volumes à `vcbFSID` non nul reste à observer.

**Acceptation :** configuration/build reproductibles avec commandes et sorties conservées, diagnostic démarré sous System 6 (base 6.0.8), méthode de déploiement décrite, hypothèse de montage suffisamment précise pour coder M1.

**Banc retenu : Snow v1.5.0**, piloté sans fenêtre par [snow-runner](../tools/snow-runner/README.md), un exécutant fondé sur `snow_core`. Raisons : Plus, SE et SE/30 émulés au niveau matériel, erreurs d'adresse du 68000 émulées (absentes, d'après ses sources, de Mini vMac), carte DaynaPORT en NAT avec capture pcap, port série lisible par l'hôte, historique des traps, breakpoints et sauvegardes d'état. Constaté le 16 octobre 2026 : ROM Plus v3 et System 6.0.8 démarrent jusqu'au Finder sans intervention, environ 9 fois plus vite qu'un Plus réel. Restent à établir : System 6.0.7, SE/30, RAM émulée, sortie de l'application de test par le port série, MacTCP sur DaynaPORT et transfert vers le matériel. Mini vMac reste un secours sans réseau ; QEMU `q800` est réservé aux essais System 7.

**Diagnostic MambaTest, constaté le 16 octobre 2026 sous Snow.** Le squelette CMake (`CMakeLists.txt`, presets partagés, preset local non suivi) produit `MambaTest` ; [scripts/snow-bench.sh](../scripts/snow-bench.sh) l'installe comme Finder d'une copie de l'image de base, démarre le Mac sans fenêtre et lit son rapport sur le port modem. Un essai complet prend environ 1,2 s. Sur Plus et SE avec `boot608.hda` : `SysEnvirons` annonce le système `$0607` bien que le volume se nomme « System 6.0.8 » ; RAM de 4 Mo ; `BufPtr` abaissé à `$3F7E82`, soit environ 33 Ko réservés en haut de mémoire au démarrage ; **`ToExtFS` déjà non nul (`$3F8482`), dans cette zone réservée**, avec `.AFPTranslator` parmi les drivers, ce qui désigne AppleShare sans le prouver ; system heap libre de 16 à 19 Ko seulement ; `FSFCBLen` = 94. Conséquences : Mamba devra se chaîner à un `ToExtFS` existant, et son code résident ne tiendra pas dans le system heap sans l'agrandir ; la réservation en haut de mémoire est une piste à évaluer. Le rapport s'écrit sur le port série plutôt que dans une fenêtre, écart assumé par rapport à la case « fenêtre minimale », qui reste ouverte avec la validation 6.0.7.

### M1 — VirtualFS sans réseau

- [ ] Développer la plus petite installation réversible du gestionnaire et de ses données résidentes.
- [ ] Monter un volume `Mamba` avec un fichier texte témoin et des métadonnées cohérentes.
- [ ] Assurer énumération, ouverture, lecture, EOF, fermeture ; refuser explicitement l'écriture.
- [ ] Ouvrir le témoin depuis une application classique via les services normaux du système.
- [ ] Tester démontage, montage répété, fichier ouvert, mémoire insuffisante et coexistence AppleShare.

**Exécuté en émulation le 16 octobre 2026** (Snow, Plus, image « 6.0.8 » annoncée `$0607`) : montage du volume « Mamba » sur un drive à `dQFSID` non nul, énumération, ouverture, lecture, EOF, fermeture, refus d'écriture et démontage, 15 contrôles de MambaTest, puis volume affiché et ouvert par le vrai Finder et « Lisez-moi » lu par TeachText 1.2 ([détail](notes/interface-externe-system6.md#finder-réel)). Ensuite : uninstall refusé tant que le volume est monté, uninstall avec unhook en tête de chaîne ou sans unhook sous un autre hook, requête étrangère transmise, avec et sans AppleShare, 21 contrôles ([détail](notes/interface-externe-system6.md#uninstall-et-coexistence-avec-appleshare)). Restent montage répété, mémoire insuffisante, un volume AFP monté en même temps et le matériel. Le 16 octobre 2026, la même série passe sur Plus et SE/30 sous 6.0.8, 6.0.7 et 7.0.1, 36 contrôles ([détail](notes/interface-externe-system6.md#autres-systèmes-et-se30)).

**Acceptation :** volume réellement visible et lisible sous **System 6** (base 6.0.8, voir [critère de système](#critère-de-système)), appels tracés et cycle de vie compris. Volumes locaux intacts après les scénarios. C'est le premier verrou de faisabilité ; aucune intégration libsmb2 avant son franchissement.

### M2 — Contrat File Manager et stabilité

- [ ] Étendre à une arborescence témoin et aux opérations nécessaires aux applications choisies.
- [ ] Vérifier références de volumes/fichiers, working directories, catalogue, recherche, positions et erreurs.

Exécuté en émulation le 16 octobre 2026 : arborescence témoin à deux niveaux, WDCB, chemins, noms MacRoman, fichier de 8 Mo, 33 contrôles et navigation dans le Finder ([détail](notes/interface-externe-system6.md#arborescence-et-noms)). Les cases restent ouvertes : applications choisies, recherche, fichiers ouverts depuis un sous-dossier par une application tierce. Écriture étudiée sur le volume en mémoire le même jour : contrat des opérations de modification, 51 contrôles, copie, lancement et enregistrement par le vrai Finder et TeachText ([détail](notes/interface-externe-system6.md#écriture-sur-le-volume-en-mémoire)) ; la validation SMB de l'écriture reste en M6.
- [ ] Tester les chemins synchrones/asynchrones effectivement supportés et leur complétion unique.
- [ ] Mesurer mémoire résidente, pile, coût des lectures et croissance après montages répétés.
- [ ] Injecter erreurs et délais artificiels pour préparer la future liaison réseau.

Exécuté en émulation le 16 octobre 2026 : un `Read` asynchrone terminé 31 ticks plus tard par un CmdDone différé, completion routine appelée une fois ([détail](notes/interface-externe-system6.md#appel-asynchrone-et-cmddone-différé)). Depuis, l'attente sort le parameter block de la FSQueue et libère `FSBusy`, comme AppleShare : les volumes locaux sont servis pendant l'attente (2 à 3 ticks) ; au réveil, le parameter block revient en tête ou en queue de FSQueue ; 36 contrôles. La case reste ouverte : autres appels et annulation.

**Acceptation :** document lu par une application tierce, erreurs attendues, absence de fuite croissante et aucune altération locale. La stratégie pour faire progresser une requête lente est démontrée avant le couplage SMB.

### M3 — Transport MacTCP

- [ ] Résoudre les interfaces SDK, ouvrir le driver et gérer le cycle création/ouverture/envoi/réception/fermeture/libération.
- [ ] Commencer par IPv4 et une adresse/port saisis manuellement, contre un serveur d'écho contrôlé.
- [ ] Gérer lecture partielle, déconnexion, hôte muet, annulation, expiration et libération après erreur.
- [ ] Mesurer la réactivité pendant une opération, puis sans trafic ; aucune attente active non bornée.
- [ ] Exécuter sur SE/30 ; exécuter sur Plus avec le chemin MacIP si disponible, sinon marquer cette ligne non testée.

Exécuté en émulation le 17 octobre 2026 (Snow, Plus, 6.0.8, DaynaPORT SCSI/Link 1.2.2, MacTCP 2.0.6) : cycle création, ouverture, envoi, réception, fermeture et libération par un en-tête MacTCP propre à Mamba ; écho comparé à l'octet près ; SMB2 NEGOTIATE accepté par le Samba témoin ([détail](notes/mactcp-snow.md)). Ensuite, transport asynchrone avec délais, abandon, lectures partielles, coupure et refus, sur Plus et SE/30, 58 contrôles. Les cases restent ouvertes jusqu'à la validation sur matériel ; la réactivité pendant une opération n'est mesurée que dans l'application de test.

**Acceptation :** échange TCP reproductible et comparaison exacte des octets, délais et nettoyage vérifiés, transport utilisable indépendamment du File Manager.

### M4 — Portage minimal de libsmb2

- [ ] Intégrer libsmb2 comme sous-module `external/libsmb2` épinglé sur un SHA, modifications dans `patches/libsmb2/` ; inventorier licences et dépendances, choisir les éléments strictement nécessaires au client.
- [ ] Implémenter l'adaptateur MacTCP des dix fonctions de transport et le bloc de libsmb2 retenus par la [décision libsmb2](#sonde-libsmb2-et-décision) ; documenter les écarts amont.
- [ ] Corriger les lectures UTF-16 non alignées ; vérifier le refus propre d'un décalage impair envoyé par un serveur.
- [ ] Traiter allocations, temps, encodages, arithmétique 64 bits, alignement et limites des tampons.
- [ ] Connecter un partage connu : négociation, authentification, liste d'un dossier et lecture d'un fichier témoin.
- [ ] Tester signature et, selon le serveur, chiffrement ; mesurer taille, pic mémoire, pile, CPU et latence sur 68000/68030.
- [ ] Ajouter l'énumération des partages après la lecture connue ; conserver la saisie manuelle comme chemin utilisable.

Exécuté en émulation le 17 octobre 2026 : sous-module épinglé, adaptateur sockets sur MacTCP asynchrone, correctif gros-boutiste ; session SMB 2.1 complète (NTLMSSP, énumération, lecture de 64 Ko vérifiée) depuis MambaTest, sur Plus et SE/30 ([détail](notes/libsmb2-mactcp.md)). Restent : code résident, mémoire bornée, 3.x et signature, matériel.

**Acceptation :** l'application de test lit exactement un fichier sur un serveur contemporain avec politique identifiée. Aucun succès annoncé sur la seule compilation. Si mémoire ou CPU sont prohibitifs, documenter les mesures avant de poursuivre.

### M5 — Volume SMB en lecture seule

- [ ] Relier le contrat File Manager stabilisé au client SMB, avec un nombre borné de requêtes et de buffers.
- [ ] Mapper dossiers, références, EOF, erreurs distantes et permissions de lecture.
- [ ] Lire les resource forks et Finder Info selon une représentation serveur documentée, dès que requis par les documents témoins.
- [ ] Gérer perte réseau, démontage et références invalidées sans relancer silencieusement une opération ambiguë.
- [ ] Vérifier absence d'écriture distante et ouvrir plusieurs types de documents depuis le Finder.

**Acceptation :** ouverture réelle d'un document situé sur le partage SMB, sous System 6 (base 6.0.8, voir [critère de système](#critère-de-système)), depuis une application autre que Mamba, sur Plus et SE/30. Documenter les limites de métadonnées et les serveurs testés ; ne pas généraliser à tous les NAS.

<a id="critère-de-système"></a>**Critère de système, révisé le 17 octobre 2026.** La base est 6.0.8, conformément à [AGENTS.md](../AGENTS.md).
- 6.0.7 n'est plus une condition d'acceptation distincte. Constaté : sur l'image « 6.0.8 », `SysEnvirons` annonce `$0607`. 6.0.8 ne changerait que l'impression ; c'est une hypothèse, non vérifiée dans les sources Apple. Les essais M1 donnent les mêmes résultats sous 6.0.7 et 6.0.8.
- 6.0.7 et 7.0.1 restent des contrôles réguliers de non-régression (`scripts/snow-matrix.sh`).
- L'image réseau 6.0.7 n'est plus un prérequis de M5.
- La validation sur matériel reste distincte de l'émulation.

État au 17 octobre 2026, **exécuté en émulation** sous 6.0.8 contre Samba 4.19 ([E3](notes/m5-conception.md#expériences)) :
- volume SMB en lecture seule monté, énumération et lecture vérifiées par MambaTest ;
- `Lisez-moi.txt` ouvert par TeachText depuis le vrai Finder.

Ensuite, toujours sous 6.0.8 : sous-dossiers par WDCB ; Finder Info et resource forks lus dans les flux `AFP_AfpInfo` et `AFP_Resource` de Samba `vfs_fruit` ; ressource lue par le Resource Manager.

Depuis : éviction des nœuds, déconnexion au démontage et perte réseau (E6, E7).

Aucune case n'est cochée : il manque d'autres serveurs que Samba (et le repli AppleDouble), le traitement des noms, et la mesure du system heap sur un Plus de 4 Mo.

### M6 — Écriture et métadonnées

- [ ] Choisir et documenter les représentations supportées : AppleDouble et/ou flux nommés, avec matrice serveur.
- [ ] Implémenter création, modification, renommage et suppression ; examiner les enregistrements par fichier temporaire et remplacement. Contrat File Manager déjà exercé sur le volume en mémoire de MambaTrace (M2), à reprendre côté SMB.
- [ ] Définir flush, fermeture et résultat après perte réseau : aucune réussite avant le niveau de confirmation annoncé.
- [ ] Tester coupures entre mise à jour du data fork, du resource fork et des métadonnées ; documenter les garanties réellement possibles.
- [ ] Vérifier aller-retour exact des deux forks, type/creator, Finder Info et dates, plus noms MacRoman/Unicode et collisions.

**Acceptation :** document Macintosh complet modifié puis rouvert avec comparaison des forks et métadonnées attendues ; scénarios d'échec sans corruption silencieuse. Utiliser des partages et copies de test.

### M7 — Chooser et découverte

- [ ] Étudier les conventions du module Chooser compatible System 6, sans déplacer le cœur du client dans son interface.
- [ ] Saisir serveur, partage et compte ; monter/démonter avec erreurs compréhensibles et sans secrets dans les journaux.
- [ ] Étudier séparément résolution DNS, DNS-SD/Bonjour `_smb._tcp` et découverte des partages ; vérifier les possibilités multicast de la configuration MacTCP.
- [ ] Proposé : balayage NBNS du sous-réseau, sans multicast, à la manière de `nbtscan`. Une requête *node status* en unicast UDP 137 vers chaque adresse, soit 254 paquets au plus, avec des délais bornés et une annulation possible. Retenir les machines qui annoncent le suffixe `<20>` (service de partage de fichiers), puis lister leurs partages par `srvsvc`. NBNS ne dépend pas de SMB1, contrairement au browser NetBIOS abandonné avec lui ; WS-Discovery et SSDP/UPnP exigent multicast, XML et n'annoncent pas directement SMB. À vérifier : réponse NBNS par défaut de Windows, de macOS (`netbiosd`) et du Samba témoin ; portée limitée au sous-réseau, rien au-delà d'une passerelle MacIP.

**Acceptation :** montage depuis le Chooser sans outil de développement. La découverte automatique est facultative tant que la connexion manuelle est fiable.

### M8 — Performances, compatibilité et installation

- [ ] Profiler Mac Plus 8 MHz et SE/30 sur les chemins Ethernet/MacIP réellement disponibles.
- [ ] Fixer les budgets à partir des mesures : résident, pic de travail, pile, taille de blocs, catalogue, durée d'une opération et coût au repos.
- [ ] Optimiser les copies, allocations et échanges réseau seulement après identification des coûts dominants.
- [ ] Tester System 7 dans un profil distinct et documenter les différences sans relever le minimum System 6.
- [ ] Préparer installation, désinstallation et récupération après échec ; vérifier redémarrage avec AppleShare.

**Acceptation :** essais prolongés sur matériel, mesures publiées avec leur configuration, install et uninstall reproductibles. Aucun engagement chiffré de débit ou de RAM avant mesure.

## 7. Matrice de validation à constituer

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

## 8. Prochaine séquence concrète

L'état courant et l'étape suivante détaillée sont tenus à jour dans [REPRISE.md](REPRISE.md).

1. Créer le squelette de diagnostic et ses presets, sans installer de hook.
2. Exécuter configuration, compilation et vérification des produits ; noter les éventuels blocages de toolchain réels.
3. Préparer une copie du profil Plus/System 6.0.7 et lancer le diagnostic ; établir le transfert vers une machine réelle.
4. Compléter le contrat externe HFS à partir du document Apple manquant et d'expériences ciblées ; décider du mode de résidence.
5. Réaliser le volume mémoire M1 et ses essais de coexistence avant d'engager le transport SMB.

Les noms exacts des cibles CMake et des scripts Mamba restent à définir dans cette séquence. Les commandes Shufflepuck ne sont pas présentées comme déjà disponibles dans Mamba.

## 9. Limites de cette étude et traçabilité

Les outils locaux ont été interrogés sans configuration ni build applicatif. Les sources Shufflepuck, Retro68 et la note de mac68k-rpi-circle ont été lues sans modification. Aucune ROM, image système, dépendance tierce ou configuration de serveur n'a été installée.

La consultation Web initiale a fourni les passages techniques indiqués. Certains liens avaient échoué : PDF historique intégral, PDF IV trop volumineux, miroir HTML MacTCP et quelques accès directs à des fichiers amont. Le volume IV a ensuite été obtenu dans la bibliothèque locale de l'utilisateur et ses passages pertinents consultés ; la limite d'accès à ce volume est levée. Pour les autres sources concernées, les conclusions restent limitées aux extraits explicitement indiqués. Une tentative `rtk proxy curl -fsSL https://vintageapple.org/inside_o/` a retourné le code 6 (résolution DNS indisponible depuis le shell) ; les consultations Web utiles ont utilisé l'outil dédié.

La preuve décisive, **un volume Mamba natif, monté et lu sous System 6**, est apportée en émulation (base 6.0.8, puis matrice 6.0.7 et 7.0.1 ; voir M1 et M5). Il manque la validation sur matériel. Ce document organise les expériences qui doivent l'apporter ; il ne la présuppose pas.
