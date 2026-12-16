# Installation

[English](../../en/how-it-works/installation.md)

Cette page décrit ce que fait l'extension Mamba au démarrage du Macintosh, où elle loge son code et ses données, et comment elle se désinstalle.

## Notions du Macintosh

**Chargement des extensions.** Au démarrage, après le chargement du système, le Macintosh parcourt le System Folder et exécute chaque fichier de type `INIT`. Pour chacun, il charge la ressource de code dans le system heap, l'appelle, puis la libère, sauf si l'extension l'a détachée de son fichier par `DetachResource`. Une extension qui veut rester résidente doit donc détacher sa ressource et la garder verrouillée.

**System heap.** Le system heap est la heap zone du système, en bas de la mémoire. Il contient les structures du système, les drivers, les desk accessories et le code résident des extensions. Sous System 6, sa taille est fixée au démarrage et il ne rétrécit plus ensuite ; sur un Plus de 4 Mo, il n'a qu'environ 16 Ko de place libre une fois le système chargé ([constat](../notes/bn-01-snow-bench-and-diagnostic.md)).

**Ressource `sysz`.** Une extension peut demander que le system heap soit agrandi avant son exécution. Elle porte pour cela une ressource `sysz` d'identifiant 0, contenant un entier long : la place libre à garantir. Le chargeur d'extensions honore cette ressource depuis janvier 1987 (`Boot3.a` des sources ROM SuperMario). La place accordée est prise sur la mémoire des applications.

**Réservation en haut de mémoire.** Une autre méthode consiste à abaisser `BufPtr` pour réserver une zone au-dessus de la mémoire des applications. AppleShare procède ainsi : sur le banc, `BufPtr` passe de `$3FA700` à `$3F7E82` et le code d'AppleShare y réside ([observation](../notes/fs-01-toextfs-observation.md)).

## Conception de Mamba

Le point d'entrée de l'extension est `_start`, dans [installation.c](../../../src/extension/installation.c). Il effectue les opérations suivantes, dans cet ordre :

1. **Relocation.** La ressource de code produite par Retro68 est relogée en place (`RETRO68_RELOCATE`) ; ses variables globales sont alors adressées en absolu, sans dépendre du registre A5 d'une application.
2. **Contrôle du BSS.** Si le BSS n'a pu être alloué, Retro68 le place à l'adresse 0. L'extension le détecte et renonce à s'installer plutôt que d'écraser la mémoire basse.
3. **Résidence.** La ressource `INIT` 128 est détachée de son fichier : elle reste en mémoire après l'exécution.
4. **Mémoire du client SMB.** Le bloc de libsmb2 et la pile privée sont réservés dans le system heap (voir [Mémoire](memory.md)).
5. **Driver.** Le driver `.Mamba` est inscrit dans la unit table et ouvert (voir [Driver `.Mamba`](driver.md)).
6. **Drives.** Un drive par volume est ajouté à la drive queue, avec `dQFSID` = `'MM'` et le driver `.Mamba` pour référence.
7. **Hook.** L'adresse précédente de `ToExtFS` est conservée, puis remplacée par celle du hook de Mamba (voir [Volume et File Manager](file-manager.md)).
8. **Volume en mémoire** (profil de diagnostic seulement) : il est monté immédiatement, afin que le Finder le trouve dans la VCB queue.

Le volume SMB n'est pas monté au démarrage : MacTCP n'est pas forcément prêt, et la connexion exige un compte. Elle est demandée plus tard par une application, par un `Control` du driver.

La ressource `sysz` de [mamba_init.r](../../../src/extension/mamba_init.r) couvre le code, les données, le BSS et les réservations ; sa valeur pour chaque profil et sa répartition figurent dans la page [Mémoire](memory.md).

### Désinstallation

La désinstallation est demandée par le `Control` 128 du driver. Elle est refusée avec `fBsyErr` tant qu'un volume Mamba est monté ou qu'un appel asynchrone est en attente. Sinon, les drives sont retirés de la drive queue et le hook devient transparent : il transmet toute requête sans la servir. Ensuite, le driver refuse la connexion et la liste des partages (`Control` 129 et 130) avec `nsDrvErr` : sans drive, aucun volume ne pourrait être monté, et la session ouverte resterait sans volume pour la fermer ([DV-03](../notes/dv-03-smb-commands-against-samba.md)).

Un hook ne connaît que son prédécesseur ; aucun mécanisme du système ne retire un hook situé au milieu de la chaîne. Mamba ne rend donc l'ancienne valeur à `ToExtFS` que si `ToExtFS` le désigne encore. Si un autre hook s'est chaîné au-dessus, Mamba reste dans la chaîne, transparent. Dans les deux cas, le code et le driver restent résidents, car d'autres parties du système peuvent encore y faire référence ([essais](../notes/fs-07-uninstall-and-appleshare.md)).

## Choix

**`sysz` plutôt qu'une réservation en haut de mémoire.** La ressource `sysz` est le mécanisme documenté par le chargeur d'extensions et ne demande aucune manipulation de `BufPtr`. Elle place le bloc de libsmb2 dans le system heap, où il peut être rendu après une déconnexion. Son coût pour les applications est mesuré dans la page [Mémoire](memory.md) ([MM-03](../notes/mm-03-production-profile.md)). À réexaminer si la fragmentation du system heap empêchait de réserver de nouveau le bloc après une déconnexion.

**Réservation hors du hook.** Le hook ne doit jamais appeler le Memory Manager : une application peut passer au File Manager un handle déréférencé comme tampon, qu'un déplacement de mémoire invaliderait. Le bloc de libsmb2 et la pile privée sont donc réservés au démarrage, puis de nouveau à chaque connexion, toujours en contexte application. La place qu'ils libèrent après une déconnexion reste disponible dans le system heap pour la connexion suivante ([MM-02](../notes/mm-02-memory-on-4mb-plus.md)).

**Contrôle du BSS.** Sans ressource `sysz`, l'allocation du BSS a échoué une fois : Retro68 l'a placé à l'adresse 0, les globales ont écrasé la mémoire basse et le Macintosh s'est arrêté ([icône et driver](../notes/dv-01-volume-icon-and-driver.md)). L'extension vérifie désormais l'adresse de son BSS avant toute écriture.

## Limites

- La désinstallation vaut pour la session : le fichier reste dans le System Folder et l'extension se recharge au démarrage suivant. Aucune réinstallation à chaud n'est prévue.
- La mémoire prise par la ressource `sysz` n'est jamais rendue aux applications : sous System 6, le system heap ne rétrécit pas.
- Aucune touche ne permet encore de désactiver Mamba au démarrage.
