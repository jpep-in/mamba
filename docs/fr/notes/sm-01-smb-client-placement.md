# SM-01 · Où et quand faire tourner le client SMB

[English](../../en/notes/sm-01-smb-client-placement.md)

Note de décision. Statut : option C retenue, exécutée en émulation par les expériences listées plus bas ; le passage à B reste conditionné aux critères de fin de note.

## Problème

Le volume Mamba doit être servi par SMB : chaque requête du File Manager (`GetCatInfo`, `Open`, `Read`…) devient une ou plusieurs requêtes SMB par libsmb2, sur le transport MacTCP asynchrone ([libsmb2 sur MacTCP](nt-02-libsmb2-on-mactcp.md)). Trois contraintes, constatées dans ce dépôt :

1. **Pas d'arrière-plan sous System 6 sans MultiFinder.** Seuls l'extension, ses drivers et ses tâches d'interruption tournent pendant que le Finder ou une application est actif. libsmb2 doit donc vivre dans le code résident.
2. **Une requête synchrone bloque l'application dans le File Manager.** L'appelant d'un `PBReadSync` boucle sur `ioResult` sans appeler `SystemTask`. Un driver qui ne reçoit du temps que par `accRun` (`dNeedTime`) ne tourne donc pas pendant cette attente.
3. **Le hook s'exécute dans `CmdDone`**, avec le File Manager occupé ; une réentrée dans le File Manager y est interdite. Les routines de fin de MacTCP et les VBL tasks s'exécutent au niveau d'interruption, où le Memory Manager est interdit.

libsmb2 alloue beaucoup : de 225 à 643 allocations par session, avec des pics de 34 à 81 Ko sur l'hôte ([sonde](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md)). Ses chemins de code font aussi appel à `time()`, et à stdio pour `NTLM_USER_FILE`.

## Options

**A. Temps périodique du driver** (`accRun` par `SystemTask`). Simple, mais exclu par la contrainte 2 : une lecture synchrone attendrait indéfiniment.

**B. Tout au niveau d'interruption**, à la manière d'AppleShare sur ATP. libsmb2 est poussée par les routines de fin de MacTCP et par une VBL task, avec un allocateur privé et sans aucun trap qui déplace la mémoire. C'est la seule voie qui sert aussi les appels asynchrones sans bloquer. Coûts :
- tout le code de libsmb2 tourne au niveau d'interruption, y compris le hachage NTLM et la signature ;
- il faut une pile privée (cadres de plus de 2 Ko) ;
- tout chemin qui appelle un trap interdit doit être neutralisé.

**C. Pompage synchrone dans le hook, puis B pour l'asynchrone.**
- Pour une requête synchrone, le hook (niveau application, File Manager occupé) fait tourner libsmb2 et MacTCP jusqu'à la réponse, avec un délai borné, puis rend le résultat comme aujourd'hui.
- Les routines de fin de MacTCP continuent de tourner pendant ce temps : la boucle ne fait que constater leur état.
- libsmb2 alloue dans un **bloc** qui lui est propre, un nonrelocatable block pris au démarrage dans le system heap et sous-alloué par Mamba, sans appel au Memory Manager pendant la requête.
- Les autres volumes attendent pendant ce temps, comme pour toute requête synchrone d'un volume lent.
- Les requêtes asynchrones sont d'abord servies de la même façon, avec un CmdDone immédiat, puis passent à B.

## Proposition

Commencer par **C**, parce qu'elle donne vite un volume réel et que ses briques servent aussi à B. Les trois serviront de toute façon :
- le bloc de libsmb2, sans Memory Manager ;
- libsmb2 liée dans l'INIT ;
- la connexion portée par le driver `.Mamba`.

La connexion au partage est d'abord demandée par une application : un `Control` du driver `.Mamba`, à la manière du Chooser pour AppleShare. Elle n'est pas faite au démarrage, où MacTCP n'est pas forcément prêt.

## Expériences

La proposition a été éprouvée par les expériences suivantes, chacune consignée dans sa note :

- [MM-01, bloc de libsmb2](mm-01-libsmb2-block.md)
- [SM-02, client résident](sm-02-resident-client.md)
- [SM-03, volume SMB](sm-03-smb-volume.md)
- [SM-04, listage par morceaux et lecture anticipée](sm-04-chunked-listing-and-read-ahead.md)
- [MF-01, sous-dossiers et métadonnées Macintosh](mf-01-subfolders-and-metadata.md)
- [MF-02, table d'extensions](mf-02-extension-table.md)
- [FN-03, performances de l'ouverture d'un dossier](fn-03-folder-opening-performance.md)
- [SM-05, éviction dans la table des nœuds](sm-05-node-eviction.md)
- [SM-06, déconnexion et perte réseau](sm-06-disconnection-and-network-loss.md)
- [MM-02, mémoire sur un Plus de 4 Mo](mm-02-memory-on-4mb-plus.md)
- [MM-03, profil de production](mm-03-production-profile.md)

## Critères pour passer à B

Si une requête synchrone tient le File Manager trop longtemps (attente de plusieurs secondes visible dans le Finder), ou si les appels asynchrones des applications choisies l'exigent.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code SM-01 ; liens et noms de fichiers mis à jour. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
