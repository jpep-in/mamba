# Appels asynchrones

[English](../../en/how-it-works/asynchronous-calls.md)

Un système de fichiers réseau attend des réponses qui peuvent prendre longtemps. Cette page explique comment le File Manager termine un appel asynchrone, comment AppleShare fait patienter une requête sans bloquer le système, et ce que Mamba en reprend.

## Notions du Macintosh

**Appel synchrone et appel asynchrone.** Une application peut appeler le File Manager de deux façons. En mode synchrone (`PBReadSync`), le trap ne rend la main qu'une fois la requête terminée. En mode asynchrone (`PBReadAsync`, bit `$0400` de `ioTrap`), le trap rend la main aussitôt, `ioResult` valant 1 tant que la requête est en cours. À la fin, le File Manager poste le résultat dans `ioResult` et appelle la completion routine dont l'adresse figure dans `ioCompletion`, avec A0 sur le parameter block. Cette routine s'exécute souvent au niveau d'interruption.

**`CmdDone` et `FSBusy`.** La fin d'une requête passe toujours par `CmdDone`. Sur la ROM du Plus, la suite de `CmdDone` (`$402A26`) libère `FSBusy`, retire la tête de la FSQueue, poste `ioResult`, appelle la completion routine, lance la requête suivante et se termine par `rts`. Le hook d'un système de fichiers externe est appelé par `jsr` depuis `CmdDone` : au sommet de sa pile se trouve l'adresse de la suite de `CmdDone`.

**La méthode d'AppleShare.** Pour un appel asynchrone, AppleShare n'attend pas la réponse du serveur dans le hook. Il retire l'adresse de `CmdDone` de la pile et la conserve, puis rend la main par `rts` : le dispatcher rend `noErr` à l'application, la requête restant en cours. AppleShare sort aussi le parameter block de la FSQueue et efface `FSBusy`, si bien que le File Manager peut servir les autres volumes pendant l'attente. La réponse arrivée, il remet le parameter block en tête de file et saute à l'adresse conservée, avec le résultat dans D0. Ce mécanisme est décrit par le commentaire d'`ExtFSHookPatch` dans `FileMgrHooks.a` (sources ROM SuperMario).

**Tâche VBL.** Le Vertical Retrace Manager appelle, à chaque interruption de balayage (60 fois par seconde), les tâches inscrites dans la VBL queue. Chaque tâche porte un compteur, `vblCount`, décrémenté à chaque tick ; à zéro, la tâche est appelée, puis retirée de la file si elle laisse son compteur à zéro. Une tâche VBL permet donc de réveiller un traitement après un délai, au niveau d'interruption.

## Conception de Mamba

Mamba reprend la méthode d'AppleShare dans [deferred_completion.c](../../../src/extension/deferred_completion.c), pour le volume en mémoire du profil de diagnostic. La lecture est servie immédiatement, mais sa fin est différée de 30 ticks, afin d'éprouver le mécanisme indépendamment du réseau.

```mermaid
sequenceDiagram
    participant App as Application
    participant FM as File Manager
    participant Hook as Hook de Mamba
    participant VBL as Tâche VBL
    App->>FM: PBReadAsync
    FM->>Hook: CmdDone appelle ToExtFS
    Hook->>Hook: données copiées, résultat conservé
    Hook->>FM: parameter block sorti de la FSQueue, FSBusy = 0
    Hook-->>App: rts vers le contexte asynchrone, ioResult = 1
    Note over App,FM: le File Manager sert les autres volumes
    VBL->>VBL: 30 ticks plus tard
    alt File Manager libre
        VBL->>FM: parameter block remis en tête, FSBusy = 1
        VBL->>FM: jsr vers la suite de CmdDone, D0 = résultat
    else File Manager occupé
        VBL->>FM: parameter block ajouté en queue de FSQueue
        FM->>FM: le dispatch l'exécute à son tour (ioCmdAddr = stub de Mamba)
        FM->>FM: le stub saute à la suite de CmdDone
    end
    FM-->>App: ioResult posté, completion routine appelée
```

Le déroulement est le suivant :

1. **Mise en attente.** Le hook rend 2 à son entrée assembleur. Celle-ci met 0 dans le D0 sauvegardé, restaure les registres, retire l'adresse de `CmdDone` de la pile, la conserve, et exécute `rts`.
2. **Libération du File Manager.** Interruptions masquées, si le parameter block est seul dans la FSQueue, Mamba l'en retire et met `FSBusy` à zéro. Sinon il laisse le File Manager occupé : les requêtes suivantes ne seraient lancées par personne avant le prochain appel.
3. **Réveil.** Une tâche VBL est installée pour ce seul réveil. Son compteur est fixé à 30 après `VInstall`, car la ROM du Plus recalcule le compteur initial selon la phase.
4. **Fin.** Au réveil, si le File Manager est libre, Mamba remet le parameter block en tête, pose `FSBusy` et appelle par `jsr` la suite de `CmdDone`. S'il est occupé, Mamba ajoute le parameter block en queue de la FSQueue, avec pour routine de commande (`ioCmdAddr`) un court stub qui saute à la suite de `CmdDone` ; le File Manager l'exécute à son tour, sans réveil périodique.

Un seul appel est différé à la fois ; un autre appel asynchrone reçu pendant l'attente est servi immédiatement.

### Le volume SMB

Le volume SMB sert aujourd'hui toutes les requêtes, synchrones et asynchrones, pendant l'appel du hook. Le hook fait progresser libsmb2 et MacTCP jusqu'à la réponse, avec un délai borné (voir [Volume SMB](smb-volume.md)) ; les completion routines de MacTCP continuent de s'exécuter au niveau d'interruption pendant cette boucle, qui ne fait que constater leur état. Pendant ce temps, les requêtes destinées aux autres volumes attendent, comme pour tout volume lent.

## Choix

**Requêtes SMB servies dans le hook (option C).** Sans MultiFinder, aucune tâche de fond ne peut faire progresser le client. Un driver qui reçoit du temps par `accRun` ne tourne pas pendant qu'une application attend un `PBReadSync`, car elle boucle sur `ioResult` sans appeler `SystemTask`. Faire tourner tout libsmb2 au niveau d'interruption serait la seule manière de servir les appels asynchrones sans bloquer, mais imposerait une pile privée au niveau d'interruption et la neutralisation de tout trap interdit. Mamba commence donc par servir les requêtes dans le hook ([décision](../notes/sm-01-smb-client-placement.md)). À réexaminer si une requête synchrone tient le File Manager plusieurs secondes de façon visible dans le Finder, ou si les applications choisies exigent des appels asynchrones non bloquants.

**Réveil par une tâche VBL à usage unique.** Une tâche laissée dans la VBL queue avec un compteur nul n'est pas dormante : son compteur passe à `$FFFF`. La tâche est donc installée pour chaque attente et retirée par le système après son exécution ([lecture asynchrone](../notes/as-01-asynchronous-read.md)).

**Remise en FSQueue plutôt que réveil répété.** Quand le File Manager est occupé au réveil, reporter le réveil de tick en tick a conduit à des attentes de 155 ticks avec AppleShare. Ajouter le parameter block en queue de la FSQueue laisse le File Manager l'exécuter à son tour, sans aucun traitement périodique. Les deux branches sont vérifiées séparément ([essai déterministe](../notes/as-02-deterministic-async-test.md)).

## Limites

- Seuls `Read` et `Write` du volume en mémoire sont différés, avec des données déjà copiées : c'est un banc du mécanisme.
- Les requêtes du volume SMB bloquent le File Manager pendant leur durée, jusqu'à l'expiration de ce délai en cas de perte de connexion.
- Aucune annulation n'est prévue.
- Le passage par la FSQueue n'est éprouvé que par simulation de `FSBusy` ; sur le banc, le driver SCSI synchrone ne permet pas de le garantir sous charge réelle.


## Notes

- [AS-01 · Lecture asynchrone et CmdDone différé](../notes/as-01-asynchronous-read.md)
- [AS-02 · Essai déterministe de la remise en FSQueue](../notes/as-02-deterministic-async-test.md)
- [SM-01 · Où et quand faire tourner le client SMB](../notes/sm-01-smb-client-placement.md)
