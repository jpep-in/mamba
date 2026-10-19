# Mémoire

[English](../../en/how-it-works/memory.md)

Le code résident de Mamba vit dans le system heap d'un Macintosh qui n'a souvent que 4 Mo de mémoire. Il doit allouer sans jamais déplacer la mémoire pendant une requête, faire tourner libsmb2 sur une pile assez grande, et rendre ce qu'il peut après une déconnexion. Cette page décrit les règles du Memory Manager qui s'appliquent, puis l'organisation retenue.

## Notions du Macintosh

**Heap zones.** Le Memory Manager gère la mémoire en zones. La heap zone de l'application occupe l'essentiel de la mémoire et est réinitialisée à chaque lancement d'application. Le system heap, en bas de la mémoire, contient ce qui doit survivre aux applications : structures du système, drivers, code résident des extensions.

**Blocs relogeables et non relogeables.** Un bloc relogeable est désigné par un handle ; le Memory Manager peut le déplacer pour compacter la zone. Un bloc non relogeable, alloué par `NewPtr` ou `NewPtrSys`, ne bouge jamais. Toute allocation peut déclencher un compactage, donc déplacer les blocs relogeables d'une zone.

**Interdits.** Le Memory Manager ne doit pas être appelé au niveau d'interruption. Il ne doit pas non plus l'être pendant un appel du File Manager : une application peut passer en tampon un handle déréférencé, dont l'adresse deviendrait fausse si la mémoire bougeait.

**Pile.** La pile de l'application est en haut de la mémoire et descend vers la heap zone de l'application. À chaque interruption verticale, le Vertical Retrace Manager compare le pointeur de pile à la limite de la heap zone, gardée dans `StkLowPt`, et arrête le système (« stack collision with heap ») si la pile est passée dessous.

**Mémoire temporaire.** La mémoire temporaire permet d'emprunter, pour un temps, de la mémoire libre hors de la heap zone de l'application (Inside Macintosh: Memory, « Temporary Memory »). Sous System 6, c'est un service de MultiFinder : elle n'est pas disponible pour une extension qui doit fonctionner sans MultiFinder.

## Conception de Mamba

**Bloc de libsmb2.** libsmb2 alloue beaucoup : plusieurs centaines d'allocations par session. Mamba réserve au démarrage un bloc non relogeable dans le system heap, puis le sous-alloue lui-même par [block_allocator.c](../../../src/memory/block_allocator.c) : premier ajustement, fusion des blocs libres voisins, alignement sur 4 octets. [malloc_redirect.c](../../../src/memory/malloc_redirect.c) redirige vers ce bloc `malloc`, `free`, `realloc`, `calloc` et leurs variantes réentrantes de newlib. Dans l'extension, sans bloc, `malloc` rend NULL et n'appelle jamais le Memory Manager.

**Pile privée.** Le hook s'exécute sur la pile du File Manager, trop petite pour libsmb2, dont certains cadres dépassent 2 Ko. Mamba réserve une pile privée dans le system heap et y bascule pour chaque requête SMB et pour la connexion. Cette pile se trouve sous la heap zone de l'application, ce que le contrôle du Vertical Retrace Manager prendrait pour une collision. Comme le SCSI Manager 4.3 d'Apple, Mamba sauvegarde `StkLowPt`, le met à zéro pendant le travail sur la pile privée, puis le restaure. La pile est remplie d'un motif au départ, ce qui permet de mesurer la profondeur réellement atteinte.

**Libération.** Le démontage vide le bloc ; le bloc et la pile sont ensuite rendus au system heap par l'`accRun` du driver, en contexte application (voir [Driver `.Mamba`](driver.md)). Une nouvelle connexion les réserve de nouveau, avant d'ouvrir la session.

**Répartition.** La ressource `sysz` de chaque profil couvre :

| Élément | Production (`Mamba`) | Diagnostic (`MambaTrace`) |
| --- | ---: | ---: |
| Code et données | 172 Ko | 188 Ko |
| BSS, dont la table des nœuds et le trace log | 55 Ko | 76 Ko |
| Trace log | 32 entrées | 400 entrées |
| Allocation blocks du volume en mémoire | — | 64 Ko |
| Bloc de libsmb2 | 112 Ko | 128 Ko |
| Pile privée | 12 Ko | 32 Ko |
| Place gardée pour la première ouverture de MacTCP | 24 Ko | 24 Ko |
| Ressource `sysz` | 384 Ko | 536 Ko |

## Choix

**Un bloc sous-alloué plutôt que le Memory Manager.** C'est la seule manière d'allouer pendant un appel du File Manager sans déplacer la mémoire. Une session complète tient dans le bloc : 136 allocations, 136 libérations, aucun échec ([MM-01](../notes/mm-01-libsmb2-block.md)).

**Tailles fixées sur les mesures.** Avec l'extension AAPL, le pic du bloc est de 73 Ko ; sans elle, de 98 Ko. La pile privée atteint 2,3 Ko. Le profil de production retient 112 Ko et 12 Ko, ce qui laisse une marge dans les deux cas ([MM-03](../notes/mm-03-production-profile.md)). À réexaminer après les essais sur d'autres serveurs, dont les listages peuvent être plus gros.

**Coût pour les applications.** Sur un Plus de 4 Mo avec MacTCP, le profil de production prend environ 388 Ko aux applications, contre 529 Ko pour le profil de diagnostic ([MM-02](../notes/mm-02-memory-on-4mb-plus.md), [MM-03](../notes/mm-03-production-profile.md), mesure actuelle dans [CH-02](../notes/ch-02-chooser-connection.md)).

**Place gardée pour MacTCP.** À sa première ouverture, MacTCP prend environ 18 Ko de system heap sur la SE/30, 2 Ko sur le Plus. Ouvert depuis le Chooser, après que le Finder a employé une partie de la place libre, il échouait faute de mémoire. L'extension réserve donc 24 Ko au démarrage et les rend juste avant d'ouvrir MacTCP, avec le system heap comme zone courante ([CH-02](../notes/ch-02-chooser-connection.md)). À réexaminer si MacTCP est ouvert par une autre application avant la première connexion : la place gardée n'est alors rendue qu'à la connexion suivante.

**Pas de mémoire temporaire.** Sous System 6, elle dépend de MultiFinder, alors que Mamba doit fonctionner sans. À réexaminer pour un profil System 7, où elle fait partie du système.

## Limites

- La place rendue au system heap après une déconnexion, environ 125 Ko pour le profil de production, ne revient pas aux applications : sous System 6, le system heap ne rétrécit pas.
- Après une reconnexion, il reste environ 2 Ko de moins qu'au démarrage, sans explication établie ; à surveiller sur plusieurs cycles.
- Les tailles ont été mesurées contre un seul serveur, Samba ; elles devront être confirmées sur matériel et sur d'autres serveurs.


## Notes

- [MM-01 · Bloc de libsmb2](../notes/mm-01-libsmb2-block.md)
- [MM-02 · Mémoire sur un Plus de 4 Mo](../notes/mm-02-memory-on-4mb-plus.md)
- [MM-03 · Profil de production](../notes/mm-03-production-profile.md)
- [SM-02 · Client SMB résident](../notes/sm-02-resident-client.md)
