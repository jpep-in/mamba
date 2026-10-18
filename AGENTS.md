# Mamba — consignes pour les agents

@/Users/john/.codex/RTK.md

## Mission et priorités

- Client SMB2/3 natif pour Macintosh classique, en C avec Retro68/CMake. Le système Apple reste en place.
- Cibles initiales : Mac Plus 68000 à 8 MHz et SE/30, sous **System 6.0.8**, système de base du banc ; 6.0.7 et 7.0.1 sont essayés régulièrement (`scripts/snow-matrix.sh`). System 7 viendra ensuite ; le LC475 n'est pas une cible System 6.
- Priorités : intégrité des données et du système > compatibilité System 6 > réactivité et mémoire > fonctionnalités > style moderne.
- Suivre [le brief](Mamba_Codex_Brief.md) et la [roadmap](docs/fr/roadmap.md), qui fait référence pour l'avancement ; l'étude initiale des pistes figure dans la note [Étude initiale des pistes](docs/fr/notes/2026-10-16-initial-study.md). Valider M0, puis le volume virtuel M1, avant le portage SMB.
- Documentation : voir l'[index](docs/fr/README.md). Les arborescences `docs/fr/` et `docs/en/` sont parallèles ; une page modifiée l'est dans les deux langues, dans le même changement. Les informations sont réparties comme l'index l'indique : les mesures dans des notes datées, les choix de conception dans la page de fonctionnement du composant concerné, l'avancement dans la roadmap, où une case n'est cochée, dans les deux langues, qu'avec le lien vers sa preuve.
- Style de la documentation : celui d'un manuel technique, au ton neutre et précis, en phrases complètes. Pas de formules lapidaires ni d'intitulés de remplissage. Les notions du Macintosh sont expliquées dans les pages de fonctionnement de Mamba, dans la mesure où elles éclairent sa conception. Des diagrammes Mermaid peuvent illustrer les enchaînements.
- Pour reprendre le travail : état, prochaines étapes et décisions en attente dans la [roadmap](docs/fr/roadmap.md) ; prérequis du poste dans [Construction](docs/fr/contributing/build.md) et [Banc d'essai](docs/fr/contributing/test-bench.md). À la fin de chaque étape significative : une note datée, la page de fonctionnement concernée et la roadmap, dans les deux langues.
- Le livrable visé est un véritable volume Finder. Une fenêtre de diagnostic ou un disque HFS contenant l'application ne prouve pas le montage d'un système de fichiers Mamba.

## Méthode de travail

- Avant une modification, inspecter l'état Git et le diff des fichiers concernés. Préserver les changements de l'utilisateur, le brief et la licence existante.
- Lire les documents directement pertinents ; éviter les lectures massives de notes et de fichiers générés. Préférer `rg` pour localiser les informations.
- Pour une décision d'architecture, exposer le problème, les sources, les hypothèses et l'expérience permettant de trancher avant de développer une solution étendue.
- Distinguer systématiquement : **constaté dans les sources**, **proposé**, **compilé**, **exécuté en émulation**, **validé sur matériel**. Une case de jalon n'est cochée qu'avec une preuve correspondant à son critère.
- Documenter une décision ou un résultat nouveau dans le même changement que le code concerné.
- Langue : code, identifiants, commentaires, scripts et messages des programmes (rapport de MambaTest compris) en anglais. Documentation (`docs/`, ce fichier) en français accentué, termes Apple en anglais. Les noms des données de test (« Lisez-moi », « temoin », « Dossier-200 »…) restent tels quels : ce sont des fixtures.
- Code propre : fichiers courts à responsabilité unique, fonctions dont le nom dit l'intention, pas d'abstraction anticipée (KISS, YAGNI).
- Garder en anglais les termes techniques Apple et système, tels qu'Inside Macintosh les emploie : hook, CmdDone, completion routine, parameter block, drive queue, VCB queue, VBL task, driver, refnum, system heap, heap zone, nonrelocatable block, allocation block, Chooser… Pas de traduction maison (« crochet », « fin de commande »), ni de terme anglais étranger au vocabulaire d'Inside Macintosh (« arena ») : décrire plutôt l'objet avec les mots d'Apple.
- Créer dossiers et abstractions à mesure des besoins. Pas de refonte générale, de dépendance importée ou de fichier décoratif pour anticiper des jalons lointains.

## Sources et réutilisation

- Shufflepuck Cyber (`../shufflepuck-cybercafe`) est une référence en lecture seule pour Retro68, CMake, Rez, Mini vMac et les transferts préservant les forks. Ne pas modifier ce dépôt ni reprendre sa logique, ses ressources de jeu ou ses constantes.
- Reprendre sa discipline 68000 et ses diagnostics optionnels. Ne pas transposer son rendu, sa boucle de jeu ni son transport AppleTalk comme architecture SMB.
- Consulter d'abord les documents Apple historiques et les interfaces réellement disponibles dans la toolchain. Vérifier les détails critiques dans les sources et par une expérience ciblée.
- Basilisk II ExtFS est une référence conceptuelle : son installation exige FSM 1.2 et dépend de l'émulateur. Ne pas présenter ce code comme un pilote natif System 6.
- libsmb2 reste le candidat protocolaire initial ; examiner son transport et ses dépendances avant de choisir un adaptateur. Une API asynchrone ne garantit pas une interface réseau substituable.
- La note `../mac68k-rpi-circle/archive-fr/research_notes/appletalk_smb_gateway_projects.md` oriente le banc d'essai et l'étude des métadonnées. Confirmer les faits externes auprès des projets amont avant de les adopter.
- Vérifier la provenance, la révision et la licence de chaque composant repris ; conserver les notices et documenter les modifications. Ne pas importer automatiquement des sources tierces.
- Les sources d'étude vont dans `reference/`, ignoré par Git : `scripts/fetch-reference.sh` liste le catalogue et clone un dépôt à la demande. Demander avant de cloner. Ces copies restent en lecture seule : ni compilation, ni modification, ni reprise de code sans licence compatible.
- Un composant réellement compilé devient un sous-module dans `external/`, épinglé sur un tag ou un SHA, jamais `master`/`main`. Ses modifications vont dans `patches/<composant>/`, minimales et documentées. libsmb2 n'y entre qu'à son intégration en M4.

## C, ABI et mémoire Macintosh

- Générer du code exécutable sur 68000, sans FPU ni instruction réservée aux 68020/68030. L'assembleur ciblé doit justifier son besoin et ses conventions d'appel.
- Écrire du C simple, proche des usages Toolbox. Ne pas imposer aux bibliothèques tierces une conversion globale vers un dialecte ancien.
- Ne jamais supposer que `int` fait 16 bits : le GCC local observé utilise `short` sur 16 bits, `int`/`long` et pointeurs sur 32 bits. Vérifier les tailles et dispositions avec les options effectives de la cible.
- Utiliser les types du SDK pour l'ABI Macintosh et des largeurs explicites pour le protocole. Vérifier alignement, remplissage des structures, passage des paramètres, registres préservés et conversions entre tailles.
- Le 68000 est big-endian et exige des accès correctement alignés. Décoder explicitement les champs SMB ; ne pas convertir un tampon réseau en structure C par simple cast.
- Tester les calculs de taille et de position : débordements, conversions signées/non signées et passage des offsets SMB 64 bits vers les limites du File Manager classique.
- Clarifier pour chaque tampon son propriétaire, sa durée de vie et son contexte d'accès. Aucun paramètre d'E/S asynchrone ne doit référencer une pile ou une zone libérée avant sa fin.
- Le code résident ne doit pas dépendre du tas, des ressources purgeables ou du monde de variables globales d'une application quittée. Valider A5, les callbacks et le déchargement avant toute installation persistante.

## File Manager et volume virtuel

- La voie System 6 reste à prouver : `ToExtFS`, routage des opérations, Drive Queue, VCB, FCB, références et démontage doivent former un ensemble cohérent. Ne pas considérer l'écriture d'un hook comme un montage complet.
- Isoler les accès aux structures système derrière une petite couche documentée. Chaque offset ou convention historique doit avoir une source et une vérification sur la cible.
- Préserver les gestionnaires déjà installés, notamment AppleShare : identification du propriétaire, chaînage, opérations étrangères et ordre d'installation/désinstallation sont des critères de test.
- Tout gestionnaire encore référencé doit rester résident. Refuser proprement un démontage occupé ; ne pas libérer de code ou de données utilisés par une requête en cours.
- Retourner une erreur Macintosh explicite pour une opération non prise en charge. Aucun stub ne doit annoncer un succès fictif.
- Ne pas supposer la disponibilité des interfaces introduites après System 6, notamment les appels fondés sur `FSSpec` ou FSM 1.2. Vérifier la version minimale de chaque appel effectivement utilisé.

## Transport, SMB et réactivité

- Séparer la couche File Manager, le modèle de fichiers, le client SMB, le transport MacTCP et l'interface utilisateur. Les créer progressivement à partir des preuves de concept.
- MacTCP passe par le Device Manager ; ne pas supposer `socket()`, `poll()`, `readv()` ou `writev()` disponibles sur le Mac.
- Préférer des opérations asynchrones avec délais bornés et annulation définie. Prévoir le progrès des opérations quand Finder ou une autre application est active, pas seulement dans la boucle du diagnostic.
- Dans les callbacks sensibles et interruptions, enregistrer l'état minimal ; reporter les traitements complexes dans un contexte sûr. Ne pas réentrer dans File Manager pour écrire un journal depuis son propre hook.
- Aucune attente active non bornée. Les réveils doivent correspondre à une opération en cours ou à une échéance utile, sans traitement périodique à vide.
- SMB2/3 uniquement. Mesurer authentification, signature et chiffrement selon la politique réelle du serveur ; ne pas affaiblir sa sécurité comme solution par défaut.
- Ne pas consigner mots de passe, secrets de session ou hachages d'authentification. Épingler la révision de libsmb2 lors de son intégration.
- MacIP peut fournir le transport IP sur LocalTalk. TashTalk/TashRouter et une passerelle MacIP servent éventuellement au banc d'essai ; une traduction AFP ↔ SMB changerait la mission de Mamba.

## Fichiers Macintosh et performances

- Préserver data fork, resource fork, Finder Info, type/creator et dates. Étudier leur lecture dès le volume SMB en lecture seule ; réserver à M6 la validation des modifications et de l'aller-retour complet.
- Rendre explicites les règles MacRoman/Unicode, les limites de noms, les collisions et les fichiers distants trop grands. Ne pas tronquer silencieusement.
- Comparer AppleDouble et flux nommés sur les serveurs réellement testés. Les comportements de Samba `vfs_fruit` ne garantissent pas ceux de tout NAS.
- Limiter allocations, copies et parcours de catalogue dans les chemins fréquents. Définir des plafonds de mémoire, de requêtes et de cache avant de les étendre.
- Les entiers 64 bits nécessaires à SMB et la cryptographie ont un coût à mesurer ; ne pas les remplacer par une troncature. Éviter le flottant et les calculs coûteux inutiles.
- Instrumentation désactivée par défaut, mesures en RAM puis export dans un contexte sûr. Comparer les builds avec la même instrumentation et la même configuration réseau.

## Construction, essais et Git

- Réutiliser la toolchain locale existante avant d'en reconstruire une. Séparer les presets partagés et les chemins propres au poste.
- Distinguer binaire de code, application avec ressources et image `.dsk`. Vérifier les forks, type/creator et ressources après packaging et transfert.
- Ne jamais modifier une image disque ouverte par un émulateur. Employer des copies de travail et vérifier les transferts par relecture ; conserver les images système et ROM hors Git.
- Tester les calculs et transformations purs sur l'hôte ; tester les traps, l'ABI, le montage et les callbacks sous System 6.0.8, et régulièrement sous 6.0.7 et 7.0.1, sur Plus et SE/30. L'émulation rapide ne remplace pas les mesures Mac Plus et SE/30.
- Pour chaque essai significatif, noter commande exacte, code de sortie, révision, machine/émulateur, système, mémoire, résultat attendu et observé. Indiquer explicitement ce qui n'a pas été exécuté.
- Un changement uniquement documentaire appelle une relecture, des liens locaux valides et un contrôle du diff ; ne pas annoncer un build applicatif.
- Préfixer les commandes shell par `rtk`, conformément à la consigne importée en tête de ce fichier.
- Faire des commits locaux ciblés lorsque la demande en cours le prévoit. Aucun ajout de remote, publication ou push sans instruction explicite.
