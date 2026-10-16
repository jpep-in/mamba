# Mamba — SMB for Classic Macintosh

> **Brief de démarrage à transmettre à Codex**  
> Projet : client SMB2/3 natif pour Macintosh 68k, intégré à System 6 et au Finder.  
> Nom : **Mamba** 🐍 — le serpent évoque un câble réseau qui se faufile entre les machines.

## Mission

Créer un **nouveau dépôt Git local** à l'emplacement :

```text
/Users/john/git-repositories/mamba
```

L'objectif à long terme est de permettre à un Macintosh classique d'accéder directement aux partages SMB de macOS, Windows ou d'un NAS, idéalement comme à un volume AppleShare monté dans le Finder, **sans passerelle de traduction de protocole**. Le système Apple reste en place : Mamba est une extension et non un nouvel OS.

**Commencer par inspecter intégralement la chaîne de développement** du projet existant :

```text
/Users/john/git-repositories/shufflepuck-cybercafe
```

Réemployer les méthodes éprouvées : **Retro68, CMake, scripts de build, packaging de ressources Macintosh, déploiement et tests sur émulateurs et Mac réels**, ainsi que les conventions de projet pertinentes. Ne pas recopier la logique du jeu ni modifier le dépôt Shufflepuck Cyber.

## Contraintes et cibles

| Sujet | Exigence |
|---|---|
| Machines initiales | Macintosh Plus (68000 à 8 MHz), Macintosh SE/30 (68030) |
| Système minimal | **System 6.0.7** |
| Compatibilité souhaitée | System 7 ultérieurement, sans compromettre System 6 |
| Langage initial | C (assembleur 68k ciblé si nécessaire) |
| Toolchain | Retro68 + CMake, cohérente avec Shufflepuck Cyber |
| Réseau | MacTCP ; MacIP sur LocalTalk si nécessaire |
| SMB | libsmb2, à évaluer et porter, sans réimplémentation prématurée du protocole |
| Montage Finder | Système de fichiers externe compatible **System 6**, à valider expérimentalement |
| Interface utilisateur | Module du **Sélecteur** dans une phase ultérieure |
| Performance | Faible empreinte mémoire, interface réactive, aucun traitement périodique inutile |
| Dépôt distant | **Ne pas publier ni pousser sur GitHub sans instruction explicite** |

Le LC475 pourra être une cible ultérieure sous System 7 : il n'exécute pas System 6 nativement.

## Travail immédiat demandé à Codex

1. **Auditer Shufflepuck Cyber** : identifier la configuration Retro68, les conventions de compilation, la génération des applications et ressources, les scripts de packaging, les instructions de lancement dans Mini vMac, et les méthodes de test sur machines réelles. Résumer les éléments repris et ceux qui ne le sont pas.
2. **Initialiser `mamba/` avec Git** sans écraser de contenu préexistant. Si le chemin existe déjà, l'inspecter avant toute modification.
3. Créer un squelette minimal de projet : `README.md`, `.gitignore`, `CMakeLists.txt`, `src/`, `resources/`, `docs/`, `scripts/`, `tests/` selon les besoins réellement identifiés. Éviter les fichiers décoratifs ou les abstractions inutiles.
4. Fournir une **application de diagnostic Macintosh 68k minimale**, compilable avec les mêmes outils que Shufflepuck Cyber ; ne pas prétendre disposer déjà d'un pilote ou d'un volume montable.
5. Créer **`docs/ROADMAP.md`**, reprenant les jalons ci-dessous, les hypothèses à vérifier, les critères d'acceptation et les principaux risques.
6. Vérifier les interfaces historiques : en particulier **`ToExtFS` et le File Manager sous System 6**, création/enregistrement du volume, VCB/FCB, redirection des opérations et coexistence avec AppleShare. **Ne pas assimiler** le mécanisme System 6 au File System Manager 1.2 utilisé par Basilisk II.
7. Tester les commandes de configuration et de compilation disponibles, documenter exactement les commandes exécutées et leurs résultats. Ne jamais annoncer « compilé » ou « testé » sans exécution réelle.
8. Faire un premier **commit Git local** descriptif si le projet minimal est cohérent. Aucun remote ou push automatique.

## Roadmap proposée

### M0 — Infrastructure et étude de faisabilité

- [ ] Examiner la structure de Shufflepuck Cyber et réutiliser la toolchain Retro68 existante.
- [ ] Créer et initialiser le dépôt Mamba.
- [ ] Compiler une application Macintosh native de diagnostic sous System 6.
- [ ] Documenter la construction, le packaging et les essais sous Mini vMac et sur Mac réel.
- [ ] Étudier précisément les mécanismes de systèmes de fichiers externes disponibles sous System 6.

**Validation :** compilation reproductible, application démarrant dans l'environnement de test prévu, et note technique sur l'interface de montage retenue. Si un test n'a pas été exécuté, le signaler explicitement.

### M1 — VirtualFS : volume en mémoire

- [ ] Implémenter une preuve de concept de système de fichiers externe **sans réseau**.
- [ ] Faire apparaître un volume `Mamba` dans le Finder, contenant au moins un fichier factice.
- [ ] Tester son énumération et la lecture du fichier depuis une application Macintosh classique.
- [ ] Examiner les cas de démontage, d'erreurs et la coexistence avec AppleShare.

**Validation :** un volume réellement monté et lisible sous **System 6.0.7**, et non une simple fenêtre qui imite un disque.

### M2 — Stabilisation du File Manager

- [ ] Tester les opérations pertinentes : ouverture, fermeture, lecture, catalogue, métadonnées, navigation dans les dossiers.
- [ ] Clarifier la gestion des références de volumes/fichiers, des structures système et des erreurs.
- [ ] Mesurer mémoire résidente, coût d'une lecture et réactivité du Finder.

**Validation :** lecture d'un document depuis une application tierce sans altérer les volumes locaux.

### M3 — Transport MacTCP

- [ ] Mettre en place une couche de transport indépendante du gestionnaire de fichiers.
- [ ] Réaliser une connexion TCP à une adresse/port choisi, puis échanger des données simples.
- [ ] Tester les échecs de connexion, déconnexions, délais et opérations asynchrones.
- [ ] Envisager les contraintes LocalTalk via une passerelle **MacIP**, en distinguant transport IP et passerelle SMB.

**Validation :** connexion TCP reproductible sur le SE/30, et si possible le Mac Plus, sans gel prolongé du système.

### M4 — Intégration de libsmb2

- [ ] Examiner les dépendances, interfaces et licences de libsmb2 ainsi que le port Amiga 68k `smb2fs`.
- [ ] Définir un adaptateur entre l'interface réseau de libsmb2 et MacTCP (pas d'API BSD `socket()` supposée).
- [ ] Tester une négociation SMB2/3, l'authentification et l'énumération de partages.
- [ ] Mesurer taille du binaire, mémoire, CPU et latence sur 68000/68030.

**Validation :** application de test capable de lister ou lire un fichier partagé sur un serveur contemporain. Vérifier les exigences réelles de signature/authentification ; ne pas dépendre de SMB1.

### M5 — SMBFS en lecture seule

- [ ] Brancher les opérations de File Manager sur le client SMB.
- [ ] Monter un partage SMB distant en tant que volume Finder.
- [ ] Gérer l'indisponibilité réseau, les erreurs et le démontage.
- [ ] Tester des fichiers et dossiers depuis plusieurs applications classiques.

**Validation :** ouverture effective d'un document sur un volume SMB dans le Finder de System 6.

### M6 — Écriture et métadonnées Macintosh

- [ ] Implémenter création, modification, suppression et renommage avec gestion des erreurs.
- [ ] Préserver **data fork**, **resource fork**, type/creator, Finder Info et dates autant que possible.
- [ ] Choisir, documenter et tester la représentation des métadonnées côté serveur SMB (AppleDouble, flux nommés, compatibilité Samba/macOS).
- [ ] Gérer les limites de noms HFS, encodages et conflits de nommage.

**Validation :** aller-retour d'un document Macintosh contenant ressources et métadonnées, sans corruption.

### M7 — Intégration au Sélecteur et découverte

- [ ] Développer un module du Sélecteur pour la connexion et la sélection des partages.
- [ ] Prévoir d'abord la saisie manuelle d'un nom d'hôte ou d'une adresse IP.
- [ ] Étudier ensuite Bonjour/DNS-SD (`_smb._tcp`), découverte Windows/NAS et contraintes de multicast sous MacTCP.
- [ ] Ajouter une interface minimale de montage/démontage et des erreurs compréhensibles.

**Validation :** monter un partage via le Sélecteur, sans outil de développement, comme pour un volume AppleShare.

### M8 — Optimisation et compatibilité

- [ ] Profilage sur SE/30 et **Mac Plus 8 MHz**.
- [ ] Limiter RAM résidente, allocations, copies et traitements à vide.
- [ ] Vérifier que les accès réseau lents ne bloquent pas inutilement Finder et applications.
- [ ] Tester System 7 et documenter les divergences de File Manager.
- [ ] Préparer une installation et une désinstallation reproductibles.

**Validation :** usage stable sur machines réelles, avec mesures publiées de consommation mémoire et de latence. La fluidité du System doit rester une priorité.

## Points d'architecture à ne pas présupposer

- **`ToExtFS` :** la documentation historique signale un mécanisme d'extension du File Manager, mais sa mise en œuvre sous System 6 doit être établie dans le code et les tests. Ne pas conclure trop tôt qu'un hook suffit à enregistrer et monter correctement un volume.
- **Basilisk II :** `extfs.cpp` est une bonne référence conceptuelle, mais utilise des mécanismes propres à l'émulateur et des interfaces système plus récentes ; ce code n'est pas un pilote natif réutilisable tel quel.
- **AppleShare :** préserver la compatibilité, éviter de remplacer brutalement des hooks partagés ; étudier le chaînage et les conventions système.
- **MacTCP :** son API n'est pas POSIX. Planifier une abstraction asynchrone explicite et gérer soigneusement la réentrance, les callbacks, les interruptions et les timeouts.
- **SMB2/3 :** signature, authentification et éventuellement chiffrement peuvent consommer beaucoup de CPU sur 68000. Mesurer ; ne pas affaiblir la configuration de sécurité d'un ordinateur moderne comme solution par défaut.
- **Licences :** vérifier en amont les licences et conditions de redistribution des composants repris, en particulier libsmb2 et le code d'autres projets ; ne pas importer automatiquement des sources tierces.
- **Fichiers Macintosh :** les deux forks, les métadonnées Finder et le MacRoman sont indispensables à une expérience réellement native.

## Références à consulter

- [Inside Macintosh — collections historiques](https://vintageapple.org/inside_o/)
- [Inside Macintosh: Files (1992)](https://vintageapple.org/inside_r/pdf/Files_1992.pdf)
- [Basilisk II — implémentation ExtFS](https://github.com/cebix/macemu/blob/master/BasiliskII/src/extfs.cpp)
- [libsmb2](https://github.com/sahlberg/libsmb2)
- [smb2fs pour AmigaOS](https://github.com/salass00/smb2fs)
- [MacTCP Cookbook (MacTech)](https://preserve.mactech.com/articles/develop/issue_06/p46-69_Falkenburg_text_.html)

Ces liens sont des **pistes d'étude**, pas des garanties de compatibilité System 6 ni des autorisations de recopier des sources.

## Livrables de la première intervention Codex

- Nouveau dépôt local `/Users/john/git-repositories/mamba`.
- `README.md` présentant Mamba, ses objectifs, les cibles et l'état du développement.
- `docs/ROADMAP.md` avec cette planification adaptée aux constats techniques.
- Squelette Retro68/CMake et application de test minimale, si réalisable dans l'environnement.
- Résumé des éléments réutilisés de Shufflepuck Cyber.
- Commandes de build/test et **résultats réels**.
- État Git final : fichiers créés, commit local et absence de push.

**Ordre de priorité :** fiabiliser M0, puis vérifier la faisabilité du volume virtuel M1 **avant** de commencer le portage SMB.
