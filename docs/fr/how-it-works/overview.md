# Vue d'ensemble

[English](../../en/how-it-works/overview.md)

Mamba est une extension System 6 qui ajoute au File Manager un système de fichiers externe. Elle rend un partage SMB accessible comme un volume ordinaire : le Finder l'affiche sur le bureau et les applications en ouvrent les documents par les appels habituels du File Manager. Cette page situe Mamba dans le système et présente ses composants ; les pages suivantes les décrivent un par un.

## Notions du Macintosh

**Extension.** Sous System 6, une extension est un fichier de type `INIT` placé dans le System Folder. Au démarrage, le système charge et exécute la ressource de code de chaque extension avant de lancer le Finder. Une extension qui doit rester active après son exécution laisse en mémoire du code et des données, et installe des points d'entrée que le système appellera ensuite : un patch de trap, une tâche VBL, un driver ou un hook.

**Pas de tâche de fond.** Sans MultiFinder, une seule application s'exécute à la fois. Rien ne tourne « à côté » d'elle, hormis le code appelé par le système : les routines d'interruption, les tâches VBL, les drivers qui reçoivent du temps par `SystemTask`, et le File Manager lorsqu'une application l'appelle. Un système de fichiers réseau doit donc faire progresser ses échanges depuis ces seuls points d'entrée.

**Système de fichiers externe.** Le File Manager sert lui-même les volumes HFS et MFS. Pour tout autre volume, il appelle la routine dont l'adresse figure dans la variable système `ToExtFS` (Inside Macintosh II-128, IV-182). AppleShare, le client AFP d'Apple, est un système de fichiers externe de ce type ; Mamba en suit le modèle.

## Conception de Mamba

Mamba se compose de couches distinctes, chacune dans son propre dossier de `src/` :

```mermaid
flowchart TB
    App["Application ou Finder"] --> FM["File Manager"]
    FM -->|"ToExtFS"| Hook["Hook de Mamba<br/>src/extension/hook.c"]
    Hook --> Vol["Volume SMB<br/>src/extension/smb_volume/"]
    Hook --> Ram["Volume en mémoire (diagnostic)<br/>src/extension/ram_volume/"]
    Vol --> Lib["libsmb2<br/>external/libsmb2"]
    Lib --> Shim["Sockets pour libsmb2<br/>src/net/socket_shim.c"]
    Shim --> Tcp["Flux TCP asynchrones<br/>src/net/tcp_stream.c"]
    Tcp --> MacTCP["MacTCP, driver .IPP"]
    Lib -.-> Block["Bloc de libsmb2<br/>src/memory/"]
    Drv["Driver .Mamba<br/>src/extension/driver.c"] --> Vol
```

| Composant | Rôle | Page |
| --- | --- | --- |
| Installation | Réserve la mémoire au démarrage, installe le driver, les drives et le hook | [Installation](installation.md) |
| Hook et volumes | Reçoit les requêtes du File Manager destinées aux volumes Mamba, transmet les autres | [Volume et File Manager](file-manager.md) |
| CmdDone différé | Termine plus tard un appel asynchrone, sans bloquer le File Manager | [Appels asynchrones](asynchronous-calls.md) |
| Driver `.Mamba` | Connexion au partage, icône du volume, statistiques, libération de la mémoire | [Driver `.Mamba`](driver.md) |
| Volume SMB | Catalogue, identifiants, listage, lecture, perte de connexion | [Volume SMB](smb-volume.md) |
| Métadonnées | Finder Info, type, creator et resource fork lus sur le serveur | [Fichiers Macintosh](macintosh-files.md) |
| Transport | Sockets non bloquantes sur MacTCP pour libsmb2 | [Transport](transport.md) |
| Mémoire | Bloc de libsmb2, pile privée, profils | [Mémoire](memory.md) |

Le comportement du Finder vis-à-vis d'un volume externe fait l'objet d'une page distincte : [Finder](finder.md).

### Chemin d'une requête

L'exemple suivant suit un `PBReadSync` émis par une application sur un fichier du volume SMB.

```mermaid
sequenceDiagram
    participant App as Application
    participant FM as File Manager
    participant Hook as Hook de Mamba
    participant Smb as Volume SMB
    participant Net as libsmb2 et MacTCP
    App->>FM: PBReadSync (refnum)
    FM->>FM: refnum valide, VCB dans ReqstVol, vcbFSID non nul
    FM->>Hook: CmdDone appelle ToExtFS, D0 = extFSErr
    Hook->>Smb: ReqstVol désigne le VCB SMB
    Smb->>Net: requête READ, sur la pile privée
    Net-->>Smb: réponse (attente bornée)
    Smb-->>Hook: résultat
    Hook-->>FM: D0 = noErr
    FM-->>App: ioResult = noErr, données copiées
```

### Profils de construction

Les mêmes sources produisent deux extensions :

| Profil | Fichier | Contenu |
| --- | --- | --- |
| Diagnostic | `MambaTrace.bin` | Volume SMB, volume en mémoire, trace log étendu, pile privée et bloc de libsmb2 larges |
| Production | `Mamba.bin` | Volume SMB, trace log réduit, pile privée et bloc de libsmb2 ajustés aux mesures |

Les tailles de chaque profil figurent dans la page [Mémoire](memory.md).

Le volume en mémoire du profil de diagnostic sert de banc d'essai du contrat du File Manager, indépendamment du réseau. L'application MambaTest (`src/test_app/`) exerce les deux profils sous émulation.

## Choix

**Système de fichiers externe natif plutôt que passerelle.** Le Macintosh dialogue lui-même avec le serveur SMB. Une passerelle AFP ↔ SMB aurait reporté le travail sur une machine tierce et changé la nature du projet. Justification et options écartées : [étude initiale](../notes/st-01-initial-study.md). À réexaminer si l'interface externe du File Manager se révélait inutilisable sur matériel.

**libsmb2 adaptée plutôt que réécrite.** Ses encodeurs, NTLMSSP, la signature et les requêtes composées sont éprouvés contre des serveurs réels ; sa taille liée est compatible avec un Plus de 4 Mo. Mesures : [sonde de libsmb2](../notes/st-02-libsmb2-probe.md). À réexaminer si la mémoire résidente dépassait le budget sur matériel.

**Client résident, servi dans le hook.** Faute de tâche de fond, libsmb2 vit dans l'extension et progresse pendant l'appel du File Manager. Décision et options : [où faire tourner le client SMB](../notes/sm-01-smb-client-placement.md).

**Deux profils.** Le volume en mémoire et un grand trace log coûtent aux applications une part notable de leur mémoire ; ils restent hors du profil de production. Mesure : page [Mémoire](memory.md) et note [profil de production](../notes/mm-03-production-profile.md).

## Limites

- Tous les résultats sont obtenus en émulation (Snow, Plus et SE/30) ; aucun essai sur matériel n'a encore eu lieu.
- Le volume SMB est en lecture seule.
- Il n'existe pas de module Chooser : la connexion passe par l'application de test.


## Notes

- [ST-01 · Étude initiale des pistes](../notes/st-01-initial-study.md)
- [ST-02 · Sonde de compilation de libsmb2](../notes/st-02-libsmb2-probe.md)
- [ST-03 · Passerelle SMB par commandes SCSI propriétaires](../notes/st-03-scsi-smb-gateway.md)
- [SM-01 · Où et quand faire tourner le client SMB](../notes/sm-01-smb-client-placement.md)
- [MM-03 · Profil de production](../notes/mm-03-production-profile.md)
