# M5 : où et quand faire tourner le client SMB

Note de décision, 17 octobre 2026. Statut : **proposé**, à trancher par les expériences E1 à E3 ci-dessous.

## Problème

Le volume Mamba doit être servi par SMB : chaque requête du File Manager (`GetCatInfo`, `Open`, `Read`…) devient une ou plusieurs requêtes SMB par libsmb2, sur le transport MacTCP asynchrone ([libsmb2 sur MacTCP](libsmb2-mactcp.md)). Trois contraintes, constatées dans ce dépôt :

1. **Pas d'arrière-plan sous System 6 sans MultiFinder.** Seuls l'extension, ses drivers et ses tâches d'interruption tournent pendant que le Finder ou une application est actif. libsmb2 doit donc vivre dans le code résident.
2. **Une requête synchrone bloque l'application dans le File Manager.** L'appelant d'un `PBReadSync` boucle sur `ioResult` sans appeler `SystemTask`. Un driver qui ne reçoit du temps que par `accRun` (`dNeedTime`) ne tourne donc pas pendant cette attente.
3. **Le hook s'exécute dans `CmdDone`**, avec le File Manager occupé ; une réentrée dans le File Manager y est interdite. Les routines de fin de MacTCP et les VBL tasks s'exécutent au niveau d'interruption, où le Memory Manager est interdit.

libsmb2 alloue beaucoup : de 225 à 643 allocations par session, avec des pics de 34 à 81 Ko sur l'hôte ([sonde](../../experiments/libsmb2/README.md)). Ses chemins de code font aussi appel à `time()`, et à stdio pour `NTLM_USER_FILE`.

## Options

**A. Temps périodique du driver** (`accRun` par `SystemTask`). Simple, mais exclu par la contrainte 2 : une lecture synchrone attendrait indéfiniment.

**B. Tout au niveau d'interruption**, à la manière d'AppleShare sur ATP. libsmb2 est poussée par les routines de fin de MacTCP et par une VBL task, avec un allocateur privé et sans aucun trap qui déplace la mémoire. C'est la seule voie qui sert aussi les appels asynchrones sans bloquer. Coûts :
- tout le code de libsmb2 tourne au niveau d'interruption, y compris le hachage NTLM et la signature ;
- il faut une pile privée (cadres de plus de 2 Ko) ;
- tout chemin qui appelle un trap interdit doit être neutralisé.

**C. Pompage synchrone dans le hook, puis B pour l'asynchrone.**
- Pour une requête synchrone, le hook (niveau application, File Manager occupé) fait tourner libsmb2 et MacTCP jusqu'à la réponse, avec un délai borné, puis rend le résultat comme aujourd'hui.
- Les routines de fin de MacTCP continuent de tourner pendant ce temps : la boucle ne fait que constater leur état.
- libsmb2 alloue dans une **arène privée**, prise au démarrage dans le system heap, sans appel au Memory Manager pendant la requête.
- Les autres volumes attendent pendant ce temps, comme pour toute requête synchrone d'un volume lent.
- Les requêtes asynchrones sont d'abord servies de la même façon, avec un CmdDone immédiat, puis passent à B.

## Proposition

Commencer par **C**, parce qu'elle donne vite un volume réel et que ses briques servent aussi à B. Les trois serviront de toute façon :
- l'arène, sans Memory Manager ;
- libsmb2 liée dans l'INIT ;
- la connexion portée par le driver `.Mamba`.

La connexion au partage est d'abord demandée par une application : un `Control` du driver `.Mamba`, à la manière du Chooser pour AppleShare. Elle n'est pas faite au démarrage, où MacTCP n'est pas forcément prêt.

## Expériences

- **E1, arène.** Allocateur à premier ajustement avec fusion des blocs libres, sur un bloc fixe. Tests purs sur l'hôte : motifs d'allocation, fusion, échec propre quand l'arène est pleine. Puis la session MambaTest entièrement dans l'arène : pic, fragmentation, nombre d'échecs.
  - **Résultat, 17 octobre 2026.** Tests sur l'hôte réussis (`tests/hote/run.sh`, sous AddressSanitizer et UBSan). Dans MambaTest, `malloc`, `free`, `realloc`, `calloc` et les variantes `_r` de newlib sont détournés vers l'arène ([MambaMalloc.c](../../src/mactcp/MambaMalloc.c)) ; la carte de liaison confirme que ce `malloc` est retenu.
  - Session complète (NTLMSSP, énumération, lecture de 64 Ko) dans une arène de 256 Ko : 136 allocations, 136 libérations, aucun échec, pic de **19 160 octets**, arène cohérente et vide à la fin.
  - Les sockets (environ 13 Ko chacune) et le tampon de flux MacTCP (32 Ko) sont encore pris par `NewPtr` : à réserver au démarrage dans le code résident.
- **E2, résident.** libsmb2, MambaNet, l'adaptateur et l'arène liés dans MambaTrace. Mesurer la taille du code et du BSS, le `sysz` nécessaire, et le system heap restant sur un Plus de 4 Mo.
  - **Résultat, 17 octobre 2026.** libsmb2, MambaNet, l'adaptateur et l'arène sont liés dans MambaTrace ([MambaSMB.c](../../src/mambatrace/MambaSMB.c)).
    - L'extension passe à 124 Ko de code, 34 Ko de données et 23 Ko de BSS. Le `sysz` est porté à 448 Ko : arènes du volume (64 Ko) et de libsmb2 (128 Ko), pile privée (32 Ko). Sur le Plus de 4 Mo, il reste 38 Ko libres dans le system heap.
    - Le `Control` 129 du driver `.Mamba`, appelé par MambaTest, connecte l'extension au partage témoin (NTLMSSP) en 840 ticks, sur la pile privée ; le mot de passe est effacé de la structure.
    - **Piège constaté** : sur la pile privée, logée dans le system heap, le « stack sniffer » de la VBL (`VerticalRetraceMgr.a`) arrête le Mac sur « stack collision with heap » (`dsStknHeap`), car la pile est sous `ApplZone->bkLim`. Comme le SCSI Manager 4.3 d'Apple, on garde `StkLowPt` et on le met à zéro le temps du travail sur la pile privée.
- **E3, volume SMB.** Second volume, servi par SMB : énumération de la racine, `Open` et `Read` de `temoin-64k.txt` par MambaTest, puis affichage et ouverture par le Finder. Mesurer la plus longue attente dans le hook et la pile utilisée.

**Critères pour passer à B** : si une requête synchrone tient le File Manager trop longtemps (attente de plusieurs secondes visible dans le Finder), ou si les appels asynchrones des applications choisies l'exigent.
