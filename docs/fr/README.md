# Documentation de Mamba

[English](../en/README.md)

Mamba est un client SMB2/3 natif pour le Macintosh classique : une extension System 6 qui monte un partage de fichiers moderne comme un véritable volume du Finder, sur un Mac Plus ou une SE/30. Cette arborescence explique comment s'en servir, comment il fonctionne, et comment fonctionne le Macintosh qu'il prolonge.

La documentation existe en français et en anglais, en deux arborescences parallèles : `docs/fr/` et `docs/en/` ont les mêmes chemins, et chaque page renvoie à sa traduction en tête.

> **Réorganisation en cours.** Phase 1 faite : cet index, la [roadmap](project/roadmap.md) et le [README du projet](../../README.fr.md). Les pages marquées *à venir* n'existent pas encore ; leur contenu se trouve pour l'instant dans les documents de travail listés en bas de page.

## Parcours de lecture

**Vous voulez l'essayer.** Le [README du projet](../../README.fr.md), puis le guide d'utilisation *(à venir)*. Mamba n'a pas encore d'interface d'utilisateur : la connexion passe par l'application de test.

**Vous voulez comprendre le Macintosh.** La partie « Le Macintosh » explique, à la manière des manuels Apple, les mécanismes du System 6 sur lesquels Mamba repose : mémoire, démarrage, File Manager, Device Manager, Finder, MacTCP.

**Vous voulez contribuer.** Vision → architecture → décisions → roadmap → construction et banc d'essai, puis la page technique du sujet touché.

**Vous êtes un agent.** [AGENTS.md](../../AGENTS.md) fixe les règles de chaque session. Lire ensuite la roadmap et la page du sujet, en particulier ses pièges.

## Plan

### Projet

| Page | Ce qu'elle dit |
| --- | --- |
| [Roadmap](project/roadmap.md) | Jalons M0 à M8, cases cochées avec leur preuve |
| Vision *(à venir)* | Ce qu'est Mamba, ce qu'il n'est pas, ses cibles |
| Décisions *(à venir)* | Ce qui est tranché, pourquoi, sur quelle mesure, et ce qui le rouvrirait |
| Architecture *(à venir)* | Couches, profils, mémoire, organisation du dépôt |
| Glossaire *(à venir)* | Le vocabulaire du Macintosh, de SMB et de Mamba |

### Utiliser Mamba *(à venir)*

Installation de l'extension, connexion à un partage, ce qui marche, limites connues, dépannage.

### Le Macintosh *(à venir)*

Pages pédagogiques, une par mécanisme, rédigées avec le vocabulaire d'Inside Macintosh et ses références de pages. Elles reformulent ; elles ne recopient pas les manuels.

| Page | Sujet |
| --- | --- |
| Mémoire | Heap zones, system heap, blocs relogeables et non relogeables, `sysz`, mémoire temporaire |
| Démarrage | Boot blocks, chargement des INIT, réservations, ordre d'installation |
| File Manager | Parameter blocks, VCB, FCB, WDCB, drive queue, appels asynchrones, FSQueue, CmdDone |
| Systèmes de fichiers externes | `ToExtFS`, chaînage des hooks, AppleShare comme précédent |
| Device Manager | Drivers, DCE, unit table, `Control` et `Status`, accRun, VBL tasks |
| Finder | Fichier Desktop, icônes et Finder Info, ouverture, `Eject` et démontage |
| Resource Manager et fichiers | Data fork, resource fork, carte des ressources, type et creator |
| MacTCP | Driver `.IPP`, flux TCP, parameter blocks, completion routines |

### Fonctionnement de Mamba *(à venir)*

Une page par composant : l'extension (installation, hook, driver), le volume en mémoire, le volume SMB (session, catalogue, métadonnées, lecture anticipée), le transport, la mémoire (bloc de libsmb2, pile privée, profils), l'intégration de libsmb2. Chaque page suit le même plan : rôle, fonctionnement, état, pièges, références.

### Contribuer *(à venir)*

Construction (toolchain Retro68, cibles, sous-module et patches), banc d'essai (Snow, snow-runner, banc réseau, matrice), tests sur l'hôte, conventions de code et de documentation.

### Notes

Notes datées et études, conservées pour le raisonnement qui mène à un résultat. Elles ne sont pas réécrites après coup : une note fausse est corrigée par une note plus récente.

## Où vit chaque information

Chaque fait a un seul endroit ; les autres pages y renvoient.

| Information | Endroit | Règle |
| --- | --- | --- |
| Mesure, essai, observation de comportement | Note datée, `notes/AAAA-MM-JJ-sujet.md` *(à venir)* | Commande exacte, révision, machine, système, mémoire, attendu, observé. Immuable une fois écrite. |
| Décision | Décisions *(à venir)* | Décision, pourquoi, preuve (lien vers la note), conséquence, ce qui la rouvrirait. Statut : proposé, exécuté en émulation, validé sur matériel. |
| Fonctionnement actuel | Page technique du composant | Décrit ce qui est vrai aujourd'hui ; cite la décision et la note qui le prouvent. |
| Avancement | [Roadmap](project/roadmap.md) | Une case par critère, cochée avec un lien vers la preuve. |
| Règles de travail | [AGENTS.md](../../AGENTS.md) | Consignes, sans état du projet. |

Le chemin d'un résultat est donc : expérience → note datée → décision (si elle tranche quelque chose) → page technique mise à jour → case de la roadmap cochée.

Statuts utilisés partout : **constaté dans les sources**, **proposé**, **compilé**, **exécuté en émulation**, **validé sur matériel**.

## Documents de travail en cours de migration

Ils restent la source jusqu'à la phase qui les répartit.

| Document | Contenu | Destination |
| --- | --- | --- |
| [REPRISE.md](../REPRISE.md) | État, boucle de test, prérequis du poste, pièges | Architecture, contribuer, pièges des pages techniques |
| [ROADMAP.md](../ROADMAP.md) | Étude initiale des pistes, sources, hypothèses | Vision, décisions, notes |
| [Interface externe System 6](../notes/interface-externe-system6.md) | Expériences M0 à M2 | Notes datées, File Manager, extension |
| [MacTCP sous Snow](../notes/mactcp-snow.md) | Installation réseau du banc, transport | Notes datées, MacTCP, contribuer |
| [libsmb2 sur MacTCP](../notes/libsmb2-mactcp.md) | Première session SMB | Notes datées, intégration de libsmb2 |
| [Conception M5](../notes/m5-conception.md) | Client résident, expériences E1 à E9 | Décisions, notes datées, volume SMB, mémoire |
| [Manuels de référence](../references/manuals/README.md) | Index des manuels Apple | Références |
| [Brief initial](../../Mamba_Codex_Brief.md) | Demande d'origine | Conservé tel quel |
