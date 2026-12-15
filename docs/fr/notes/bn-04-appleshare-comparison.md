# BN-04 · Comparaison avec AppleShare

[English](../../en/notes/bn-04-appleshare-comparison.md)

Banc : Snow v1.5.0 dans la machine Podman `applehv` (Fedora CoreOS 41, noyau `6.12.13-200.fc41.aarch64`), carte DaynaPORT reliée à une interface tap ; Plus de 4 Mo sous System 6.0.8 en anglais, SE/30 de 8 Mo sous System 6.0.7 en français (copie de l'image de la SE/30 réelle) ; AppleTalk 58, EtherTalk Phase 2 2.5, SCSI/Link 1.2.2, MacTCP 2.0.6 ; Netatalk 4.6.1 (`a4c17ab`) et Samba 4.19.9 sur un même volume ; extension de production `Mamba.bin`, révision de base `d64564e` plus ce changement. Statut : mesuré en émulation, trois passages par machine ; l'essai sur matériel est interrompu, la box Internet ne transmettant pas AppleTalk.

## Objet

Comparer Mamba au poste de travail AppleShare de System 6 sur les mêmes fichiers, dans les mêmes conditions : même Macintosh, même carte réseau, même serveur, mêmes appels du File Manager. Netatalk sert le volume en AFP sur AppleTalk, Samba le sert en SMB2 ; un même programme chronomètre ses lectures sur les deux volumes, montés en même temps.

Sous System 6, AppleShare ne parle AFP que sur AppleTalk, par ASP et ATP : AFP sur TCP n'arrive qu'avec AppleShare Client 3.7, qui demande System 7.1 et Open Transport. Le serveur doit donc être joint en EtherTalk.

## Banc en émulation

Tout se passe dans la machine Podman ; aucune trame n'en sort.

| Élément | Rôle |
| --- | --- |
| Interface tap `snow0` | Lien Ethernet commun, adresses `10.0.0.1/24` et `192.168.1.175/24` : la première est la passerelle du MacTCP de l'image réseau ([NT-01](nt-01-mactcp-under-snow.md)), la seconde le serveur que connaît le MacTCP de la SE/30 réelle (`192.168.1.80`) |
| snow-runner, option `--tap snow0` | Snow relie sa carte DaynaPORT à `snow0` par son mode `TapBridge`, propre à Linux, qui transmet aussi le multicast auquel le Macintosh s'abonne ; le NAT de Snow, employé jusqu'ici, ne transporte que l'IP |
| Conteneur `mamba-afp` | `atalkd` sur `snow0`, sans seed, puis `afpd` : serveur « Mamba-AFP », volume « Banc » en lecture seule, accès invité |
| Conteneur `mamba-smb` | Samba sur le port 445 de la machine, partage `banc` en lecture seule, compte `mamba` ou invité ([CH-07](ch-07-guest-login.md)), signature non exigée |
| Volume `mamba-banc` | Les fichiers du banc, servis par les deux serveurs |

La pile DDP de Linux ne fonctionne que dans l'espace de noms réseau initial : `mamba-afp` et snow-runner tournent en `--network host`. Fedora CoreOS ne livrant pas le module `appletalk`, `run.sh` charge celui du paquet `kernel-modules-extra` de la même construction du noyau (Koji de Fedora, signé par Fedora), sans rien installer dans la machine. Snow n'ouvre `snow0` qu'avec l'étiquetage SELinux désactivé pour son conteneur (`--security-opt label=disable`) : sinon, `Permission denied`.

**Fichiers du banc**, à la racine du volume :

| Fichier | Contenu | cksum |
| --- | --- | --- |
| `Banc-1Mo` | 1 048 576 octets, la ligne « Mamba banc 0123456789abcdef » répétée | `2100622641 1048576` |
| `Banc-8Mo` | 8 388 608 octets, même motif | `1130008226 8388608` |
| `Dossier-200` | 200 fichiers « Fichier-1 » à « Fichier-200 », une ligne chacun | |

Samba lit les Finder Info et les resource forks que Netatalk enregistre (`fruit:metadata = netatalk`, `fruit:resource = file`).

**EtherTalk et PRAM.** LocalTalk ne se charge pas sous Snow, et le tableau de bord Network refuse alors de s'ouvrir : le lien AppleTalk se choisit dans la PRAM, en `$E0`–`$E3`, l'ID de la ressource `atlk` dans l'octet de poids faible (NT-01).

| Machine émulée | `$E0`–`$E3` | Constaté |
| --- | --- | --- |
| Plus | `00 00 00 0A` | La carte s'active et s'abonne à `09:00:07:FF:FF:FF` |
| SE/30 | `00 00 00 0A` | « An error occurred while trying to start up your AppleTalk connection », repli sur LocalTalk |
| SE/30 | `80 00 00 0A` ou `FF 00 00 0A` | La carte s'active et s'abonne ; `09`, `0E` ou `0F` en `$E0` échouent comme `00` |

Sur la SE/30, le bit de poids fort de `$E0` semble désigner le driver `.ENET0` de la carte SCSI, que le tableau de bord présente comme « EtherTalk Alternative » ; c'est une déduction de ces essais, non documentée. La ROM de la SE/30 réinitialise la PRAM venue du Plus (signature `NuMc` absente) : la SE/30 a donc sa propre PRAM, enregistrée par un premier passage puis corrigée en `$E0`–`$E3`.

**Mesure.** MambaTest a un mode de banc, déclenché par le fichier « Mamba Bench » du System Folder ([bench_mode.c](../../../src/test_app/bench_mode.c)). Il monte le partage `banc` par l'extension, puis, sur chaque volume qui contient `Banc-1Mo`, chronomètre en ticks de temps émulé : la liste de `Dossier-200` par `PBGetCatInfo` indexé, la lecture complète de `Banc-1Mo` par `FSRead` de 4 Ko puis de 64 Ko, et celle de `Banc-8Mo` par `FSRead` de 64 Ko, chaque lecture contrôlée par son cksum. Une dernière lecture de `Banc-1Mo` par `PBRead` asynchrones de 64 Ko compte les tours d'une boucle pendant chaque lecture, rapportés à la même boucle tournant à vide pendant 120 ticks : c'est la part du processeur laissée à l'application pendant le transfert. Avant de lancer MambaTest, les clics du banc montent « Banc » depuis le Chooser, en invité.

**Commandes.**

```bash
scripts/netatalk/run.sh start-emulated
```

Construction de snow-runner pour Linux, une fois, dans un conteneur Rust de la machine :

```bash
podman run --rm -v "$PWD":"$PWD" -w "$PWD/tools/snow-runner" -e CARGO_TARGET_DIR="$PWD/build/snow-runner-linux" docker.io/library/rust:1.95-bookworm cargo build --release --features tap
```

Plus, image réseau de NT-01 :

```bash
MAMBA_MACHINE=Plus MAMBA_SECONDS=560 scripts/netatalk/snow-bench.sh --drag 20,9,40,123,26000 --click 100,88,38000 --click 280,88,60000 --click 330,178,63000 --click 142,129,70000 --click 390,258,72000 --click 336,258,84000 --click 70,47,92000 --double-click 472,52,98000 --double-click 112,105,115000
```

SE/30, image de la SE/30 réelle copiée dans `build/netatalk/se30-607fr.hda`, hors Git :

```bash
MAMBA_IMAGE=build/netatalk/se30-607fr.hda MAMBA_HOST_IP=192.168.1.175 MAMBA_SECONDS=560 scripts/netatalk/snow-bench.sh --drag 20,9,40,171,45000 --click 65,92,55000 --click 240,92,66000 --click 293,184,68000 --click 142,129,74000 --click 390,258,76000 --click 325,254,88000 --click 33,52,95000 --double-click 474,52,100000 --double-click 112,160,115000
```

Les clics ouvrent le Chooser, choisissent AppleShare, le serveur, l'accès invité et le volume, ferment le Chooser, ouvrent le disque de démarrage puis MambaTest. Code de sortie 0 et 10 contrôles sur 10 pour chacun des six passages.

## Résultats

Ticks de temps émulé (1/60 s), trois passages ; le débit est celui du passage médian.

**Plus, 8 MHz :**

| Mesure | AppleShare | Mamba |
| --- | --- | --- |
| Liste de `Dossier-200` | 59, 62, 68 | 125, 125, 125 |
| `Banc-1Mo` par 4 Ko | 5 259 à 5 273, 11 Ko/s | 5 575 à 5 605, 10 Ko/s |
| `Banc-1Mo` par 64 Ko | 4 466 à 4 470, 13 Ko/s | 5 251 à 5 261, 11 Ko/s |
| `Banc-8Mo` par 64 Ko | 35 668 à 35 728, 13,8 Ko/s | 42 083 à 42 109, 11,9 Ko/s |

**SE/30, 16 MHz :**

| Mesure | AppleShare | Mamba |
| --- | --- | --- |
| Liste de `Dossier-200` | 18, 18, 18 | 28, 28, 28 |
| `Banc-1Mo` par 4 Ko | 1 134 à 1 135, 54 Ko/s | 1 095 à 1 098, 56 Ko/s |
| `Banc-1Mo` par 64 Ko | 1 110 à 1 112, 55 Ko/s | 1 089 à 1 090, 56 Ko/s |
| `Banc-8Mo` par 64 Ko | 8 796 à 8 807, 55,8 Ko/s | 8 657 à 8 662, 56,7 Ko/s |

## Requêtes échangées

Capture de la carte DaynaPORT (`--pcap`) pendant le premier passage de la SE/30, dépouillée par commande :

| Opération | AppleShare | Mamba |
| --- | --- | --- |
| Liste de `Dossier-200` | 16 FPEnumerate, 15 672 octets de réponse | 3 QUERY_DIRECTORY, 26 177 octets de réponse |
| Lectures de `Banc-1Mo` (deux fois) et `Banc-8Mo`, 10 Mo | 2 419 FPRead, 4 335 octets en moyenne | 320 READ de 32 Ko au plus |

Chaque FPEnumerate d'AppleShare demande 64 entrées mais limite la réponse à 1 152 octets, soit deux paquets ATP : le serveur y loge 14 entrées complètes (attributs, dates, Finder Info, nom long, numéro de fichier, longueurs des forks), environ 78 octets par entrée. Mamba demande `FileIdBothDirectoryInformation` (classe 37) avec l'extension AAPL, qui porte les Finder Info dans le champ du nom court : environ 131 octets par entrée, nom en UTF-16 compris.

Les formats d'AFP, d'ASP et d'ATP sont décrits dans *Inside AppleTalk* (2e édition, 1990) et dans les notes techniques d'AFP, transcrites en Markdown par le projet [Inside-AppleTalk](https://github.com/ObsoleteMadness/Inside-AppleTalk) ([site](https://obsoletemadness.github.io/Inside-AppleTalk/)). Les chiffres ci-dessus viennent de la capture, non de ces documents.

## Processeur laissé à l'application

Lecture asynchrone de `Banc-1Mo` par blocs de 64 Ko, trois passages par machine, révision de MambaTest à 12 contrôles (12 sur 12 à chaque passage) :

| Machine émulée | AppleShare | Mamba |
| --- | --- | --- |
| SE/30 (10 860 tours de boucle par tick à vide) | 1 105 à 1 108 ticks, 11 % du processeur | 1 089 à 1 090 ticks, 0 % |
| Plus (2 469 à 2 478 tours par tick à vide) | 4 450 à 4 468 ticks, 3,8 à 3,9 % | 5 254 à 5 258 ticks, 0 % |

AppleShare rend la main pendant le transfert ; même ainsi, recevoir à 55 Ko/s occupe 89 % du processeur de la SE/30 émulée. Mamba sert une requête asynchrone du volume SMB jusqu'au bout pendant l'appel du hook ([Appels asynchrones](../how-it-works/asynchronous-calls.md)) : la boucle ne tourne jamais. Ce 0 % mesure ce blocage, non le calcul de Mamba, dont une part est de l'attente de MacTCP.

## Liste avec une autre classe d'information

Pour alléger la liste, un essai a forcé le repli existant de Mamba, sans extension AAPL : QUERY_DIRECTORY en classe 38 (`FileIdFullDirectoryInformation`, sans le champ du nom court), puis Finder Info et longueur de la resource fork lues fichier par fichier, par lots de 8. Même banc, SE/30 émulée, trois passages, 10 contrôles sur 10 :

| Liste de `Dossier-200` | Ticks | QUERY_DIRECTORY | Réponses dans l'intervalle |
| --- | --- | --- | --- |
| Classe 37 avec AAPL (retenue) | 28, 28, 28 | 26 049 octets, 127,8 par entrée | 6 réponses, 26 489 octets |
| Classe 38 et métadonnées par lots | 451, 467, 475 | 21 201 octets, 103,8 par entrée | 1 006 réponses, 103 241 octets |

Seule la classe 37 a la place des Finder Info que Samba y range par AAPL ; sans elle, les 402 CREATE, 200 READ et 401 CLOSE des métadonnées coûtent seize fois le temps de la liste. La modification d'essai n'est pas gardée. L'écart restant avec AFP tient à l'en-tête fixe de 104 octets de la classe 37 et au nom en UTF-16 aligné sur 8 octets ; aucune classe SMB2 qui porte les Finder Info n'est plus courte.

## Enseignements

- **Liste d'un dossier.** Sur la SE/30 émulée, le rapport des temps (28 et 18 ticks) suit celui des octets reçus (26 177 et 15 672) : la liste coûte surtout le volume transmis, et le format d'entrée de SMB2 est plus lourd que celui d'AFP. Aucune classe plus courte ne convient (section précédente).
- **Lecture sur la SE/30.** Les deux clients lisent à 55 ou 56 Ko/s, alors qu'AppleShare envoie des requêtes de 4,3 Ko une par une et Mamba des requêtes de 32 Ko. Un même plafond pour des requêtes si différentes désigne le chemin émulé, carte DaynaPORT de Snow et interface tap, plutôt que le protocole : sur ce banc, la SE/30 ne départage pas les deux clients en lecture. Sur la SE/30 réelle, Fetch reçoit environ 88 Ko/s ([SM-11](sm-11-read-throughput.md)) : le plafond du matériel est plus haut.
- **Plafond de lecture.** AppleShare n'a plus que 11 % du processeur à 55 Ko/s : le plafond commun est surtout du calcul, dont une part revient au driver SCSI/Link, qui reçoit chaque octet par le bus SCSI ; ce que coûte le driver seul n'est pas mesuré.
- **Lecture sur le Plus.** Le processeur limite : Mamba met 18 % de temps de plus qu'AppleShare sur `Banc-8Mo`. Le client SMB, avec libsmb2, demande plus de calcul par octet que le client AFP d'AppleShare.

## Limites

- Ticks de temps émulé : Snow reproduit le processeur, pas les temps de la carte DaynaPORT réelle ni du BlueSCSI.
- Les deux systèmes diffèrent : 6.0.8 en anglais sur le Plus, 6.0.7 en français sur la SE/30. La comparaison vaut à l'intérieur d'une machine.
- Le Samba de ce banc n'exige pas la signature ; avec le partage de macOS, qui l'exige, Mamba calcule en plus un HMAC-SHA256 par message (SM-11).
- Le `FSRead` de MambaTest n'est pas la copie du Finder, dont la taille des lectures n'est pas relevée.

## Essai sur matériel

Un premier montage visait la SE/30 réelle, reliée en Wi-Fi par son BlueSCSI. Il est interrompu ; ce qui a été établi reste utile pour le reprendre.

- **Serveur.** Mêmes conteneurs, `mamba-afp` sur une interface tap `atalk0` qui prend l'adresse Ethernet de la carte Wi-Fi de l'hôte. [ethertalk-bridge.py](../../../scripts/ethertalk-bridge.py) lit et écrit les trames AppleTalk sur `en0` par BPF, avec `sudo`, et les échange avec [tap-bridge.py](../../../scripts/netatalk/tap-bridge.py) par `podman exec -i`. Le pont abonne `en0` à `09:00:07:FF:FF:FF` pendant qu'il tourne. Samba est joint par [tcp-relay.py](../../../scripts/tcp-relay.py) sur le port 2446 de l'hôte. Commandes : `scripts/netatalk/run.sh start`, `bridge`, `relay`.
- **SE/30.** Le DaynaPORT Installer pose AppleTalk 58, Network et EtherTalk Phase 2 ; « EtherTalk Alternative » est l'icône du driver `.ENET0`. Le choix a d'abord échoué comme sous Snow, puis a tenu après plusieurs redémarrages.
- **Constaté.** Avec `Debug=1` (préréglage `System=Mac`, le préréglage `MacPlus` interdisant le journal détaillé), le BlueSCSI montre que la SE/30 lui confie environ une recherche NBP de 56 octets par seconde (2 173 commandes WRITE), transmises au Wi-Fi sans erreur. Aucune n'arrive à l'hôte, qui reçoit pourtant l'IP et les broadcasts de la SE/30, même abonné au multicast AppleTalk. La box Internet ne propose aucun réglage de multicast ou d'isolation : elle est la cause la plus probable, sans preuve directe.

## Révisions

| Date | Révision |
| --- | --- |
| 21 octobre 2026 | Rédaction : serveur de comparaison, pont EtherTalk, protocole de mesure. |
| 21 octobre 2026 | Essai sur matériel interrompu (multicast AppleTalk perdu entre le BlueSCSI et l'hôte) ; banc en émulation sous Snow avec interface tap, PRAM de la SE/30, mesures sur Plus et SE/30, capture des requêtes ; processeur laissé à l'application, liste en classe 38 essayée et écartée. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
| 3 novembre 2026 | Noms de machine, de compte et de box Internet anonymisés. |
| 15 décembre 2026 | Source ajoutée pour les formats d'AFP, d'ASP et d'ATP : transcription d'*Inside AppleTalk* par le projet Inside-AppleTalk. |
