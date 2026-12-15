# Roadmap

[English](../en/roadmap.md)

Cette page suit l'avancement de Mamba par jalon, au 18 octobre 2026. Chaque jalon est décomposé en critères ; un critère est coché lorsque le résultat qui le satisfait est établi, et la case renvoie au document qui l'établit. Le raisonnement et les mesures figurent dans ces documents, non dans cette page.

## Conventions

Une case cochée signifie que le critère est rempli **en émulation**, sous Snow, sur Macintosh Plus et SE/30 dotés de 4 Mo de mémoire. La date et la référence de la preuve accompagnent la case.

Une case vide désigne un critère ouvert ; la ligne précise ce qui reste à faire.

La validation **sur matériel** fait l'objet d'une case distincte dans chaque jalon. Aucune n'est cochée à ce jour : aucun essai n'a été mené sur un Macintosh réel.

Le système de référence est **System 6.0.8**. Les versions 6.0.7 et 7.0.1 servent de contrôle de non-régression (`scripts/snow-matrix.sh`) et ne constituent pas des critères distincts (voir [critère de système](#critère-de-système)).

## Jalons

| | Jalon | État |
| --- | --- | --- |
| M0 | Infrastructure et faisabilité | presque terminé : banc à documenter, fenêtre minimale écartée |
| M1 | Volume en mémoire, sans réseau | **fait en émulation** (16 octobre 2026) ; restent montage répété, mémoire insuffisante, volume AFP simultané |
| M2 | Contrat File Manager et stabilité | en cours : arborescence, WDCB et async faits ; applications tierces et annulation ouvertes |
| M3 | Transport MacTCP | **fait en émulation** (17 octobre 2026) ; MacIP et matériel ouverts |
| M4 | Portage minimal de libsmb2 | en cours : session complète faite ; signature, 3.x et mesures ouvertes |
| M5 | Volume SMB en lecture seule | en cours : volume monté, documents de plusieurs types et application ouverts depuis le Finder sur Plus et SE/30, trois configurations Samba et partage macOS ; `HSetVol` servi ([FS-08](notes/fs-08-hsetvol-default-directory.md)) ; NAS et matériel ouverts |
| M6 | Écriture et métadonnées | non commencé côté SMB ; contrat d'écriture exercé sur le volume en mémoire |
| M7 | Chooser et découverte | **fait en émulation** : connexion par le Chooser, partages, découverte des serveurs et noms `.local` sur Plus et SE/30 ; balayage réel et matériel ouverts |
| M8 | Performances, compatibilité et installation | non commencé ; premières mesures mémoire faites |
| M9 | Indicateur d'activité réseau | non commencé ; comportement observé sous AppleShare |

## Prochaines étapes

Par ordre de priorité, au 19 octobre 2026 :

1. **Matériel** : la disquette de distribution s'installe, et une SE/30 réelle a monté un volume depuis le Chooser ; sur un Plus réel, MacTCP manque de place à sa première ouverture ([CH-05](notes/ch-05-broadcast-discovery-and-dialog.md)). Après correction, la recherche par broadcast est rapide sur la SE/30 réelle, et une copie de 38 Mo a abouti. Fetch reçoit environ quatre fois plus vite que Mamba sur la même SE/30. Restent : trouver où Mamba perd ce temps, mesurer le system heap du Plus, puis valider M1, M3 et M5.
2. **Chooser** : durée du balayage sur un vrai sous-réseau ; connexion par le Chooser sous 7.0.1, 7.5.3 et 6.0.7 ([CH-04](notes/ch-04-server-discovery.md)). Le banc réseau passe déjà sur la SE/30 sous 7.0.1 avec MacTCP et sous 7.5.3 avec Open Transport ([NT-03](notes/nt-03-system-7-network.md)).
3. **Coexistence avec AppleShare** : monter un volume AFP (serveur Netatalk) pendant que le volume Mamba est servi. En émulation, un volume AppleShare et le volume Mamba sont montés ensemble et lus par les mêmes appels ([BN-04](notes/bn-04-appleshare-comparison.md)) ; sur matériel, la box Internet ne transmet pas AppleTalk. Reste à alléger les entrées de liste de SMB2, plus lourdes que celles d'AFP.
4. **NAS** : en essayer un si l'un est disponible, pour clore M5.

## Décisions en attente

- Publier la branche de travail `etat-initial` et l'intégrer à `main`.
- Fixer le budget de mémoire résidente visé sur le Mac Plus, et la place de Windows parmi les serveurs visés.
- Choisir le driver DaynaPORT SCSI/Link selon le processeur, quand le PowerPC sera traité : 1.2.2f0 sur 68000, où la 1.2.5f1 provoque une address error au démarrage ; probablement 1.2.5f1 sur PowerPC, pour son réglage propre à ce processeur. L'installeur de Mamba laisse aujourd'hui en place une 1.2.5f1 déjà installée. Il faut d'abord essayer la 1.2.2f0 sur un Power Macintosh réel, la 1.2.5f1 sur la SE/30, et permettre à MakeInstaller de remplacer une version plus récente ([NT-08](notes/nt-08-daynaport-driver-versions.md)).

## M0 — Infrastructure et faisabilité

- [x] Lire le brief et adapter les consignes Shufflepuck dans [AGENTS.md](../../AGENTS.md).
- [x] Auditer build, ressources et scripts de Shufflepuck, sans modification.
- [x] Vérifier le dépôt et les outils locaux ; consigner leurs versions.
- [x] Établir la planification avec sources et inconnues ([étude initiale](notes/st-01-initial-study.md)).
- [x] Squelette C/Retro68/CMake, exclusions des produits générés, README de projet ([README](../../README.fr.md), 18 octobre 2026).
- [x] Application de diagnostic Toolbox compilée et lancée sous System 6, rapport sur le port modem, aucun hook (16 octobre 2026, [constats M0](notes/bn-01-snow-bench-and-diagnostic.md)).
- [ ] Fenêtre minimale : écart assumé, le rapport série suffit au banc. À rouvrir si une interface devient nécessaire avant M7.
- [x] Produire application, ressources et disque ; lancer sous Plus et SE/30 (16 octobre 2026, [autres systèmes et SE/30](notes/bn-02-other-systems-and-se30.md)).
- [ ] Documenter le banc : ROM et système détenus localement, modèle émulé, RAM, version d'émulateur, transfert vers le matériel. ROM, systèmes, modèles émulés, mémoire et version d'émulateur sont décrits dans le [banc d'essai](contributing/test-bench.md) (18 octobre 2026) ; le transfert vers le matériel n'est pas établi.
- [x] Note d'interface externe System 6 sourcée : ABI, montage, chaînage ([note](notes/fs-01-toextfs-observation.md), 16 octobre 2026).

**Acceptation :** build reproductible avec commandes et sorties conservées, diagnostic démarré sous System 6.0.8, méthode de déploiement décrite, hypothèse de montage assez précise pour coder M1.

## M1 — Volume en mémoire, sans réseau

- [x] Plus petite installation réversible : INIT dans le system heap, driver `.Mamba`, uninstall par `Control` 128 (16 octobre 2026, [uninstall](notes/fs-07-uninstall-and-appleshare.md)).
- [x] Volume « Mamba » monté avec un fichier témoin et des métadonnées cohérentes ([M1](notes/fs-04-ram-volume-read-only.md)).
- [x] Énumération, ouverture, lecture, EOF, fermeture ; écriture refusée sur un accès en lecture.
- [x] Témoin ouvert par TeachText 1.2 depuis le vrai Finder ([Finder réel](notes/fn-01-real-finder.md)).
- [x] Démontage, refus d'un démontage avec fichier ouvert, `Eject` du Finder ([démontage](notes/fn-02-eject-before-unmountvol.md)).
- [x] Coexistence avec le hook d'AppleShare : requête étrangère transmise, uninstall sous un hook chaîné ([uninstall](notes/fs-07-uninstall-and-appleshare.md)).
- [ ] Montage répété du volume en mémoire.
- [ ] Mémoire insuffisante au démarrage et au montage.
- [ ] Volume AFP monté par AppleShare en même temps (Netatalk).
- [ ] Validé sur matériel (Plus, SE/30).

**Acceptation :** volume visible et lisible sous System 6.0.8, appels tracés, cycle de vie compris, volumes locaux intacts. Premier verrou de faisabilité, franchi en émulation.

## M2 — Contrat File Manager et stabilité

- [x] Arborescence témoin : dossiers, WDCB, chemins complets et relatifs, noms MacRoman sans casse, fichier de 8 Mo (16 octobre 2026, [arborescence](notes/fs-05-tree-and-names.md)).
- [x] Références de volumes et de fichiers, working directories, catalogue, positions et erreurs : 53 contrôles dans les six cases de la matrice (18 octobre 2026).
- [x] Contrat d'écriture sur le volume en mémoire : création, écriture, EOF, renommage, déplacement, suppression, verrous, disque plein ; copie et enregistrement par le Finder et TeachText ([écriture](notes/fs-06-writing-on-ram-volume.md)).
- [x] `Read` asynchrone : CmdDone différé, completion routine appelée une fois, parameter block sorti de la FSQueue pendant l'attente, remis en tête ou en queue au réveil ([async](notes/as-01-asynchronous-read.md)).
- [ ] Autres appels asynchrones et annulation.
- [ ] Applications tierces choisies (au-delà de TeachText), documents ouverts depuis un sous-dossier.
- [ ] Recherche dans le catalogue.
- [ ] Mémoire résidente, pile et coût des lectures après montages répétés.
- [ ] Erreurs et délais injectés au niveau du File Manager (la perte réseau du volume SMB est faite, voir M5).
- [ ] Validé sur matériel.

**Acceptation :** document lu par une application tierce, erreurs attendues, pas de fuite croissante, aucune altération locale ; progression d'une requête lente démontrée avant le couplage SMB.

## M3 — Transport MacTCP

- [x] Interfaces MacTCP propres à Mamba, driver `.IPP` ouvert, cycle création, ouverture, envoi, réception, fermeture, libération (17 octobre 2026, [MacTCP sous Snow](notes/nt-01-mactcp-under-snow.md)).
- [x] IPv4, adresse et port donnés par le banc, contre un serveur d'écho contrôlé ; octets comparés.
- [x] Lecture partielle, coupure, hôte muet, délai, abandon, refus, libération après erreur ([transport asynchrone](notes/nt-01-mactcp-under-snow.md#transport-asynchrone-et-banc-automatique)).
- [ ] Réactivité pendant une opération, hors de l'application de test, et coût sans trafic.
- [x] Exécuté sur Plus et SE/30 par DaynaPORT (émulation).
- [ ] Chemin MacIP sur Plus (LocalTalk) : non testé.
- [ ] Validé sur matériel.

**Acceptation :** échange TCP reproductible, octets identiques, délais et nettoyage vérifiés, transport indépendant du File Manager.

## M4 — Portage minimal de libsmb2

- [x] libsmb2 en sous-module épinglé, modifications dans `patches/libsmb2/` (17 octobre 2026, [libsmb2 sur MacTCP](notes/nt-02-libsmb2-on-mactcp.md)).
- [x] Adaptateur sockets sur MacTCP asynchrone et bloc de libsmb2 ([adaptateur](notes/nt-02-libsmb2-on-mactcp.md#adaptateur-sockets-srcnetsocket_shimc)).
- [x] Partage connu : négociation SMB 2.1, NTLMSSP, liste d'un dossier, lecture d'un fichier de 64 Ko vérifiée par cksum, sur Plus et SE/30 ([session](notes/nt-02-libsmb2-on-mactcp.md#session-constatée)).
- [ ] Lectures UTF-16 non alignées et refus d'un décalage impair envoyé par un serveur.
- [ ] Revue complète : temps, encodages, arithmétique 64 bits, limites des tampons.
- [ ] Signature, dialectes 3.x et chiffrement selon le serveur.
- [ ] Taille, pic mémoire, pile, CPU et latence mesurés sur 68000 et 68030 réels.
- [ ] Énumération des partages, saisie manuelle conservée.
- [ ] Validé sur matériel.

**Acceptation :** l'application de test lit exactement un fichier sur un serveur contemporain à politique identifiée ; mesures documentées avant de poursuivre si mémoire ou CPU sont prohibitifs.

## M5 — Volume SMB en lecture seule

- [x] Contrat File Manager relié au client SMB résident, sur pile privée, avec table de nœuds et bloc bornés (17 octobre 2026, [SM-03](notes/sm-01-smb-client-placement.md)).
- [x] Dossiers, références, EOF et erreurs distantes ; écriture refusée.
- [x] Finder Info et resource forks lus dans `AFP_AfpInfo` et `AFP_Resource` (Samba `vfs_fruit`), ressource lue par le Resource Manager (MF-01).
- [x] Éviction des nœuds, ID stables, fichier ouvert conservé (SM-05).
- [x] Perte réseau (coupure et silence), déconnexion et libération du bloc au démontage (SM-06).
- [x] Mémoire mesurée sur un Plus de 4 Mo ; profil de production allégé (MM-02, MM-03).
- [x] Document du partage ouvert par TeachText depuis le vrai Finder, sur Plus (18 octobre 2026, [réorganisation](notes/bn-03-english-reorganisation.md)).
- [x] Plusieurs types de documents ouverts depuis le Finder, et TeachText lancé depuis le partage, sur Plus et SE/30 (18 octobre 2026, [FN-04](notes/fn-04-document-types-and-applications.md)).
- [x] Samba sans AAPL (flux nommés seuls) et sans flux nommés, avec le repli AppleDouble (18 octobre 2026, [MF-03](notes/mf-03-streams-without-aapl-and-appledouble.md)).
- [x] Partage de fichiers de macOS : compte Standard coché pour le partage Windows, signature exigée, horodatage NTLMv2 du serveur (18 octobre 2026, [SM-09](notes/sm-09-macos-file-sharing.md)).
- [x] Refus de connexion intermittent sur le Plus expliqué : NAT de Snow et port local réutilisé par MacTCP ; port local choisi par Mamba (19 octobre 2026, [SM-10](notes/sm-10-intermittent-connection-refusal.md)).
- [ ] NAS.
- [x] Noms : `:`, plus de 31 octets, Unicode décomposé (NFD), caractères absents de MacRoman, collisions ; aucun fichier masqué (18 octobre 2026, [SM-08](notes/sm-08-mac-names.md)).
- [ ] Validé sur matériel.

**Acceptation :** document du partage SMB ouvert sous System 6.0.8 par une application autre que Mamba, sur Plus et SE/30 ; limites de métadonnées et serveurs testés documentés, sans généraliser à tous les NAS.

## M6 — Écriture et métadonnées

- [ ] Représentations supportées choisies et documentées (AppleDouble, flux nommés), avec matrice serveur.
- [ ] Création, modification, renommage, suppression côté SMB ; enregistrement par fichier temporaire et remplacement.
- [ ] Flush, fermeture et résultat après perte réseau : aucune réussite annoncée avant confirmation.
- [ ] Coupures entre data fork, resource fork et métadonnées ; garanties réelles documentées.
- [ ] Aller-retour exact des deux forks, type/creator, Finder Info, dates ; noms MacRoman/Unicode et collisions.
- [ ] Validé sur matériel.

**Acceptation :** document Macintosh complet modifié puis rouvert, forks et métadonnées comparés ; échecs sans corruption silencieuse.

## M7 — Chooser et découverte

- [x] Conventions d'un module Chooser compatible System 6, sans y déplacer le client : entrée `RDEV` minimale sous 6.0.8 et 7.0.1, en émulation (19 octobre 2026, [CH-01](notes/ch-01-chooser-device-package.md)).
- [x] Saisie du serveur, du partage et du compte ; montage et démontage avec erreurs compréhensibles, sans secret dans les journaux (19 octobre 2026, en émulation sur Plus et SE/30, [CH-02](notes/ch-02-chooser-connection.md)).
- [x] Découverte des partages d'un serveur, connectés dans la même session (19 octobre 2026, en émulation sur Plus et SE/30, [CH-03](notes/ch-03-shares-and-discovery.md)).
- [x] Découverte des serveurs sans multicast : questions unicast mDNS `_smb._tcp` et NetBIOS, deux tours ; Mac trouvé par mDNS, Samba par NetBIOS (19 octobre 2026, en émulation sur Plus et SE/30, [CH-04](notes/ch-04-server-discovery.md)).
- [x] Noms `.local` résolus par les réponses de la découverte (19 octobre 2026, [CH-04](notes/ch-04-server-discovery.md)). Les noms DNS classiques sont abandonnés au profit de la découverte.
- [ ] Validé sur matériel.

**Acceptation :** montage depuis le Chooser sans outil de développement ; la découverte reste facultative tant que la saisie manuelle est fiable.

## M8 — Performances, compatibilité et installation

- [ ] Profil sur Plus 8 MHz et SE/30 par les chemins Ethernet et MacIP réellement disponibles.
- [ ] Budgets fixés d'après les mesures : résident, pic, pile, blocs, catalogue, durée d'une opération, coût au repos.
- [ ] Optimisations seulement après identification des coûts dominants.
- [ ] Appels asynchrones du volume SMB : rendre la main aussitôt et terminer par la completion différée ([Appels asynchrones](how-it-works/asynchronous-calls.md)), libsmb2 progressant depuis les completion routines de MacTCP. Aujourd'hui le hook sert la requête jusqu'au bout : l'application n'a aucun processeur pendant une lecture, contre 11 % avec AppleShare sur la SE/30 émulée ([BN-04](notes/bn-04-appleshare-comparison.md)). N'empêche pas l'usage ; rouvre la décision [SM-01](notes/sm-01-smb-client-placement.md). Mesurer d'abord la part d'attente dans la boucle de `tcp_stream.c`.
- [ ] Profil System 7 distinct, différences documentées sans relever le minimum System 6.
- [x] Installeur complet : Mamba, MacTCP, EtherTalk, shell Ethernet, driver DaynaPORT et Wi-Fi DA, avec les Network Software Installer d'Apple sur le même disque ; essayé en émulation sur Plus en 6.0.8 et SE/30 en 7.0.1, banc réseau compris (2 novembre 2026, [NT-06](notes/nt-06-installing-the-network-stack.md)).
- [ ] Installation, désinstallation, récupération après échec ; redémarrage avec AppleShare.
- [ ] Validé sur matériel, essais prolongés.

**Acceptation :** essais prolongés sur matériel, mesures publiées avec leur configuration, installation et désinstallation reproductibles.

## M9 — Indicateur d'activité réseau

Pendant un transfert AppleShare, deux flèches opposées clignotent à gauche du menu Pomme, d'autant plus longtemps que la requête tarde. Mamba n'affiche rien de tel. Ce jalon établit d'abord comment le poste de travail AppleShare produit cet indicateur, puis en donne un équivalent à Mamba.

- [ ] Désassemblage du fichier AppleShare de System 6.0.8 : ressource et routine qui dessinent l'indicateur ; contexte d'exécution (Time Manager, VBL, `jGNEFilter` ou autre) ; seuil de déclenchement et cadence ; écriture en mémoire écran ou appel à QuickDraw ; protection du curseur et de la barre des menus. Les conclusions sont consignées dans une note qui décrit le comportement sans reprendre de code ni de ressource d'Apple.
- [ ] Capture sous Snow de l'indicateur d'AppleShare, image par image, sur Plus et SE/30 : position, dimensions, durée d'affichage selon la requête.
- [ ] Dessin propre à Mamba, affiché pendant une requête SMB qui dure, sans trace après un redessin de la barre des menus ni conflit avec le curseur, sous 6.0.8 et 7.0.1.
- [ ] Coexistence avec un volume AppleShare monté en même temps.
- [ ] Validé sur matériel.

**Acceptation :** l'indicateur apparaît pendant les requêtes longues et seulement pendant elles, sans dégrader l'écran, la réactivité ni la mémoire disponible ; la note d'étude précède le code.

## Critère de système

Révisé le 17 octobre 2026. La base est **System 6.0.8**.

- 6.0.7 n'est plus une condition d'acceptation distincte : sur l'image « 6.0.8 », `SysEnvirons` annonce `$0607`, et les essais donnent les mêmes résultats sous les deux.
- 6.0.7 et 7.0.1 restent des contrôles réguliers de non-régression.
- La validation sur matériel reste distincte de l'émulation.
