# Banc d'essai

[English](../../en/contributing/test-bench.md)

Mamba s'essaie dans l'émulateur Snow, piloté sans fenêtre, sur un Macintosh Plus ou une SE/30 émulés au niveau matériel. Cette page décrit les éléments du banc, les scripts qui l'automatisent, la lecture des résultats et les pièges connus. Le banc ne remplace pas les mesures sur matériel, qui restent à faire.

## Éléments

| Élément | Emplacement et version | Rôle |
| --- | --- | --- |
| Snow | révision `85608d8` de la branche principale, cœur `snow_core` ([BN-05](../notes/bn-05-snow-main-branch.md)) | Émulation du Plus, du SE, de la SE/30 et du LC, avec les erreurs d'adresse du 68000, une carte DaynaPORT en NAT et l'historique des traps |
| snow-runner | [tools/snow-runner](../../../tools/snow-runner/README.md), binaire dans `build/snow-runner/release/` | Exécutant sans fenêtre : disques, réseau, clics, captures, vidages mémoire |
| Rust | 1.95.0, dans `~/.cargo` | Construction de snow-runner ; préfixer `PATH="$HOME/.cargo/bin:$PATH"` |
| ROM | `~/Documents/MacEmulator/ROMs/Old_World_Mac_Roms/` | Plus v3 `4D1F8172`, SE/30 `97221136` (avec la ROM vidéo `se30-video.rom`), LC `350EACF0` |
| Image System 6.0.8 | `/Applications/Mini vMac/boot608.hda` | Image de référence, jamais attachée directement |
| Images 6.0.7, 7.0.1 et 7.5.3 | `build/snow/systemes/` | Volumes d'[Infinite Mac](https://github.com/mihaip/infinite-mac), enveloppés dans une carte de partitions |
| Image réseau | `build/snow/reseau/system608-reseau.hda`, PRAM `pram-reseau.bin` | System 6.0.8 avec DaynaPORT SCSI/Link 1.2.2, AppleTalk et MacTCP 2.0.6 configuré |
| Images réseau de System 7 | `build/snow/reseau/se30-701-enet.hda` et `se30-753-ot.hda`, PRAM `pram-se30-701.bin` et `pram-se30-753.bin` | 7.0.1 avec MacTCP, 7.5.3 avec Open Transport, driver DaynaPORT ajouté au System ([NT-03](../notes/nt-03-system-7-network.md)) ; choisies par `MAMBA_NETWORK_IMAGE` et `MAMBA_NETWORK_PRAM` |
| Mémoire émulée | — | Plus : 4 Mo ; SE/30 : 8 Mo, valeur de Snow pour ce modèle ; une autre taille admise par le modèle avec l'option `--ram` de snow-runner (1, 2 ou 4 Mo pour un Plus) |
| Podman | 5.4.1 | Conteneur du Samba témoin |

Les ROM, les images système, MacTCP et le driver DaynaPORT sont fournis par l'utilisateur et restent hors Git. La préparation de l'image réseau est décrite dans la note [MacTCP sous Snow](../notes/nt-01-mactcp-under-snow.md).

## Reconstruire ce qui est hors Git

`build/` et `reference/` sont ignorés par Git et se reconstruisent ainsi :

```bash
git submodule update --init
```

```bash
cd tools/snow-runner && PATH="$HOME/.cargo/bin:$PATH" cargo build --release
```

```bash
python3 -I scripts/partition-image.py "/Applications/Mini vMac/boot608.hda" "build/snow/systemes/System 6.0.7 HD.dsk" build/snow/systemes/system6.0.7.hda
```

```bash
scripts/fetch-reference.sh libsmb2
```

L'image de base du banc, `build/snow/base/system608-mamba.img`, est `boot608.hda` sans l'extension Responder, qui bloque le démarrage sur une demande de nom, et sans les pilotes d'imprimante LaserWriter, Personal LaserWriter SC, LQ ImageWriter et LQ AppleTalk ImageWriter : ce volume de 2 Mo n'a sinon plus la place de MambaTest et de MambaTrace ([SM-14](../notes/sm-14-libsmb2-7.md)). `snow-bench.sh` la dérive au premier usage ; supprimer l'image de base la fait dériver de nouveau. Le script s'arrête si la copie d'une application, d'une extension ou d'un fichier de réglage échoue.

## Essai simple

```bash
scripts/snow-bench.sh
```

[snow-bench.sh](../../../scripts/snow-bench.sh) reconstruit MambaTest, copie l'image de base, installe MambaTest à la place du Finder, démarre le Macintosh émulé sans fenêtre et affiche ce que MambaTest écrit sur le port modem, jusqu'au marqueur `MAMBA-END`. Les options supplémentaires passent à snow-runner.

| Variable | Effet |
| --- | --- |
| `MAMBA_ROM` | ROM employée ; Plus v3 par défaut |
| `MAMBA_SYSTEM` | Image système de départ |
| `MAMBA_EXTENSIONS` | Extensions MacBinary copiées dans le System Folder, séparées par des virgules |
| `MAMBA_APPLICATIONS` | Applications MacBinary copiées à la racine |
| `MAMBA_REMOVE` | Fichiers retirés du System Folder de la copie, par exemple `AppleShare` |
| `MAMBA_HOST`, `MAMBA_ACCOUNT`, `MAMBA_CONNECT` | Contenu des fichiers « Mamba Host », « Mamba Account » et « Mamba Connect » |
| `MAMBA_LOOP` | Nombre N laissé dans le fichier « Mamba Loop » : MambaTest connecte le client résident, démonte le volume et attend la libération du bloc, N fois, puis éteint le Macintosh |
| `MAMBA_SECONDS` | Durée maximale de l'essai |

L'argument `--finder` garde le vrai Finder ; l'essai dure alors `MAMBA_SECONDS` secondes.

## Rapport de MambaTest

MambaTest écrit son rapport sur le port modem, entre `MAMBA-BEGIN` et `MAMBA-END` : l'environnement (machine, mémoire, volumes, drives, drivers), une ligne `PASS` ou `FAIL` par contrôle, puis `summary RAM volume: …` et `summary total: …`, et enfin le trace log de MambaTrace. Les groupes d'essais sont énumérés dans [tests.h](../../../src/test_app/tests.h). Les essais réseau passent avant ceux du volume en mémoire, qui se terminent par la désinstallation de l'extension.

## Matrice des systèmes

```bash
scripts/snow-matrix.sh
```

[snow-matrix.sh](../../../scripts/snow-matrix.sh) joue MambaTest sur Plus et SE/30, sous 6.0.8, 6.0.7 et 7.0.1, AppleShare présent, et affiche le résumé de chaque case ; les rapports complets restent dans `build/snow/matrix/`. Elle n'exerce pas le réseau.

## Banc réseau

```bash
scripts/network-bench.sh
```

[network-bench.sh](../../../scripts/network-bench.sh) prépare l'environnement réseau, lance MambaTest sur l'image réseau, puis arrête tout ce qu'il a démarré :

- les serveurs d'essai de [test-servers.py](../../../scripts/test-servers.py), un comportement par port : écho, écho fragmenté, serveur muet, fermeture, refus, envoi en masse ;
- le Samba témoin, dans un conteneur Podman (`scripts/samba.sh start`), publié sur `127.0.0.1:1445`, avec un compte de test créé dans `build/samba/test.env`, jamais versionné. Il porte trois partages : `temoin` (`vfs_fruit` et AAPL), `temoin-flux` (flux nommés sans AAPL) et `temoin-ad` (sans flux nommés, fichiers AppleDouble). Pour le banc de découverte, il lance aussi `nmbd` (NBNS, port UDP 137 publié sur `127.0.0.1:1137`) et Avahi (mDNS, port 5353 publié sur `127.0.0.1:15353`) ([CH-03](../notes/ch-03-shares-and-discovery.md)) ;
- le relais [tcp-relay.py](../../../scripts/tcp-relay.py), qui rend ce Samba joignable depuis le Macintosh émulé. Son port de contrôle simule une perte réseau : « c » coupe les connexions, « m » les rend muettes.

| Variable | Effet |
| --- | --- |
| `MAMBA_MACHINE` | `Plus` par défaut, `SE30`, `LC` ou `LC475` (carte Ethernet PDS, [BN-06](../notes/bn-06-lc475-mac-os-8-1.md)) |
| `MAMBA_INIT` | Extension installée : `build/retro68/MambaTrace.bin` par défaut, `build/retro68/Mamba.bin` pour le profil de production |
| `MAMBA_FINDER` | `1` : vrai Finder, MambaTest à la racine en mode connexion |
| `MAMBA_HOST_IP` | Adresse de l'hôte vue par le NAT de Snow, si la détection automatique échoue |
| `MAMBA_NO_SAMBA` | `1` : sans Samba |
| `MAMBA_SMB_PORT` | Avec `MAMBA_NO_SAMBA=1` : port d'un autre serveur SMB de l'hôte, `445` pour le partage de fichiers de macOS |
| `MAMBA_SMB_ACCOUNT` | Fichier définissant `MAMBA_SMB_USER` et `MAMBA_SMB_PASSWORD`, jamais versionné ; `build/samba/test.env` par défaut |
| `MAMBA_SHARE` | Partage monté en mode connexion, laissé dans le fichier « Mamba Share » du System Folder ; `temoin` par défaut |
| `MAMBA_DATETIME` | Horloge du Macintosh émulé, fixe par défaut |
| `MAMBA_CHOOSER` | `1` : vrai Finder, extension et entrée du Chooser, sans MambaTest ; la connexion est saisie dans le Chooser par les clics et frappes du banc ([CH-02](../notes/ch-02-chooser-connection.md)) |
| `MAMBA_DISCOVERY` | Cibles de la découverte du Chooser, `adresse port mdns|nbns` séparées par des virgules, posées dans le fichier « Mamba Discovery » ; sous Snow, le sous-réseau du Macintosh est celui du NAT ([CH-04](../notes/ch-04-server-discovery.md)) |

> Le relais rend le Samba témoin joignable depuis le réseau local. Il n'est actif que pendant l'essai ; ne pas le laisser tourner.

## Comparaison avec AppleShare

[scripts/netatalk/run.sh](../../../scripts/netatalk/run.sh) sert les mêmes fichiers en AFP sur AppleTalk (Netatalk) et en SMB2 (Samba), depuis la machine Podman. AppleShare ne parlant qu'AppleTalk sous System 6, le banc relie la carte DaynaPORT au serveur par une interface tap :

- **en émulation**, `run.sh start-emulated` puis [snow-bench.sh](../../../scripts/netatalk/snow-bench.sh) : Snow tourne dans la machine Podman, construit avec `--features tap`, et sa carte rejoint Netatalk et Samba sur l'interface `snow0` ; MambaTest, en mode banc, chronomètre les mêmes lectures sur les deux volumes ;
- **sur matériel**, `run.sh start`, `bridge` et `relay` : un pont, [ethertalk-bridge.py](../../../scripts/ethertalk-bridge.py), relie le Wi-Fi de l'hôte à une interface tap de la machine ; il demande le mot de passe d'administrateur (BPF). Cet essai est interrompu, la box Internet ne transmettant pas AppleTalk.

Montage, commandes, résultats et limites : [BN-04](../notes/bn-04-appleshare-comparison.md).

> Le pont et le relais rendent ces serveurs joignables depuis le réseau local. Ils ne tournent que pendant l'essai.

## Essais dans le vrai Finder

Avec `--finder` ou `MAMBA_FINDER=1`, snow-runner pilote l'interface à des instants de temps émulé : `--click X,Y,MS`, `--double-click X,Y,MS`, `--drag X1,Y1,X2,Y2,MS`, `--keys MS,SÉQUENCE`, et photographie l'écran avec `--screenshot-at MS`. TeachText 1.2 et MacPaint 1.5 servent d'applications tierces ; ils sont extraits dans `build/snow/applications/` depuis l'image MacPack de l'utilisateur et installés à la racine du disque de démarrage par `MAMBA_APPLICATIONS`. Lorsque `build/snow/applications/TeachText-1.2.bin` existe, `samba-start` copie aussi TeachText sur le partage `temoin` ([share-application.py](../../../scripts/samba/share-application.py)). Les commandes des essais dans le Finder et les coordonnées des icônes figurent dans la note [FN-04](../notes/fn-04-document-types-and-applications.md) ; elles dépendent du contenu du disque de démarrage et de la racine du partage. Les essais sur le partage de fichiers de macOS et leur compte de test sont décrits dans la note [SM-09](../notes/sm-09-macos-file-sharing.md).

## Lire le trace log et la mémoire

Le trace log de MambaTrace garde les appels reçus par le hook. Il se vide en fin d'essai et se décode ainsi :

```bash
scripts/snow-bench.sh --finder --dump-deref 3F2,-4,41D0
```

```bash
LC_ALL=C python3 -I scripts/trace-log.py build/snow/bench/run/memoire-deref-0003F2.bin
```

[ram-volume-forks.py](../../../scripts/ram-volume-forks.py) reconstruit les forks du volume en mémoire à partir de vidages `--dump`, dont les adresses figurent dans l'en-tête du trace log. [list-resources.py](../../../scripts/list-resources.py) liste les ressources d'un fichier MacBinary.

## Pièges

- **Images disque.** Snow écrit dans les images SCSI par `mmap` : snow-runner n'attache que des copies. Ne jamais modifier une image ouverte par un émulateur.
- **hfsutils** garde son volume courant dans `$HOME/.hcwd` : les scripts lancent `hmount` avec `HOME` pointé vers un dossier de `build/`. `hls` rend 0 même pour un chemin absent.
- **Révision de Snow.** snow-runner est épinglé sur une révision de la branche principale de Snow, non publiée, dans `Cargo.toml` et `Cargo.lock`. Snow v1.6.0 ne convient pas : sa carte DaynaPORT n'est pas trouvée par le driver (`.ENET0` err −1). v1.5.0 perd parfois la fin d'une réponse dans son NAT ([SM-11](../notes/sm-11-read-throughput.md)). Les deux défauts sont décrits dans [BN-05](../notes/bn-05-snow-main-branch.md).
- **Réseau sous Snow.** AppleTalk ne se charge pas sur LocalTalk : la PRAM doit désigner EtherTalk (`$E0`–`$E3` = `00 00 00 0A` sur le Plus, `80 00 00 0A` sur la SE/30, [BN-04](../notes/bn-04-appleshare-comparison.md)), et `--pram` la conserve. La ROM de la SE/30 réinitialise une PRAM venue du Plus : `MAMBA_MACHINE=SE30` se donne avec `MAMBA_NETWORK_IMAGE` et `MAMBA_NETWORK_PRAM`. MacTCP traite `127.0.0.1` comme son propre bouclage : viser l'adresse réelle de l'hôte, avec la passerelle `10.0.0.1`.
- **NAT de Snow et ports réutilisés.** Le NAT garde une connexion TCP fermée 45 secondes, en temps de l'hôte, et ignore pendant ce délai un SYN qui reprend les mêmes adresses et ports ; MacTCP échoue alors en `openFailed`, que MambaTest affiche `err=-36 result=-111`, alors qu'un mot de passe refusé s'affiche `err=-5023`. Une capture (`--pcap`), lue par [pcap-smb-check.py](../../../scripts/pcap-smb-check.py), montre l'ouverture TCP sans réponse ([SM-10](../notes/sm-10-intermittent-connection-refusal.md)).
- **Durées.** Le NAT de Snow v1.5.0 retardait chaque acquittement d'environ 200 ms, valeur non remesurée sur la révision actuelle, et l'émulation tourne environ neuf fois plus vite que le matériel : les durées ne valent que pour comparer deux essais.
- **SE/30.** Une lecture à une adresse non initialisée passe sur le Plus, qui replie les adresses sur 24 bits, mais provoque un bus error sur la SE/30. Les instants de snow-runner sont en millisecondes émulées, converties selon le modèle.
- **Mini vMac** n'émule pas, d'après ses sources, les erreurs d'adresse du 68000 : les défauts d'alignement ne s'y voient pas.
- **Avertissements de Snow.** Une instruction illégale en ROM (`$00400594`) et un registre du SCC non implémenté sont signalés au démarrage, sans effet constaté.
- **Coordonnées.** Les positions des clics dépendent du contenu du partage ; un élément ajouté au Samba témoin peut décaler les icônes visées.


## Notes

- [BN-01 · Banc Snow et diagnostic MambaTest](../notes/bn-01-snow-bench-and-diagnostic.md)
- [BN-02 · Autres systèmes et SE/30](../notes/bn-02-other-systems-and-se30.md)
- [BN-03 · Réorganisation du code en anglais](../notes/bn-03-english-reorganisation.md)
- [BN-04 · Comparaison avec AppleShare](../notes/bn-04-appleshare-comparison.md)
- [BN-05 · Passage à la branche principale de Snow](../notes/bn-05-snow-main-branch.md)
- [BN-06 · LC 475 sous Mac OS 8.1](../notes/bn-06-lc475-mac-os-8-1.md)
