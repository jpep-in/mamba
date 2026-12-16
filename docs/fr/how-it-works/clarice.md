# Commande `smb` pour Clarice

[English](../../en/how-it-works/clarice.md)

[Clarice](https://github.com/ClariceFromClarisWorks/Clarice) est un environnement en ligne de commande de type Unix pour les Macintosh 68k sous System 6 ou 7 : une application qui offre un shell POSIX et des utilitaires opérant sur les fichiers HFS au travers du File Manager. Mamba fournit pour elle un prototype de commande `smb`, chargée comme un module externe, qui interroge l'extension par son driver `.Mamba`. Cette page décrit ce prototype, développé sur la branche `clarice`.

## Notions du Macintosh

**Driver et appels `Status`.** Une application atteint un driver installé dans l'unit table par `OpenDriver`, qui rend son numéro de référence, puis par les appels `Control` et `Status` du Device Manager, avec un parameter block dont `csCode` choisit la fonction et `csParam` porte les données (Inside Macintosh, volume II, chapitre Device Manager). Le driver `.Mamba` et ses codes sont décrits dans la page [Driver `.Mamba`](driver.md).

**Volumes d'un file system externe.** `PBHGetVInfo`, appelé avec un index de volume, parcourt les volumes montés ; le champ `ioVFSID` du parameter block porte l'identifiant du file system qui gère le volume, 0 pour HFS (Inside Macintosh, volume IV, chapitre File Manager). Les volumes de Mamba portent `kMambaFSID`.

## Conception de Mamba

**Module CLX.** Clarice charge chaque commande externe comme un module CLX : du code 68000 relogeable dont les symboles non définis sont résolus, au chargement, parmi les fonctions qu'exporte le Core de Clarice (`src/clx-imports.inc` de Clarice). Le point d'entrée est `clarice_main(argc, argv)`, et sa valeur de retour devient le statut de sortie du shell. Les appels du Toolbox qui sont des traps en ligne, comme `PBStatusSync` et `PBHGetVInfoSync`, ne demandent aucun import ; `OpenDriver`, qui est une routine de glue, passe par l'export `OPENDRIVER`.

**Commande `smb` sans argument.** Elle dit si Mamba est installé et, par `Status` `kMambaCsVersion`, donne sa version sous la forme `0.7.1d2 (ec5a6a5)`, puis affiche une page de manuel : nom, synopsis, description, commandes, statut de sortie. Un Mamba antérieur à ce code répond `statusErr` : la commande dit alors qu'il est installé sans donner sa version. Le statut de sortie vaut 0 si Mamba est installé, 1 sinon, ce qui permet à un script de tester sa présence. `smb --help` affiche la seule page de manuel.

**Commande `smb status`.** [smb.c](../../../src/clarice/smb.c) commence par la même ligne de présence et de version que `smb` seul, et rend 1 si Mamba est absent. Elle liste ensuite les volumes dont `ioVFSID` vaut `kMambaFSID`, sous leur chemin `/mnt/<volume>` dans Clarice, puis lit les statistiques du client SMB par `Status` `kMambaCsSmbStats` : session, requêtes, octets reçus, occupation du bloc de libsmb2, dernière erreur réseau. La commande ne contient aucun code SMB : tout reste dans l'extension résidente. Le driver n'est pas fermé, l'extension le garde ouvert.

**Construction.** [build-clarice-smb.sh](../../../scripts/build-clarice-smb.sh) compile le module avec la toolchain Retro68 locale et les options des modules de Clarice (`-m68000 -Os`, sections séparées), en fait une édition de liens partielle avec libgcc, puis l'emballe avec `scripts/pack-command.py` d'une copie de Clarice désignée par `CLARICE_DIR`, gardée hors du dépôt. Le packer vérifie les imports contre cette copie ; le module demande le runtime 1.9, celui de Clarice 0.9.1.

```sh
CLARICE_DIR=/chemin/vers/Clarice scripts/build-clarice-smb.sh
```

Sur le Macintosh, le module s'installe depuis Clarice :

```sh
clarice check /tmp/smb.clx && clarice install /tmp/smb.clx smb
smb status
```

## Choix

**Passer par le driver plutôt que lier un client SMB.** La commande relaie des appels au driver `.Mamba` au lieu d'embarquer libsmb2 : le module reste petit, une seule session SMB existe sur la machine, et un partage monté par la commande serait le même volume que celui du Finder. Ce choix serait à revoir si Clarice devait fonctionner sans l'extension.

**Commencer par une commande en lecture seule.** `smb status` n'appelle que `Status` et `PBHGetVInfo` : il valide la chaîne de construction, le chargement du module et l'accès au driver sans risque pour un volume monté. La connexion (`kMambaCsConnect`) suivra, en appel asynchrone interrogé avec `app_yield` pour ne pas figer le terminal et accepter Commande-point, et avec un mot de passe lu sans écho sur le terminal plutôt qu'en argument.

**Licence GPL-2.0 ou ultérieure.** Clarice lie chaque module à son Core, qui est sous GPL-2.0 seulement ; selon la lecture de la FSF, un module qui appelle les fonctions de son hôte forme avec lui un seul programme, dont les licences doivent être compatibles. La GPL-3.0 ne l'est pas avec la GPL-2.0 seule. [smb.c](../../../src/clarice/smb.c) et [mamba_api.h](../../../src/extension/mamba_api.h) sont donc sous GPL-2.0 ou ultérieure ([LICENSE-GPL-2.0](../../../LICENSE-GPL-2.0)) : le module est distribué avec Clarice sous la version 2, et `mamba_api.h` est inclus dans l'extension sous la version 3. Le reste de Mamba reste sous GPL-3.0 : le module ne s'y lie pas, il lui parle par les appels `Control` et `Status` du Device Manager.

## Limites

- Le module a été compilé et emballé, sans avoir encore été exécuté dans Clarice, ni sous Snow ni sur matériel.
- Seuls `smb` et `smb status` existent : ni connexion, ni liste des partages, ni recherche des serveurs.
- La copie de la `'vers'` au démarrage et le code `Status` 130 ont été compilés, sans avoir encore été exécutés.
- La copie de Clarice employée pour construire n'est pas épinglée dans le dépôt ; le packer et la liste des imports viennent de celle que désigne `CLARICE_DIR`.

## Notes

Aucune note pour l'instant : le premier essai dans Clarice en fera l'objet.
