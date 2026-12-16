# Commande `smb` pour Clarice

[English](../../en/how-it-works/clarice.md)

[Clarice](https://github.com/ClariceFromClarisWorks/Clarice) est un environnement en ligne de commande de type Unix pour les Macintosh 68k sous System 6 ou 7 : une application qui offre un shell POSIX et des utilitaires opérant sur les fichiers HFS au travers du File Manager. Mamba fournit pour elle un prototype de commande `smb`, chargée comme un module externe, qui interroge l'extension par son driver `.Mamba`. Cette page décrit ce prototype, développé sur la branche `clarice`.

## Notions du Macintosh

**Driver et appels `Status`.** Une application atteint un driver installé dans l'unit table par `OpenDriver`, qui rend son numéro de référence, puis par les appels `Control` et `Status` du Device Manager, avec un parameter block dont `csCode` choisit la fonction et `csParam` porte les données (Inside Macintosh, volume II, chapitre Device Manager). Le driver `.Mamba` et ses codes sont décrits dans la page [Driver `.Mamba`](driver.md).

**Volumes d'un file system externe.** `PBHGetVInfo`, appelé avec un index de volume, parcourt les volumes montés ; le champ `ioVFSID` du parameter block porte l'identifiant du file system qui gère le volume, 0 pour HFS (Inside Macintosh, volume IV, chapitre File Manager). Les volumes de Mamba portent `kMambaFSID`.

## Conception de Mamba

**Module CLX.** Clarice charge chaque commande externe comme un module CLX : du code 68000 relogeable dont les symboles non définis sont résolus, au chargement, parmi les fonctions qu'exporte le Core de Clarice (`src/clx-imports.inc` de Clarice). Le point d'entrée est `clarice_main(argc, argv)`, et sa valeur de retour devient le statut de sortie du shell. Les appels du Toolbox qui sont des traps en ligne, comme `PBStatusSync` et `PBHGetVInfoSync`, ne demandent aucun import ; `OpenDriver`, qui est une routine de glue, passe par l'export `OPENDRIVER`. Le Core n'exporte pas `calloc` ni `strcasecmp` : le module s'en passe. Le code est réparti par groupe de commandes : [smb.c](../../../src/clarice/smb.c) (point d'entrée, page de manuel), [smb_driver.c](../../../src/clarice/smb_driver.c) (accès au driver, volumes), [smb_report.c](../../../src/clarice/smb_report.c) (`status`, `info`, `stats`, `trace`), [smb_session.c](../../../src/clarice/smb_session.c) (`discover`, `shares`, `mount`, `umount`, `close`, `uninstall`), [smb_saved.c](../../../src/clarice/smb_saved.c) (`servers`) et [smb_output.c](../../../src/clarice/smb_output.c) (écriture, lecture d'une ligne).

**Commande `smb` sans argument.** Elle dit si Mamba est installé et, par `Status` `kMambaCsVersion`, donne sa version sous la forme `0.7.1d2 (ec5a6a5)`, puis affiche une page de manuel : nom, synopsis, description, commandes, statut de sortie. Si Mamba est absent, la page de manuel cède la place à une présentation de Mamba et au lien de sa page de téléchargement, `https://github.com/jpep-in/mamba/releases`, à ouvrir depuis un ordinateur moderne, avec la manière de l'installer. Un Mamba antérieur à ce code répond `statusErr` : la commande dit alors qu'il est installé sans donner sa version. Le statut de sortie vaut 0 si Mamba est installé, 1 sinon, ce qui permet à un script de tester sa présence. `smb --help` affiche la seule page de manuel.

**Commande `smb status`.** Elle commence par la même ligne de présence et de version que `smb` seul, et rend 1 si Mamba est absent. Elle liste ensuite les volumes dont `ioVFSID` vaut `kMambaFSID`, sous leur chemin `/mnt/<volume>` dans Clarice, puis lit les statistiques du client SMB par `Status` `kMambaCsSmbStats` : session, requêtes, octets reçus, occupation du bloc de libsmb2, dernière erreur réseau. Aucune commande ne contient de code SMB : tout reste dans l'extension résidente. Le driver n'est jamais fermé, l'extension le garde ouvert.

**Diagnostic.** `smb stats` affiche tous les champs de `MambaSmbStats`, et `smb stats --reset` les remet à zéro par le `Control` 133. `smb info` lit la session et le dernier fichier lu par le `Status` 131, et calcule deux débits en entiers, sans flottant ([smb_format.c](../../../src/clarice/smb_format.c), testé sur l'hôte) : de l'ouverture à la fermeture du fichier, et dans les seules lectures de Mamba ([DV-04](../notes/dv-04-session-info-and-last-transfer.md)). `smb trace --clear` vide le journal par le `Control` 134. `smb trace [-n N]` lit le journal du hook par `Status` `kMambaCsTraceLog` et affiche ses N dernières entrées, 16 par défaut, de la plus ancienne à la plus récente : numéro d'ordre, trap, réponse du hook, résultat, volume, numéro de référence et nom.

**Serveurs et partages.** `smb discover` envoie `Control` `kMambaCsDiscover` : sans argument, sur le sous-réseau ; avec des adresses, à chacune par mDNS et NetBIOS, ou par le seul protocole qu'indique un suffixe `/mdns` ou `/nbns`. `smb shares SERVEUR` liste les partages de disque par `kMambaCsListShares`, puis ferme la session. Un `SERVEUR` est une adresse IPv4, suivie de `:port` hors du port 445, ou un nom que `discover` trouve, avec ou sans `.local`. `smb servers` lit les serveurs que le Chooser a enregistrés, la ressource `'MbSv'` -4080 du fichier Mamba, en lecture seule ; la commande refuse si ce fichier est ouvert, par le Chooser par exemple.

**Montage.** `smb mount SERVEUR PARTAGE` envoie `kMambaCsConnect` ; sans `PARTAGE`, la commande liste les partages et demande un numéro sur l'entrée standard. `smb mount -s N` reprend le serveur enregistré N. Sans `-u`, la connexion se fait en invité. Avec `-u UTILISATEUR`, le mot de passe est lu sur la première ligne de l'entrée standard (`--password-stdin`, comme le `ftp` de Clarice), jamais en argument : il n'apparaît pas dans l'historique du shell. Le driver efface le mot de passe dès la connexion faite, et la commande efface sa copie. `smb umount [VOLUME]` appelle `UnmountVol`, car le `umount` de Clarice n'accepte que les volumes HFS. `smb close` ferme une session restée ouverte sans volume, celle d'une liste de partages, et `smb uninstall` envoie `kMambaCsUninstall` : le hook devient transparent, mais le driver reste en mémoire et refuse ensuite toute connexion.

**Session déjà ouverte.** Mamba n'a qu'une session SMB. Avant d'en ouvrir une, `smb shares` et `smb mount` lisent les statistiques : une session ouverte sans volume de Mamba est celle d'une liste de partages en cours, sans doute dans le dialogue du Chooser, et la commande refuse au lieu de la remplacer. Une session tenue par un volume monté est refusée par le driver lui-même (`-EISCONN`). `smb shares` referme la session qu'il a ouverte pour la liste, et seulement elle.

**Durées.** Les durées s'affichent en secondes au dixième, et `smb discover -t` les prend en secondes ; le driver compte en ticks, soixantièmes de seconde.

**Documentation utilisateur.** Le [README de la commande](../../../src/clarice/README.fr.md) décrit chaque sous-commande avec sa sortie réelle, tirée d'un même essai fil rouge.

**Construction.** [build-clarice-smb.sh](../../../scripts/build-clarice-smb.sh) compile le module avec la toolchain Retro68 locale et les options des modules de Clarice (`-m68000 -Os`, sections séparées), en fait une édition de liens partielle avec libgcc, puis l'emballe avec `scripts/pack-command.py` d'une copie de Clarice désignée par `CLARICE_DIR`, gardée hors du dépôt. Le packer vérifie les imports contre cette copie ; le module demande le runtime 1.9, celui de Clarice 0.9.1.

```sh
CLARICE_DIR=/chemin/vers/Clarice scripts/build-clarice-smb.sh
```

Sur le Macintosh, le module s'installe depuis Clarice :

```sh
clarice check /tmp/smb.clx && clarice install /tmp/smb.clx smb
smb discover
stty -echo && smb mount 192.168.1.10 Public -u jean --password-stdin
```

## Choix

**Passer par le driver plutôt que lier un client SMB.** La commande relaie des appels au driver `.Mamba` au lieu d'embarquer libsmb2 : le module reste petit, une seule session SMB existe sur la machine, et un partage monté par la commande serait le même volume que celui du Finder. Ce choix serait à revoir si Clarice devait fonctionner sans l'extension.

**Appels synchrones.** Les commandes appellent le driver en mode synchrone, comme le Chooser : la connexion, la liste des partages et la recherche des serveurs figent le terminal jusqu'à leur fin. Un appel asynchrone interrogé avec `app_yield` laisserait Clarice répondre et accepter Commande-point, mais le driver traite ces trois appels en une fois, avant de rendre la main ; ce serait à revoir si le driver devenait asynchrone pour le Chooser aussi.

**Mot de passe sur l'entrée standard.** Le mot de passe n'est jamais un argument : un argument reste dans l'historique du shell et s'affiche à l'écran. La convention `--password-stdin` est celle du `ftp` de Clarice ; `stty -echo &&` masque la saisie au terminal.

**Licence GPL-2.0 ou ultérieure.** Clarice lie chaque module à son Core, qui est sous GPL-2.0 seulement ; selon la lecture de la FSF, un module qui appelle les fonctions de son hôte forme avec lui un seul programme, dont les licences doivent être compatibles. La GPL-3.0 ne l'est pas avec la GPL-2.0 seule. [smb.c](../../../src/clarice/smb.c) et [mamba_api.h](../../../src/extension/mamba_api.h) sont donc sous GPL-2.0 ou ultérieure ([LICENSE-GPL-2.0](../../../LICENSE-GPL-2.0)) : le module est distribué avec Clarice sous la version 2, et `mamba_api.h` est inclus dans l'extension sous la version 3. Le reste de Mamba reste sous GPL-3.0 : le module ne s'y lie pas, il lui parle par les appels `Control` et `Status` du Device Manager.

## Limites

- Le module a été exécuté dans Clarice 0.9.1 sous Snow, sur un Plus de 4 Mo sous System 6.0.8, avec et sans Mamba ([DV-02](../notes/dv-02-smb-command-in-clarice.md)), puis contre le serveur Samba du banc ([DV-03](../notes/dv-03-smb-commands-against-samba.md)) ; ni sur SE/30, ni sous d'autres systèmes, ni sur matériel.
- Non essayés : `--no-reply-check`, un nom de serveur à la place d'une adresse, la recherche du sous-réseau sur un réseau réel, le refus quand le Chooser liste des partages, une liste de serveurs enregistrée par le Chooser lui-même, un Mamba antérieur au code 130.
- Le terminal reste figé pendant une connexion, et Commande-point ne l'interrompt pas.
- Mamba ne monte qu'un partage à la fois ; un second `smb mount` est refusé.
- La copie de Clarice employée pour construire n'est pas épinglée dans le dépôt ; le packer et la liste des imports viennent de celle que désigne `CLARICE_DIR`.

## Notes

- [DV-02 · Commande `smb` dans Clarice, version par `Status` 130](../notes/dv-02-smb-command-in-clarice.md)
- [DV-03 · Commandes `smb` de Clarice contre le serveur Samba du banc](../notes/dv-03-smb-commands-against-samba.md)
- [DV-04 · Informations de session et dernier transfert ; marge de `sysz`](../notes/dv-04-session-info-and-last-transfer.md)
