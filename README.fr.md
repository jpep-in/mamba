# Mamba

[English](README.md)

![Icône de Mamba](assets/icon/mamba.svg)

Mamba est un client SMB2/3 natif pour le Macintosh classique. Cette extension System 6 monte un partage de fichiers SMB comme un volume du Finder : le partage apparaît sur le bureau à côté du disque de démarrage, et les applications ouvrent ses documents par les appels ordinaires du File Manager. Le Macintosh dialogue directement avec le serveur, par MacTCP, sans passerelle ni serveur de traduction.

Cibles : Macintosh Plus (68000, 8 MHz) et SE/30, sous **System 6.0.8**. System 7 viendra ensuite.

## État

Mamba est en développement. Les résultats ci-dessous ont été obtenus **en émulation** (Snow, Plus et SE/30, 4 Mo) ; aucun essai n'a encore été mené sur du matériel.

- Un partage Samba se monte comme **volume en lecture seule**. Le Finder en ouvre les dossiers, et TeachText y lit un document.
- Finder Info (type, creator) et resource forks sont lus sur le serveur, tels que macOS les range sur Samba (`vfs_fruit`).
- La perte du réseau, le démontage et la libération de la mémoire sont traités. Le coût en mémoire pour les applications est mesuré et décrit dans la page [Mémoire](docs/fr/how-it-works/memory.md).
- Il n'existe pas encore de module Chooser : la connexion est établie par l'application de test.

Jalons et preuves : [roadmap](docs/fr/roadmap.md).

## Fonctionnement

Au démarrage, l'INIT `Mamba` reste dans le system heap et installe trois choses : un drive dans la drive queue, un driver `.Mamba`, et un hook sur `ToExtFS`, l'entrée du File Manager pour les systèmes de fichiers externes. Quand le File Manager reçoit une requête pour le volume Mamba, le hook y répond. Il fait tourner libsmb2 sur une pile privée, dans un bloc réservé dans le system heap, par un flux MacTCP asynchrone. Les requêtes destinées aux autres volumes sont transmises au gestionnaire suivant, si bien qu'AppleShare continue de fonctionner.

## Dépôt

| Chemin | Contenu |
| --- | --- |
| `src/extension/` | L'INIT : installation, hook, driver, volume en mémoire (diagnostic) et volume SMB |
| `src/net/`, `src/memory/` | Transport MacTCP et sockets pour libsmb2 ; le bloc de libsmb2 |
| `src/test_app/` | MambaTest, l'application de diagnostic du banc |
| `external/libsmb2`, `patches/` | libsmb2 en sous-module épinglé, et ses patches |
| `scripts/`, `tools/snow-runner/` | Banc d'essai sous l'émulateur Snow |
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

On obtient `build/retro68/Mamba.bin` (l'extension, profil de production) et `MambaTrace.bin` (profil de diagnostic, avec volume en mémoire et grand trace log). On obtient aussi `MambaTest.bin`, l'application de test. Les `.bin` sont en MacBinary. Copier l'extension dans le System Folder et redémarrer.

Pour lancer les essais en émulation, voir le [banc d'essai](docs/fr/contributing/test-bench.md) (ROM et images système non fournies). L'installation et l'utilisation de l'extension sont décrites dans le [guide d'utilisation](docs/fr/user-guide.md).

## Documentation

L'[index de la documentation](docs/fr/README.md) présente le guide d'utilisation, le fonctionnement de Mamba et les mécanismes du System 6 sur lesquels il repose.

## Licence

GPL-3.0-or-later, voir [LICENSE](LICENSE). libsmb2 est sous LGPL-2.1 (voir son `COPYING`).
