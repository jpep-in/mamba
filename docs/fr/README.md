# Documentation de Mamba

[English](../en/README.md)

Mamba est un client SMB2/3 natif pour le Macintosh classique. Il se présente sous la forme d'une extension System 6 qui monte un partage de fichiers SMB comme un volume du Finder, sur un Macintosh Plus ou une SE/30. Cette documentation s'adresse à deux publics : l'utilisateur, qui trouve dans le guide d'utilisation de quoi installer Mamba et monter un partage ; le développeur curieux ou le futur contributeur, qui trouve dans la documentation développeur le fonctionnement technique de Mamba et les méthodes employées pour le construire et le vérifier.

Elle est rédigée en français et en anglais. Les arborescences `docs/fr/` et `docs/en/` sont parallèles : une page porte le même chemin dans les deux langues, et chacune renvoie à sa traduction.

L'avancement du projet, jalon par jalon, est suivi séparément dans la [roadmap](roadmap.md).

## Pour les utilisateurs

### [Guide d'utilisation](user-guide.md)

Configuration requise, préparation du réseau, installation de l'extension, connexion à un partage par le Chooser, comportement du volume dans le Finder, limites connues et diagnostic des pannes.

### [Notes de version](release-notes.md)

Ce que change chaque version publiée, et où en télécharger les archives.

## Documentation développeur

Cette partie s'adresse aux développeurs curieux et aux futurs contributeurs. Elle suppose une connaissance du Macintosh classique et renvoie à Inside Macintosh.

### Fonctionnement technique

Chaque page traite un composant de Mamba. Elle présente d'abord les mécanismes du Macintosh nécessaires pour le comprendre, avec le vocabulaire d'Inside Macintosh et les références des volumes concernés. Ces rappels se limitent à ce qui explique la conception de Mamba et servent à l'illustrer. La page décrit ensuite la conception retenue, les choix effectués avec les mesures qui les justifient, puis les limites connues. Des diagrammes Mermaid accompagnent les enchaînements d'appels et les structures de données lorsqu'ils en facilitent la lecture.

| Page | Composant de Mamba | Notions du Macintosh présentées |
| --- | --- | --- |
| [Vue d'ensemble](how-it-works/overview.md) | Couches, profils de production et de diagnostic, organisation du dépôt | Place d'une extension dans le System 6 |
| [Installation](how-it-works/installation.md) | Chargement de l'INIT, réservation de mémoire, désinstallation | Séquence de démarrage, INIT, system heap, ressource `sysz` |
| [Volume et File Manager](how-it-works/file-manager.md) | Hook, drive, VCB, réponses aux appels | Parameter blocks, `ToExtFS`, drive queue, VCB, FCB, WDCB |
| [Appels asynchrones](how-it-works/asynchronous-calls.md) | Attente d'une réponse réseau sans bloquer le système | FSQueue, `FSBusy`, CmdDone, completion routines, VBL tasks |
| [Driver `.Mamba`](how-it-works/driver.md) | Connexion, statistiques, temps de traitement périodique | Device Manager, DCE, unit table, `Control`, `Status`, accRun |
| [Chooser](how-it-works/chooser.md) | Entrée « Mamba » du Chooser : serveurs enregistrés, dialogue de connexion | Fichier `RDEV`, device package `PACK` -4096, messages du Chooser |
| [Finder](how-it-works/finder.md) | Icône du volume, fichier Desktop, démontage | Fichier Desktop, Finder Info, `Eject` puis `UnmountVol` |
| [Volume SMB](how-it-works/smb-volume.md) | Session, catalogue, identifiants, lecture anticipée | Catalogue HFS, dirID, noms MacRoman |
| [Fichiers Macintosh](how-it-works/macintosh-files.md) | Data fork, resource fork, type et creator lus sur le serveur | Forks, carte des ressources, Finder Info |
| [Transport](how-it-works/transport.md) | Flux TCP asynchrone, sockets pour libsmb2 | MacTCP : driver `.IPP`, flux, parameter blocks |
| [Mémoire](how-it-works/memory.md) | Bloc de libsmb2, pile privée, libération | Blocs non relogeables, pile d'une application, mémoire temporaire |
| [Commande `smb` pour Clarice](how-it-works/clarice.md) | Prototype de module CLX qui interroge le driver `.Mamba` | `OpenDriver`, `Status`, `ioVFSID` de `PBHGetVInfo` |

### Contribution

| Page | Contenu |
| --- | --- |
| [Guide du contributeur](contributing/guide.md) | Priorités, établissement d'un résultat, emplacement des informations, conventions |
| [Construction](contributing/build.md) | Toolchain Retro68, configuration, cibles, libsmb2 et ses patches, tests sur l'hôte |
| [Banc d'essai](contributing/test-bench.md) | Snow et snow-runner, images, scripts du banc, banc réseau, lecture du trace log, pièges |
| [Publier une version](contributing/release.md) | Numéro de version, essais de publication, archives, tag et release GitHub |

### [Notes](notes/README.md)

Comptes rendus d'études, d'expériences et de mesures, classés par sujet. Chaque note porte un code, comme `FS-01` ou `SM-05`, dont les deux lettres désignent le sujet et la page de fonctionnement qui la cite. Une note peut être corrigée ou complétée ; chaque révision est consignée dans le journal qui la termine.

### Organisation des informations

Les informations sont réparties selon leur nature, et une même information n'est rédigée qu'à un seul endroit.

Une mesure ou l'observation d'un comportement est consignée dans une [note](notes/README.md), classée par sujet. La note indique la commande exacte, la révision, la machine émulée ou réelle, le système, la mémoire, le résultat attendu et le résultat observé.

Un choix de conception figure dans la page de fonctionnement du composant concerné, sous l'intitulé « Choix ». Il y est énoncé avec sa justification, la note qui contient la mesure, sa conséquence et les éléments qui conduiraient à le réexaminer.

La description du fonctionnement actuel se trouve dans la même page ; elle cite les choix et les notes sur lesquels elle s'appuie.

L'avancement est suivi dans la [roadmap](roadmap.md). Une case n'y est cochée qu'avec un lien vers la note ou la page qui établit le résultat.

Les règles de travail, destinées aux contributeurs et aux agents, sont rassemblées dans [AGENTS.md](../../AGENTS.md).

Le degré de certitude d'un résultat est toujours précisé par l'un des termes suivants : **constaté dans les sources**, **proposé**, **compilé**, **exécuté en émulation**, **validé sur matériel**.

### Autres documents

| Document | Contenu |
| --- | --- |
| [Manuels de référence](../references/manuals/README.md) | Index des manuels Apple employés, pages utiles et limites de version |
| [snow-runner](../../tools/snow-runner/README.md) | Options de l'exécutant sans fenêtre de Snow |
| [Mesures de libsmb2](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md) | Sonde de compilation et sessions sur l'hôte, retirée du dépôt (révision `4673f40`) |
| [Brief initial](https://github.com/jpep-in/mamba/blob/4673f40/Mamba_Codex_Brief.md) | Demande d'origine, retirée du dépôt (révision `4673f40`) |
