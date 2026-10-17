# Documentation de Mamba

[English](../en/README.md)

Mamba est un client SMB2/3 natif pour le Macintosh classique. Il se présente sous la forme d'une extension System 6 qui monte un partage de fichiers SMB comme un volume du Finder, sur un Macintosh Plus ou une SE/30. Cette documentation décrit son utilisation, son fonctionnement et les méthodes employées pour le construire et le vérifier.

Elle est rédigée en français et en anglais. Les arborescences `docs/fr/` et `docs/en/` sont parallèles : une page porte le même chemin dans les deux langues, et chacune renvoie à sa traduction.

L'avancement du projet, jalon par jalon, est suivi séparément dans la [roadmap](roadmap.md).

> **Réorganisation en cours.** Seuls cet index et la roadmap ont été rédigés. Les pages signalées *à venir* n'existent pas encore ; leur contenu figure dans les documents de travail recensés en fin de page.

## Utilisation *(à venir)*

Installation de l'extension, connexion à un partage, comportement du volume dans le Finder, limites connues et diagnostic des pannes. Mamba ne dispose pas encore d'interface d'utilisateur : la connexion est établie par l'application de test MambaTest.

## Fonctionnement de Mamba *(à venir)*

Chaque page traite un composant de Mamba. Elle présente d'abord les mécanismes du Macintosh nécessaires pour le comprendre, avec le vocabulaire d'Inside Macintosh et les références des volumes concernés. Ces rappels se limitent à ce qui explique la conception de Mamba et servent à l'illustrer. La page décrit ensuite la conception retenue, les choix effectués avec les mesures qui les justifient, puis les limites connues. Des diagrammes Mermaid accompagnent les enchaînements d'appels et les structures de données lorsqu'ils en facilitent la lecture.

| Page | Composant de Mamba | Notions du Macintosh présentées |
| --- | --- | --- |
| Vue d'ensemble | Couches, profils de production et de diagnostic, organisation du dépôt | Place d'une extension dans le System 6 |
| Installation | Chargement de l'INIT, réservation de mémoire, désinstallation | Séquence de démarrage, INIT, system heap, ressource `sysz` |
| Volume et File Manager | Hook, drive, VCB, réponses aux appels | Parameter blocks, `ToExtFS`, drive queue, VCB, FCB, WDCB |
| Appels asynchrones | Attente d'une réponse réseau sans bloquer le système | FSQueue, `FSBusy`, CmdDone, completion routines, VBL tasks |
| Driver `.Mamba` | Connexion, statistiques, temps de traitement périodique | Device Manager, DCE, unit table, `Control`, `Status`, accRun |
| Finder | Icône du volume, fichier Desktop, démontage | Fichier Desktop, Finder Info, `Eject` puis `UnmountVol` |
| Volume SMB | Session, catalogue, identifiants, lecture anticipée | Catalogue HFS, dirID, noms MacRoman |
| Fichiers Macintosh | Data fork, resource fork, type et creator lus sur le serveur | Forks, carte des ressources, Finder Info |
| Transport | Flux TCP asynchrone, sockets pour libsmb2 | MacTCP : driver `.IPP`, flux, parameter blocks |
| Mémoire | Bloc de libsmb2, pile privée, libération | Blocs non relogeables, pile d'une application, mémoire temporaire |

## Contribution *(à venir)*

Construction (toolchain Retro68, cibles, sous-module libsmb2 et patches), banc d'essai sous Snow (snow-runner, banc réseau, matrice des systèmes), tests sur l'hôte, conventions de code et de documentation.

## Notes datées *(à venir)*

Comptes rendus d'expériences et de mesures, classés par date. Une note n'est pas modifiée après sa rédaction ; un résultat qui la contredit fait l'objet d'une note ultérieure qui y renvoie.

## Organisation des informations

Les informations sont réparties selon leur nature, et une même information n'est rédigée qu'à un seul endroit.

Une mesure ou l'observation d'un comportement est consignée dans une note datée. La note indique la commande exacte, la révision, la machine émulée ou réelle, le système, la mémoire, le résultat attendu et le résultat observé.

Un choix de conception figure dans la page de fonctionnement du composant concerné, sous l'intitulé « Choix ». Il y est énoncé avec sa justification, la note qui contient la mesure, sa conséquence et les éléments qui conduiraient à le réexaminer.

La description du fonctionnement actuel se trouve dans la même page ; elle cite les choix et les notes sur lesquels elle s'appuie.

L'avancement est suivi dans la [roadmap](roadmap.md). Une case n'y est cochée qu'avec un lien vers la note ou la page qui établit le résultat.

Les règles de travail, destinées aux contributeurs et aux agents, sont rassemblées dans [AGENTS.md](../../AGENTS.md).

Le degré de certitude d'un résultat est toujours précisé par l'un des termes suivants : **constaté dans les sources**, **proposé**, **compilé**, **exécuté en émulation**, **validé sur matériel**.

## Documents de travail en cours de migration

Ces documents restent la référence jusqu'à leur répartition dans la nouvelle organisation.

| Document | Contenu | Destination |
| --- | --- | --- |
| [REPRISE.md](../REPRISE.md) | État, boucle de test, prérequis du poste, pièges | Contribution, limites des pages de fonctionnement |
| [ROADMAP.md](../ROADMAP.md) | Étude initiale des pistes, sources, hypothèses, constats par jalon | Notes datées, choix des pages de fonctionnement |
| [Interface externe System 6](../notes/interface-externe-system6.md) | Expériences M0 à M2 | Notes datées ; installation, volume, appels asynchrones, Finder |
| [MacTCP sous Snow](../notes/mactcp-snow.md) | Installation réseau du banc, transport | Notes datées ; transport, contribution |
| [libsmb2 sur MacTCP](../notes/libsmb2-mactcp.md) | Première session SMB | Notes datées ; transport, volume SMB |
| [Conception M5](../notes/m5-conception.md) | Client résident, expériences E1 à E9 | Notes datées ; volume SMB, mémoire |
| [Manuels de référence](../references/manuals/README.md) | Index des manuels Apple | Références des pages de fonctionnement |
| [Brief initial](../../Mamba_Codex_Brief.md) | Demande d'origine | Conservé tel quel |
