# Mamba

[English](README.md)

![Icône de Mamba](assets/icon/mamba.svg)

Mamba est un client SMB2/3 natif pour le Macintosh classique. Cette extension System 6 monte un partage de fichiers SMB comme un volume du Finder : le partage apparaît sur le bureau à côté du disque de démarrage, et les applications ouvrent ses documents par les appels ordinaires du File Manager. Le Macintosh dialogue directement avec le serveur, par MacTCP, sans passerelle ni serveur de traduction.

Mamba repose sur [libsmb2](https://github.com/sahlberg/libsmb2), la bibliothèque cliente SMB2/3 de Ronnie Sahlberg, qui implémente le protocole : négociation, authentification NTLMv2, signature et chaque requête au serveur passent par elle. Mamba la compile pour le 68000 avec quatre petits patches ([patches/libsmb2](patches/libsmb2)), lui fournit un transport MacTCP et sa mémoire, et fait de ses réponses un volume du Finder.

Cibles : Macintosh Plus (68000, 8 MHz) et Mac SE/30, sous **System 6.0.8** ; System 6.0.7 et 7.0.1 servent de contrôle, et System 7.5.3 est essayé avec Open Transport.

## Pourquoi Mamba

Votre Macintosh classique ouvre les dossiers partagés d'un Mac d'aujourd'hui, comme un disque de plus sur son bureau, sans passerelle, sans AppleTalk, à travers une box internet ordinaire.

- **Une disquette en quelques secondes.** Testé en conditions réelles sur un Mac SE/30 relié en Wi-Fi par un BlueSCSI émulant une carte DaynaPORT : le contenu d'une disquette de 1,4 Mo arrive en 12 secondes environ, soit environ 115 Ko/s, quand Fetch plafonne à 88 Ko/s en FTP sur la même machine ([SM-13](docs/fr/notes/sm-13-unchecked-replies.md)). Ce débit est celui d'un réseau de confiance, case « Speed over safety » cochée.
- **Les Macs des années 80 et 90 retrouvent ceux d'aujourd'hui.** Le partage de fichiers de macOS 15 et Samba sont essayés, en émulation comme sur le Mac SE/30 réel.
- **Là où AppleTalk ne passe plus.** Les box et bornes Wi-Fi d'aujourd'hui ne transmettent pas toujours AppleTalk : sur le réseau du banc, AppleShare n'a jamais vu son serveur à travers la box ([BN-04](docs/fr/notes/bn-04-appleshare-comparison.md)). Mamba n'a besoin que de TCP/IP.
- **Rien à installer côté serveur.** Mamba parle directement SMB : ni Netatalk, ni Raspberry Pi en passerelle. Le partage de fichiers d'un Mac ou un serveur Samba suffit.
- **Comme AppleShare.** Le Chooser cherche les serveurs, demande l'utilisateur et le mot de passe, et le partage apparaît sur le bureau. Types, créateurs et resource forks sont préservés : les applications d'époque ouvrent leurs documents.
- **Un seul fichier, une disquette.** `Mamba.dsk` contient le fichier « Mamba » : le glisser dans le System Folder et redémarrer.

Le volume est pour l'instant en lecture seule ; sur un Mac Plus, le débit est bien plus limité par le processeur.

## Guide d'utilisation

Mamba se distribue sur une disquette, `Mamba.dsk`, à télécharger depuis les [releases](https://github.com/jpep-in/mamba/releases) ([notes de version](docs/fr/release-notes.md)), qui contient le fichier « Mamba » : l'extension et son entrée dans le Chooser. Il demande MacTCP, ou Open Transport sous System 7.5, déjà en état de marche avec une carte Ethernet. Pour un BlueSCSI en Wi-Fi, un installeur complet pose aussi MacTCP, EtherTalk, le driver DaynaPORT et le desk accessory Wi-Fi, avec les Network Software Installer d'Apple sur le même disque ([guide](docs/fr/user-guide.md#avec-linstalleur-complet)). Après installation, la connexion se fait dans le Chooser : choisir « Mamba », un serveur, puis un partage, qui apparaît sur le bureau comme un disque. La disquette et l'installeur complet sont publiés sur la page [Releases](https://github.com/jpep-in/mamba/releases).

![Le Chooser de System 6 avec l'entrée Mamba et un serveur enregistré ; le partage « temoin » est monté sur le bureau](docs/images/chooser-servers.png)

Le [guide d'utilisation](docs/fr/user-guide.md) décrit la configuration requise, la préparation du réseau, l'installation, la connexion, l'emploi du volume dans le Finder et la résolution des problèmes.

## État

Mamba est en développement. Le volume est **en lecture seule**. La plupart des résultats sont obtenus en émulation (Snow, Mac Plus et Mac SE/30) ; les premiers essais sur matériel l'ont été sur un Mac SE/30 réel avec un BlueSCSI en DaynaPORT Wi-Fi.

- Un partage SMB, Samba ou partage de fichiers de macOS, se monte depuis le Chooser comme un volume du Finder. Le Finder en ouvre les dossiers, et les applications y lisent leurs documents.
- L'entrée du Chooser cherche les serveurs du réseau (Bonjour, NetBIOS), garde les serveurs déjà employés et présente les partages.
- Finder Info (type, creator) et resource forks sont lus sur le serveur, rangés par `vfs_fruit`, en flux nommés ou en fichiers AppleDouble.
- La perte du réseau, le démontage et la libération de la mémoire sont traités. Le coût en mémoire est décrit dans la page [Mémoire](docs/fr/how-it-works/memory.md).
- Sur un Mac SE/30 réel, la recherche des serveurs, la connexion, le montage et la copie d'un gros fichier ont abouti ([CH-05](docs/fr/notes/ch-05-broadcast-discovery-and-dialog.md)). Mamba fonctionne aussi sur un Mac Plus réel, où le débit est bien plus limité par le processeur.
- Restent à faire, entre autres : l'écriture, et l'essai sur un NAS.

Jalons et preuves : [roadmap](docs/fr/roadmap.md).

## Fonctionnement technique

Le fichier « Mamba » est un fichier `RDEV` : il porte l'INIT, chargé au démarrage, et le code de l'entrée du Chooser. Au démarrage, l'INIT reste dans le system heap et installe trois choses : un drive dans la drive queue, un driver `.Mamba`, et un hook sur `ToExtFS`, l'entrée du File Manager pour les systèmes de fichiers externes. L'entrée du Chooser demande la connexion au driver. Quand le File Manager reçoit ensuite une requête pour le volume Mamba, le hook y répond : il fait tourner libsmb2 sur une pile privée, dans un bloc réservé dans le system heap, par un flux MacTCP asynchrone. Les requêtes destinées aux autres volumes sont transmises au gestionnaire suivant, si bien qu'AppleShare continue de fonctionner.

## Dépôt

| Chemin | Contenu |
| --- | --- |
| `src/extension/` | L'INIT : installation, hook, driver, volume en mémoire (diagnostic) et volume SMB |
| `src/net/`, `src/memory/` | Transport MacTCP et sockets pour libsmb2 ; le bloc de libsmb2 |
| `src/test_app/` | MambaTest, l'application de diagnostic du banc |
| `external/libsmb2`, `patches/` | libsmb2 en sous-module épinglé, et ses patches |
| `scripts/`, `tools/snow-runner/` | Banc d'essai sous l'émulateur Snow ; Samba témoin (`scripts/samba/`) et serveur de comparaison AppleShare (`scripts/netatalk/`) |
| `installer/` | Description de l'installeur complet, ses écrans d'accueil, son Read Me et ses scripts de construction |
| `tests/host/` | Tests purs sur l'hôte |
| [assets/](assets/README.fr.md) | Icônes adoptées du volume et de l’extension, sources de pixels, script et exports |
| `docs/` | Documentation, en [français](docs/fr/README.md) et en [anglais](docs/en/README.md) |

## Construction

Il faut la toolchain [Retro68](https://github.com/autc04/Retro68), CMake et Ninja. Créer un `CMakeUserPresets.json` local (non suivi) qui pointe vers la toolchain :

```json
{
  "version": 3,
  "configurePresets": [{
    "name": "retro68-local",
    "inherits": "retro68",
    "cacheVariables": {
      "CMAKE_TOOLCHAIN_FILE": "/path/to/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake"
    }
  }]
}
```

Puis :

```bash
git submodule update --init
```

```bash
cmake --preset retro68-local
```

```bash
cmake --build build/retro68
```

On obtient `build/retro68/Mamba.bin` (l'extension, profil de production) et `MambaTrace.bin` (profil de diagnostic, avec volume en mémoire et grand trace log). On obtient aussi `MambaTest.bin`, l'application de test. Les `.bin` sont en MacBinary. Copier l'extension dans le System Folder et redémarrer ; la construction produit aussi la disquette de distribution, `Mamba.dsk`.

Pour lancer les essais en émulation, voir le [banc d'essai](docs/fr/contributing/test-bench.md) (ROM et images système non fournies).

## Documentation développeur

Pour les développeurs curieux et les futurs contributeurs, l'[index de la documentation](docs/fr/README.md) présente le fonctionnement technique de Mamba, composant par composant, avec les mécanismes du System 6 sur lesquels il repose, puis la construction, le banc d'essai et les notes de mesure.

## Licence

GPL-3.0-or-later, voir [LICENSE](LICENSE). L'interface du driver ([mamba_api.h](src/extension/mamba_api.h)) et la commande pour Clarice ([src/clarice](src/clarice)) sont sous GPL-2.0-or-later ([LICENSE-GPL-2.0](LICENSE-GPL-2.0)). [libsmb2](https://github.com/sahlberg/libsmb2) est sous LGPL-2.1 (voir son `COPYING`).
