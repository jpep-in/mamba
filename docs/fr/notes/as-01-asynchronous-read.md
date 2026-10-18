# AS-01 · Lecture asynchrone et CmdDone différé

[English](../../en/notes/as-01-asynchronous-read.md)

Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, image « 6.0.8 » (`SysEnvirons` : `$0607`). Avec et sans AppleShare. Statut : exécuté en émulation.

**Sources** (lecture seule, sans reprise de code) : `OS/HFS/FileMgrHooks.a` de SuperMario, figure 1 du commentaire d'`ExtFSHookPatch`, et la suite de CmdDone en ROM du Plus (`$402A26`, désassemblée sous Snow).

- Le hook est appelé par `jsr` depuis CmdDone : **le sommet de pile est l'adresse de `CmdDone`**, sous lequel se trouve le contexte de l'appelant. Pour un appel `Async`, `ioResult` vaut déjà 1.
- Pour un appel async, AppleShare dépile cette adresse et la garde, puis rend la main par `rts`, ce qui ramène directement à l'**async context** (le dispatcher rend `noErr` à l'application, la requête restant en cours). Plus tard, la réponse réseau arrivée, il place le résultat dans `D0` et **saute** à l'adresse gardée.
- La suite `$402A26` n'utilise que `D0` : elle libère `FSBusy` (`$360`), retire la tête de `FSQHead` (`$362`), poste `ioResult`, appelle `ioCompletion` (A0 = bloc) puis lance la requête suivante et se termine par `rts`. Le saut doit donc se faire depuis un contexte qui accepte ce `rts` : MambaTrace le fait par `jsr` depuis une VBL task.
- AppleShare sort en plus le parameter block de la tête de la FSQueue et efface `FSBusy`, pour que le File Manager serve d'autres appels pendant l'attente. Plus tard, « after kindly making sure that the File System isn't busy », il saute à l'adresse gardée (`FileMgrHooks.a`, « Reentrancy »). Comme la suite `$402A26` retire `FSQHead`, le parameter block doit alors être revenu en tête de file.
- Dispatch de la ROM du Plus (`$402912`–`$402958`, désassemblé) : `FSBusy` est le mot de flags de l'en-tête de la FSQueue (`$360`, tête `$362`, queue `$366`). `FSQueue` y ajoute la requête par `Enqueue`, pose le bit 0 de `FSBusy` s'il était libre, puis appelle `ioCmdAddr` de `FSQHead` par `jsr`, avec A6 = pile HFS. La routine finit par CmdDone, qui rend la main par `rts` au dispatch.
- Vertical Retrace Manager (`OS/VerticalRetraceMgr.a`, `RunVBLs`) : `vblCount` est décrémenté à chaque tick ; à 0, la tâche est appelée, puis **sortie de la VBL queue** si elle a laissé `vblCount` à 0. Une tâche installée avec `vblCount` = 0 n'est donc pas dormante : son compteur passe à `$FFFF`. Avec `vblPhase` = 0, la version de 1994 garde `vblCount` tel quel (correctif `<C204>`). La ROM du Plus recalcule le compteur initial selon la phase : 45 et 56 ticks constatés pour 30 demandés.

**Mise en œuvre** :
- **Mise en attente.** Pour un `Read` dont `ioTrap` porte le bit `Async` (`$0400`), MambaTrace copie les données tout de suite, garde le résultat et rend 2 au code d'assemblage du hook. Celui-ci met 0 dans le `D0` sauvé, restaure les registres, dépile l'adresse de CmdDone dans `mamba_cmddone` et fait `rts`.
- **Libération du File Manager.** Juste avant, interruptions masquées, si le parameter block est seul dans la FSQueue, MambaTrace le sort de la file et met `FSBusy` à 0. Sinon, il garde le File Manager occupé : personne ne lancerait les requêtes suivantes avant le prochain appel.
- **Réveil unique.** Une VBL task est installée pour ce seul réveil (`VInstall`, puis `vblCount` reposé à 30 interruptions masquées) ; le système la retire ensuite.
- **File Manager libre au réveil.** MambaTrace remet le parameter block en tête, pose `FSBusy`, puis appelle l'adresse gardée par `jsr` avec `D0` = résultat.
- **File Manager occupé au réveil.** MambaTrace ajoute le parameter block en queue de FSQueue, avec `ioCmdAddr` = `mamba_cmd_stub`. Le File Manager le dispatche à son tour, sans réveil périodique, et le stub saute à l'adresse gardée.
- **Un seul appel différé à la fois** : un autre appel async arrivant pendant l'attente est servi aussitôt.
- La completion routine de l'application s'exécute au niveau d'interruption VBL, ou dans le dispatch du File Manager, comme toute fin d'E/S asynchrone.

**Constaté le 16 octobre 2026** (Snow, Plus, image « 6.0.8 », MambaTest, avec et sans AppleShare) :
- `PBReadAsync` de 100 octets rend `noErr` avec `ioResult` = 1.
- Pendant l'attente, `PBHGetVInfoSync` et `PBGetCatInfoSync` sur le startup volume aboutissent en 2 à 3 ticks, la lecture Mamba restant à 1. Un `GetEOF` synchrone et un second `PBReadAsync` sur Mamba sont servis aussitôt.
- L'attente est ensuite occupée par des appels locaux continus (48 à 72) : le réveil tombe pendant l'un d'eux, le parameter block passe par la FSQueue, et la lecture se termine après **32 ticks**, completion routine appelée une fois, données justes.
- Une seconde lecture async, attente au repos, prend le chemin direct : **30 à 31 ticks**.
- Compteurs du journal : 2 CmdDone différés, 2 parameter blocks sortis de la file, 1 remis en FSQueue. **36 contrôles** au total.
- Avant le correctif de la VBL task, la seconde lecture ne se terminait jamais ; avant le passage par la FSQueue, le réveil reporté de tick en tick avait atteint 155 ticks avec AppleShare.

Limites :
- seul `Read` est différé, avec des données déjà copiées : le client réseau remplira le tampon au réveil ;
- aucune annulation ni délai maximal ;
- le repli « File Manager gardé occupé », quand d'autres requêtes attendent derrière, n'est pas provoqué par le banc ;
- le passage par la FSQueue n'est éprouvé que par simulation de `FSBusy` ([essai déterministe](as-02-deterministic-async-test.md)) ; une charge réelle qui le garantisse demanderait un driver de disque asynchrone ;
- aucun essai avec le Finder pendant une attente, ni sous System 6.0.7.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code AS-01 ; liens et noms de fichiers mis à jour. |
