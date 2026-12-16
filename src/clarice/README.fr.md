# Commande `smb` pour Clarice

[English](README.md)

`smb` est une commande de [Clarice](https://github.com/ClariceFromClarisWorks/Clarice), le shell de type Unix pour Macintosh 68k. Elle pilote l'extension Mamba depuis le terminal : rechercher les serveurs SMB, lister leurs partages, monter un partage, l'examiner avec les commandes de Clarice, le démonter. Un partage monté par `smb` est le même volume que celui du Chooser : le Finder l'affiche sur le bureau, et Clarice le voit sous `/mnt`.

La commande ne contient aucun code SMB : elle s'adresse au driver `.Mamba` de l'extension. Son fonctionnement et ses choix sont décrits dans la page [Commande `smb` pour Clarice](../../docs/fr/how-it-works/clarice.md).

## Prérequis

- Clarice 0.9.1 ou ultérieure (runtime de modules 1.9).
- L'extension Mamba, installée dans le dossier Système, avec MacTCP. La version de Mamba ne s'affiche qu'à partir de la 0.7.1d14 ; une version antérieure est signalée comme installée, sans numéro.

## Installation

Copier `smb.clx` sur le Macintosh, puis, dans Clarice :

```sh
clarice check /chemin/smb.clx && clarice install /chemin/smb.clx smb
```

`clarice install` range le module dans `Clarice Data:bin` sous le nom `smb`. Dans l'essai fil rouge décrit plus bas, le module était à la racine du disque de démarrage :

```
~ > clarice install /mnt/Sys*/smb.clx smb
appinstall: complete (existing files kept by install/setup)
```

Pour construire `smb.clx` depuis ce dépôt :

```sh
CLARICE_DIR=/chemin/vers/Clarice scripts/build-clarice-smb.sh
```

## Notions

- **Serveur.** `SERVEUR` est une adresse IPv4, suivie de `:port` si le serveur n'écoute pas sur le port 445, ou un nom que `smb discover` trouve sur le sous-réseau : un nom Bonjour, avec ou sans `.local` (`nas` ou `nas.local`), ou un nom NetBIOS (`WINMAMBA`).
- **Session.** Mamba garde une seule connexion SMB à la fois, la session. Un partage monté occupe cette session jusqu'à son démontage. Lister les partages d'un serveur en ouvre une aussi, sans volume, et le Chooser la garde pendant que son dialogue est ouvert : `smb mount` sans nom de partage la réutilise alors, sans redemander le mot de passe.
- **Compte.** Sans `-u`, la connexion se fait en invité. Avec `-u UTILISATEUR`, il faut `--password-stdin` : le mot de passe est lu sur la première ligne de l'entrée standard, jamais en argument, pour qu'il ne reste pas dans l'historique du shell. Pour le taper sans qu'il s'affiche :

  ```sh
  stty -echo && smb mount 192.168.1.10 Public -u jean --password-stdin
  ```

- **Durées.** Elles s'affichent en secondes, au dixième près.
- **Statut de sortie.** 0 en cas de succès, 1 en cas d'échec ou si Mamba est absent, 2 pour une erreur d'usage. Un script peut ainsi tester `smb && …`.

## Essai fil rouge

Chaque sortie ci-dessous est la sortie réelle d'un même essai, mené de bout en bout le 16 décembre 2026 :

- Macintosh Plus émulé par Snow, 4 Mo, System 6.0.8, MacTCP ;
- Clarice 0.9.1 et Mamba 0.7.1d16 ;
- serveur Samba du banc d'essai de Mamba, joint à l'adresse `192.168.1.175`. Son port SMB passe par un relais sur le port 1446, son port NetBIOS sur le port 1137 ;
- un compte `mamba` et des partages en lecture seule ;
- une machine virtuelle Windows 11, `WINMAMBA`, à l'adresse `192.168.1.20`.

Le mot de passe venait d'un fichier `pw` du disque, passé par `cat`. Au clavier, on taperait `stty -echo &&` devant la commande, puis le mot de passe. Les sorties d'erreur sont mêlées à la sortie standard, comme à l'écran. L'invite `~ >` est celle de Clarice. La note [DV-03](../../docs/fr/notes/dv-03-smb-commands-against-samba.md) décrit l'essai.

### `smb` : présence et aide

Sans argument, `smb` dit si Mamba est installé et sa version, puis affiche la page de manuel. Statut 0.

```
~ > smb
Mamba 0.7.1d16 (2f2c1cf-dirty) is installed.

NAME
    smb - use the Mamba SMB extension from Clarice

SYNOPSIS
    smb
    smb status | info [VOLUME]
    smb stats [--reset] | trace [-n COUNT | --clear]
    smb discover [-t SECONDS] [ADDRESS[:PORT][/mdns|/nbns]...]
    smb shares SERVER [-u USER --password-stdin]
    smb mount SERVER [SHARE] [-u USER --password-stdin]
              [--no-reply-check]
    smb mount -s N [--password-stdin] [--no-reply-check]
    smb umount [VOLUME]
    smb servers | close | uninstall | --help

DESCRIPTION
    Mamba mounts a shared folder of an SMB server as a volume
    in the Finder. Its volumes appear under /mnt, where every
    Clarice command can read them. smb drives the extension
    through its .Mamba driver. Without an argument, it reports
    whether Mamba is installed, its version, and this page.

COMMANDS
    status    The driver, the mounted SMB volumes and a
              summary of the SMB client.
    info      The session of a mounted share and the last
              file read, with its size, time and throughput.
    stats     Every statistic of the SMB client; --reset
              sets the counters back to zero.
    trace     The last File Manager calls Mamba served,
              16 unless -n is given; --clear empties the log.
    discover  Search the subnet, or the addresses given, for
              SMB servers, by mDNS (Bonjour) and NetBIOS,
              waiting 2 seconds for replies unless -t is given.
    shares    List the disk shares of a server.
    mount     Mount a share; without SHARE, choose it from
              the list. SERVER is an IPv4 address, with :PORT
              if not 445, or a name that discover finds.
    umount    Unmount a Mamba volume, the only one if VOLUME
              is omitted; Clarice's umount takes HFS only.
    servers   The servers saved in the Chooser.
    close     End a share listing left open, by the Chooser
              for instance; mounted shares are not touched.
    uninstall Turn Mamba off until the next restart: no share
              can be mounted any more, from smb or the Chooser.

OPTIONS
    -u USER   Registered user; without it, a guest.
    --password-stdin
              Read the password from the first line of
              standard input. To type it hidden:
              stty -echo && smb mount ... --password-stdin
    --no-reply-check
              Do not check the signatures of the server's
              replies: faster, on a trusted network only.
    -s N      Saved server N, as smb servers numbers it.

EXIT STATUS
    0 success, 1 failure or Mamba not installed, 2 usage.

SEE ALSO
    mount, umount, ls -l, cp, ftp
```

`smb --help` affiche la même page, sans la première ligne. Sur un Macintosh sans Mamba, `smb` présente l'extension et donne son adresse de téléchargement. Statut 1. Cette sortie vient de l'essai [DV-02](../../docs/fr/notes/dv-02-smb-command-in-clarice.md), mené sur un disque sans Mamba :

```
~ > smb
Mamba is not installed (.Mamba: -43).

Mamba is a System extension that mounts a shared
folder of an SMB server (macOS, Windows or Samba) as a volume
in the Finder. It requires MacTCP, or Open Transport starting
with System 7.5. smb needs it to work.

Download the Mamba floppy disk from a modern computer:
    https://github.com/jpep-in/mamba/releases
Drag the Mamba file onto the System Folder, or run the
Installer, then restart.
```

### `smb status` : état de l'extension

Le driver, le volume de Mamba, la session, un résumé du client SMB et, dès qu'un fichier a été lu, le dernier fichier avec son débit. Avant toute connexion :

```
~ > smb status
Mamba 0.7.1d16 (2f2c1cf-dirty) is installed.
driver: .Mamba, refnum -13
volume: none mounted
session: none
requests: 0 File Manager, 0 SMB
received: 0 bytes, 0 from read-ahead
block: 0 of 114684 bytes at peak
```

### `smb discover` : rechercher les serveurs

Sans argument, la commande interroge chaque adresse du sous-réseau, au plus 254, par mDNS (Bonjour) et par NetBIOS, et attend les réponses 2 secondes. `-t SECONDS` change cette attente, de 1 à 60 secondes. Un serveur qui répond aux deux protocoles n'apparaît qu'une fois, sous son nom Bonjour, suivi entre crochets de son nom `.local`.

Sous Snow, le Macintosh est derrière la traduction d'adresses de l'émulateur : son sous-réseau n'est pas celui des serveurs, et la recherche ne trouve rien.

```
~ > smb discover
0 servers found in 2.9 s.
```

Avec des adresses, elle n'interroge qu'elles. Le suffixe `/nbns` limite la question à NetBIOS, `/mdns` à mDNS ; un port n'est accepté qu'avec un suffixe. La réponse donne l'adresse SMB de chaque serveur et son nom :

```
~ > smb discover 192.168.1.175:1137/nbns 192.168.1.20/nbns
192.168.1.175:445     TEMOIN (NetBIOS)
192.168.1.20:445      WINMAMBA (NetBIOS)
2 servers found in 2.3 s.
```

Sur un réseau local réel, la recherche du sous-réseau trouve aussi les serveurs Bonjour, par exemple un Mac dont le partage de fichiers est actif ou un NAS. Ils se montent ensuite par leur nom : `smb mount nas.local Public`. Ce cas n'a pas été exécuté sous Snow, faute d'accès au sous-réseau ; seule une question mDNS adressée à un Mac a reçu une réponse.

### `smb servers` : serveurs enregistrés dans le Chooser

La liste que le Chooser a enregistrée dans le fichier Mamba, numérotée pour `smb mount -s`. Le mot de passe n'est jamais enregistré. La commande refuse si le Chooser est ouvert.

```
~ > smb servers
  1  192.168.1.175:1446/temoin  mamba
```

Une entrée sans utilisateur s'affiche `(guest)`. Sans serveur enregistré, la commande écrit `No server is saved in the Chooser.`

### `smb shares` : lister les partages

Les partages de disque du serveur. La commande ouvre une session pour les lister, puis la referme aussitôt : c'est la sienne, et elle ne touche à rien d'autre.

```
~ > cat /mnt/Sys*/pw | smb shares 192.168.1.175:1446 -u mamba --password-stdin
temoin
temoin-flux
temoin-ad
```

Elle refuse au lieu de fermer quoi que ce soit, dans deux cas :
- un partage est monté : la session est occupée par lui (exemple plus bas) ;
- une session sans volume est ouverte, sans doute par le dialogue du Chooser. La commande demande alors de fermer ce dialogue, ou d'utiliser `smb close`. Ce cas a été compilé, mais pas exécuté.

### `smb mount` : monter un partage

```
~ > cat /mnt/Sys*/pw | smb mount 192.168.1.175:1446 temoin -u mamba --password-stdin
mounted: /mnt/temoin
```

Le partage est un volume comme un autre pour Clarice :

```
~ > ls -l /mnt/temoin
--I          0        322 FNDR ERIK 1904-01-01 00:00 Desktop
---          4          0 SIT! SITx 2026-11-03 17:07 Archive.sit
---         25        333 TEXT ttxt 2026-11-03 17:07 Avec-ressources
d--                       ---- ---- 2026-11-03 17:07 Dossier-200/
d--                       ---- ---- 2026-11-03 17:07 Dossier-400/
---         22          0 TEXT ttxt 2026-11-03 17:07 Lisez-moi.txt
d--                       ---- ---- 2026-11-03 17:07 Noms/
---          3          0 JPEG ogle 2026-11-03 17:07 PHOTO.JPG
d--                       ---- ---- 2026-11-03 17:07 Prive/
---      65536          0 TEXT ttxt 2026-11-03 17:07 temoin-64k.txt
---       2352          0 PNTG MPNT 2026-12-15 22:25 Dessin
---          0      19052 APPL ttxt 2026-12-15 22:25 TeachText 1.2
~ > cat /mnt/temoin/Lisez-moi.txt
Fichier temoin Mamba.
```

`smb status` montre alors le volume et la session :

```
~ > smb status
Mamba 0.7.1d16 (2f2c1cf-dirty) is installed.
driver: .Mamba, refnum -13
volume: /mnt/temoin
session: connected
requests: 47 File Manager, 6 SMB
received: 22 bytes, 22 from read-ahead
block: 89256 of 114684 bytes at peak
last file: Lisez-moi.txt, 22 bytes in 0.2 s, 0.1 KB/s
```

Mamba ne monte qu'un partage à la fois. Un second montage est refusé, de même que la liste des partages, avec le statut 1 :

```
~ > smb mount 192.168.1.175:1446 temoin-flux
smb: a share is already mounted; Mamba mounts one share at a
time. Unmount it first (smb umount).
~ > cat /mnt/Sys*/pw | smb shares 192.168.1.175:1446 -u mamba --password-stdin
smb: a share is mounted, and Mamba keeps a single SMB session;
unmount it first (smb umount) to list shares.
```

`--no-reply-check` monte sans vérifier les signatures des réponses du serveur : c'est plus rapide, mais à réserver à un réseau de confiance.

### `smb info` : la session et le dernier fichier lu

`smb info` décrit la session du partage monté : serveur, partage, utilisateur, dialecte SMB négocié, vérification des signatures et durée de la connexion. Il donne aussi le dernier fichier lu sur le volume, avec sa taille et deux mesures de débit :
- **open to close** : de l'ouverture du fichier à sa fermeture, le débit que l'application a obtenu ;
- **in Mamba reads** : le seul temps passé dans les lectures de Mamba, c'est-à-dire le réseau et le client SMB. L'écart entre les deux est le temps que l'application a passé ailleurs, par exemple à écrire une copie sur un autre disque.

Un fichier n'est compté qu'à sa fermeture, et seulement si des octets ont été lus. Les durées viennent de l'horloge du système, au soixantième de seconde : un fichier lu en moins d'une seconde donne un débit approximatif. `VOLUME` est facultatif, puisque Mamba ne monte qu'un partage.

```
~ > smb info
volume:      /mnt/temoin
server:      192.168.1.175:1446
share:       temoin
user:        mamba
dialect:     SMB 2.1
signatures:  replies checked
connected:   53 s
last file:   Lisez-moi.txt, 22 bytes
  open to close  0.2 s, 0.1 KB/s
  in Mamba reads 0.1 s, 0.3 KB/s
```

Ici, le dernier fichier lu est `Lisez-moi.txt`, affiché plus haut par `cat`.

### `smb stats --reset` et `smb trace --clear` : mesurer une opération

`smb stats --reset` remet à zéro les compteurs du client SMB et le dernier fichier lu. Les pics de mémoire et l'état de la session sont conservés. `smb trace --clear` vide le journal des appels. Ensemble, ils isolent une opération : remettre à zéro, la lancer, puis lire `smb info`, `smb stats` et `smb trace`.

```
~ > smb stats --reset
SMB counters reset.
~ > smb trace --clear
Trace log cleared.
```

Lecture du fichier de 64 Ko vers `/dev/null`, où rien n'est écrit : les deux mesures sont proches.

```
~ > cat /mnt/temoin/temoin-64k.txt > /dev/null
~ > smb info
volume:      /mnt/temoin
server:      192.168.1.175:1446
share:       temoin
user:        mamba
dialect:     SMB 2.1
signatures:  replies checked
connected:   1 min 32 s
last file:   temoin-64k.txt, 65536 bytes
  open to close  1.8 s, 36.6 KB/s
  in Mamba reads 1.6 s, 40.0 KB/s
```

Copie du même fichier sur le disque de démarrage : le temps de Mamba ne change pas, mais l'écriture de la copie allonge le temps total.

```
~ > cp /mnt/temoin/temoin-64k.txt copie.txt
~ > smb info
volume:      /mnt/temoin
server:      192.168.1.175:1446
share:       temoin
user:        mamba
dialect:     SMB 2.1
signatures:  replies checked
connected:   2 min 0 s
last file:   temoin-64k.txt, 65536 bytes
  open to close  2.2 s, 28.9 KB/s
  in Mamba reads 1.6 s, 40.9 KB/s
```

Ces débits sont ceux de l'émulateur Snow : ils permettent de comparer deux essais, pas de prévoir ceux d'un vrai Macintosh.

### `smb trace` : derniers appels servis

Le journal des appels du File Manager adressés à Mamba, les plus récents en dernier, 16 par défaut. Le premier nombre compte les appels depuis le démarrage ou depuis `smb trace --clear` ; le journal n'en garde que les 32 derniers. Les colonnes donnent :
- le numéro d'ordre et le trap ;
- `answer`, la réponse de Mamba, ou 1 si l'appel a été passé au File Manager ;
- `result`, le champ `ioResult` du parameter block relevé par le journal ;
- le volume, le numéro de référence et le nom.

```
~ > smb trace -n 6
90 calls logged, 32 kept (capacity 32)
  seq trap answer result  vref   ref name
   84 A207      0      1   -78     0 temoin
   85 A207      0      1   -78     0 temoin
   86 A207      0      1   -78     0 temoin
   87 A207      0      1   -78     0 temoin
   88 A207      0      1   -78     0 temoin
   89 A207      0      1   -78     0 temoin
```

### `smb stats` : statistiques du client SMB

Tous les compteurs du client, utiles pour un rapport de défaut. Ceux-ci sont relevés après la remise à zéro et les deux lectures du fichier de 64 Ko : 131 072 octets reçus. Les compteurs sont définis dans [mamba_api.h](../extension/mamba_api.h) (`MambaSmbStats`).

```
~ > smb stats
session            connected
reply signatures   checked
File Manager calls 100
SMB requests       6
bytes received     131072
read-ahead bytes   131072
longest request    0.7 s
names shortened    0
listings refused   0
Finder Info kept   0
AAPL readdirattr   yes
node evictions     0 (0 file nodes)
ID collisions      0
lazy valences      0
private stack      2456 of 12288 bytes used
libsmb2 block      87996 in use, 89384 at peak, 114684 bytes
memory reserved    126976 bytes
block releases     0
connections lost   0
last network error 0
```

### `smb umount` : démonter

Sans argument, la commande démonte le seul volume de Mamba ; sinon, celui qu'on nomme, avec ou sans `/mnt/`. Le `umount` de Clarice n'accepte que les volumes HFS. Si un fichier du volume est ouvert, par exemple le Desktop du Finder sous MultiFinder, la commande refuse : il faut alors glisser le volume à la corbeille.

```
~ > smb umount
unmounted: /mnt/temoin
```

### `smb mount -s` : monter un serveur enregistré

`-s N` reprend le serveur, le partage et l'utilisateur de l'entrée N de `smb servers`. Le mot de passe se donne de la même façon.

```
~ > cat /mnt/Sys*/pw | smb mount -s 1 --password-stdin
mounted: /mnt/temoin
~ > smb umount /mnt/temoin
unmounted: /mnt/temoin
```

### `smb mount` sans partage : choisir dans la liste

Sans nom de partage, la commande liste les partages et demande un numéro. Elle le lit sur l'entrée standard, à la ligne qui suit le mot de passe, puis monte le partage choisi dans la session de la liste, sans second login. Ici, le numéro 2 a été passé par `echo`, d'où son absence à l'écran :

```
~ > (cat /mnt/Sys*/pw; echo 2) | smb mount 192.168.1.175:1446 -u mamba --password-stdin
  1  temoin
  2  temoin-flux
  3  temoin-ad
Share number: mounted: /mnt/temoin-flux
~ > smb umount
unmounted: /mnt/temoin-flux
```

### Connexion en invité refusée

Sans `-u`, la connexion se fait en invité. Le serveur du banc n'accepte pas d'invité (`map to guest = Never`), et la commande rend le statut 1 :

```
~ > smb mount 192.168.1.175:1446 temoin
smb: the server refused the user name or the password (-5023).
```

### `smb close` : fermer une session sans volume

Une session sans volume est celle d'une liste de partages en cours : entre la liste et le montage, ou tant que le dialogue du Chooser est ouvert. `smb shares` et `smb mount` ferment toujours la leur. Une session sans volume ne reste donc ouverte que si le programme qui l'a ouverte s'est arrêté avant, et elle garde alors la connexion au serveur et la mémoire du client SMB. `smb close` la ferme ; un partage monté n'est jamais touché. La commande n'écrit rien et rend 0, qu'il y ait eu une session ou non.

```
~ > smb close
```

### `smb uninstall` : arrêter Mamba jusqu'au prochain démarrage

`smb uninstall` arrête Mamba sans redémarrer : le Macintosh se comporte comme si l'extension n'avait pas été chargée, mais son code reste en mémoire. Plus aucun partage ne peut être monté, ni par `smb` ni par le Chooser, jusqu'au prochain démarrage. Elle peut servir à écarter Mamba pour vérifier qu'il n'est pas en cause dans un problème. Aucun volume de Mamba ne doit être monté ; sinon, la commande refuse avec `a Mamba volume is mounted; unmount it first.`

```
~ > smb uninstall
Mamba is off until the next restart: no share can be mounted,
from smb or the Chooser. Restart to turn it on again.
~ > smb status
Mamba 0.7.1d16 (2f2c1cf-dirty) is installed.
driver: .Mamba, refnum -13
volume: none mounted
session: none
requests: 153 File Manager, 14 SMB
received: 131072 bytes, 131072 from read-ahead
block: 59384 of 114684 bytes at peak
last network error: -23012
last file: temoin-64k.txt, 65536 bytes in 2.2 s, 28.9 KB/s
~ > cat /mnt/Sys*/pw | smb mount -s 1 --password-stdin
smb: Mamba is off until the next restart (smb uninstall).
```

`smb status` trouve toujours le driver, resté en mémoire. `last network error` garde l'erreur de MacTCP de la connexion en invité refusée plus haut, et `last file` le dernier fichier lu.

### Commande inconnue

Comme la plupart des commandes à sous-commandes, telles que `git` ou `apt`, `smb` nomme la sous-commande qu'il ne connaît pas, rappelle la liste et rend le statut 2 :

```
~ > smb mout
smb: unknown command: mout
Usage: smb [status | info | stats | trace | discover | shares |
            mount | umount | servers | close | uninstall | --help]
```

## Limites

- Le terminal reste figé pendant une connexion, une liste de partages ou une recherche, et Commande-point ne l'interrompt pas.
- La commande n'a été essayée que sous émulation, sur un Macintosh Plus sous System 6.0.8 : ni sur SE/30, ni sous System 7, ni sur matériel.
- Non essayés : `--no-reply-check`, la recherche du sous-réseau sur un réseau réel, un nom de serveur à la place d'une adresse, le refus quand le Chooser liste des partages.

## Licence

Les fichiers de ce dossier sont sous GPL-2.0 ou ultérieure ([LICENSE-GPL-2.0](../../LICENSE-GPL-2.0)), pour être distribués avec Clarice, qui est sous GPL-2.0 seulement.
