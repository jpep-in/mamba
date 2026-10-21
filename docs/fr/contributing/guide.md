# Guide du contributeur

[English](../../en/contributing/guide.md)

Ce guide résume la méthode de travail de Mamba : comment établir un résultat, où le consigner, et quelles conventions suivent le code et la documentation. Les consignes communes aux agents figurent dans [AGENTS.md](../../../AGENTS.md) ; les règles détaillées par domaine, dans `.claude/rules/`, et les procédures de rédaction et d'essai, dans `.claude/skills/`.

## Priorités

Dans l'ordre : intégrité des données et du système, compatibilité System 6, réactivité et mémoire, fonctionnalités, style moderne. Le Macintosh visé est un Plus de 4 Mo ; tout ajout se mesure à ce qu'il coûte sur cette machine.

## Établir un résultat

Un résultat porte toujours son degré de certitude :

| Terme | Sens |
| --- | --- |
| Constaté dans les sources | Lu dans un document Apple, des sources ROM ou le code d'un projet tiers |
| Proposé | Orientation à éprouver |
| Compilé | Le code se construit ; rien n'est encore exécuté |
| Exécuté en émulation | Essayé sous Snow, avec la commande et la configuration consignées |
| Validé sur matériel | Essayé sur un Macintosh réel |

Un essai significatif est consigné avec la commande exacte, son code de sortie, la révision, la machine émulée ou réelle, le système, la mémoire, le résultat attendu et le résultat observé. Ce qui n'a pas été exécuté est dit explicitement.

## Où consigner

| Information | Emplacement |
| --- | --- |
| Mesure, essai, comportement observé | Une [note](../notes/README.md), `notes/xx-nn-sujet.md`, codée par sujet et terminée par le journal de ses révisions |
| Choix de conception | La section « Choix » de la page de [fonctionnement](../README.md#fonctionnement-technique) du composant, avec un lien vers la note qui contient la mesure |
| Description du fonctionnement | La même page, mise à jour dans le même changement que le code |
| Avancement | La [roadmap](../roadmap.md) : une case n'est cochée qu'avec un lien vers sa preuve |
| Prérequis du poste | [Construction](build.md) et [banc d'essai](test-bench.md) |

Un chiffre mesuré n'apparaît que dans sa note et dans la page de fonctionnement qui l'emploie, sa page propriétaire ; les autres pages en parlent qualitativement et y renvoient, de sorte qu'une nouvelle mesure ne se reporte qu'à un endroit.

Toute page est modifiée en français et en anglais dans le même changement ; les arborescences `docs/fr/` et `docs/en/` gardent les mêmes chemins.

## Conventions

**Langues.** Le code, les identifiants, les commentaires, les scripts et les messages des programmes sont en anglais. La documentation est rédigée en français et en anglais. Les termes techniques d'Apple restent ceux d'Inside Macintosh, sans traduction : hook, parameter block, VCB, driver, system heap… Les noms des données d'essai (« temoin », « Lisez-moi », « Dossier-200 ») restent tels quels.

**Style de la documentation.** Celui d'un manuel technique : un ton neutre et précis, des phrases complètes, des intitulés qui nomment leur sujet. Les notions du Macintosh sont expliquées dans les pages de fonctionnement, dans la mesure où elles éclairent la conception de Mamba. Des diagrammes Mermaid peuvent illustrer un enchaînement d'appels.

**Code.** C simple, proche des usages de la Toolbox, exécutable sur 68000 sans FPU. Des fichiers courts à responsabilité unique, des fonctions dont le nom dit l'intention, aucune abstraction anticipée. Les champs des protocoles sont décodés explicitement, jamais par conversion d'un tampon en structure. Une opération non prise en charge rend une erreur Macintosh explicite ; aucun stub n'annonce un succès fictif.

**Composants tiers.** Un composant compilé devient un sous-module de `external/`, épinglé sur un tag ou un SHA ; ses modifications sont des patches minimaux dans `patches/<composant>/`. Les sources d'étude sont clonées à la demande dans `reference/`, hors Git, par `scripts/fetch-reference.sh`, et restent en lecture seule. Les sources ROM d'Apple se lisent sans qu'aucune ligne n'en soit reprise.

**Git.** Des commits ciblés, sur une branche de travail. Aucun mot de passe, secret de session ou hachage d'authentification dans le dépôt ni dans les journaux. Les ROM et images système restent hors Git.
