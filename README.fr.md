# Mamba

[English](README.md)

**Un partage de fichiers moderne sur un Mac Plus, comme un vrai volume du Finder.** Mamba est un client SMB2/3 natif pour le Macintosh classique. C'est une extension System 6 : le partage apparaît sur le bureau à côté du disque de démarrage, et toute application ouvre ses documents par le File Manager ordinaire. Pas de passerelle ni de serveur de traduction : le Macintosh parle SMB lui-même, par MacTCP.

Cibles : Macintosh Plus (68000, 8 MHz) et SE/30, sous **System 6.0.8**. System 7 viendra ensuite.

## État

Développement précoce. Tout ce qui suit est **exécuté en émulation** (Snow, Plus et SE/30, 4 Mo). Rien n'a encore tourné sur du matériel réel.

- Un partage Samba se monte en **volume en lecture seule** dans le Finder. Les dossiers s'ouvrent, et TeachText y lit un document.
- Finder Info (type, creator) et resource forks sont lus sur le serveur, tels que macOS les range sur Samba (`vfs_fruit`).
- Perte réseau, démontage et libération de la mémoire sont traités. L'extension de production coûte environ 346 Ko aux applications sur un Plus de 4 Mo.
- Pas encore de Chooser : la connexion passe par l'application de test.

Jalons et preuves : [roadmap](docs/fr/project/roadmap.md).

## Le fonctionnement en un paragraphe

Au démarrage, l'INIT `Mamba` reste dans le system heap et installe trois choses : un drive dans la drive queue, un driver `.Mamba`, et un hook sur `ToExtFS`, l'entrée du File Manager pour les systèmes de fichiers externes. Quand le File Manager reçoit une requête pour le volume Mamba, le hook y répond. Il fait tourner libsmb2 sur une pile privée, dans un bloc réservé dans le system heap, par un flux MacTCP asynchrone. Les requêtes des autres volumes sont transmises : AppleShare continue de fonctionner.

## Dépôt

| Chemin | Contenu |
| --- | --- |
| `src/extension/` | L'INIT : installation, hook, driver, volume en mémoire (diagnostic) et volume SMB |
| `src/net/`, `src/memory/` | Transport MacTCP et sockets pour libsmb2 ; le bloc de libsmb2 |
| `src/test_app/` | MambaTest, l'application de diagnostic du banc |
| `external/libsmb2`, `patches/` | libsmb2 en sous-module épinglé, et ses patches |
| `scripts/`, `tools/snow-runner/` | Banc d'essai sous l'émulateur Snow |
| `tests/host/` | Tests purs sur l'hôte |
| `docs/` | Documentation, en [français](docs/fr/README.md) et en [anglais](docs/en/README.md) |

## Construire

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

Pour lancer les essais en émulation, voir le [banc d'essai](docs/fr/README.md) (ROM et images système non fournies).

## Documentation

Commencer par l'[index de la documentation](docs/fr/README.md). Il couvre aussi le fonctionnement du System 6, du File Manager et de MacTCP.

## Licence

GPL-3.0-or-later, voir [LICENSE](LICENSE). libsmb2 est sous LGPL-2.1 (voir son `COPYING`).
