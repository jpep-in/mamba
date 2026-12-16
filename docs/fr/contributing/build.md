# Construction

[English](../../en/contributing/build.md)

Cette page décrit les outils nécessaires, la configuration du projet, les cibles produites et les tests sur l'hôte.

## Outils

| Élément | Version employée |
| --- | --- |
| Toolchain [Retro68](https://github.com/autc04/Retro68) | GCC 12.2.0, checkout `83b9c8d2c5`, avec les hfsutils (`hmount`, `hcopy`, `hls`…) dans `toolchain/bin` |
| CMake et Ninja | CMake 4.3.3, Ninja 1.13.1 |
| Compilateur de l'hôte, pour les tests | Apple clang 17.0.0 |

La toolchain ne fournit pas `MacTCP.h` ; Mamba déclare lui-même ce qu'il emploie de MacTCP (voir [Transport](../how-it-works/transport.md)).

## Configuration

Le preset partagé `retro68` de `CMakePresets.json` fixe le générateur et le dossier de construction. Le chemin de la toolchain est propre au poste : il se place dans un `CMakeUserPresets.json` non suivi, qui hérite du preset partagé.

```json
{
  "version": 3,
  "configurePresets": [{
    "name": "retro68-local",
    "inherits": "retro68",
    "cacheVariables": {
      "CMAKE_TOOLCHAIN_FILE": "/chemin/vers/Retro68-build/toolchain/m68k-apple-macos/cmake/retro68.toolchain.cmake"
    }
  }]
}
```

```bash
git submodule update --init
```

```bash
cmake --preset retro68-local
```

```bash
cmake --build build/retro68
```

## Cibles

| Cible | Produit | Contenu |
| --- | --- | --- |
| `Mamba_RDEV` | `build/retro68/Mamba.bin` | Fichier livré « Mamba » : un fichier `RDEV` qui réunit l'entrée du Chooser et l'extension de production ([CH-06](../notes/ch-06-single-file.md)) |
| `MambaInit` | `build/retro68/MambaInit.bin` | Extension seule, profil de production (`MAMBA_PRODUCTION`), copiée dans `Mamba.bin` |
| `MambaTrace` | `build/retro68/MambaTrace.bin` | Extension, profil de diagnostic : volume en mémoire, grand trace log |
| `MambaTest` | `build/retro68/MambaTest.bin`, `.dsk` | Application de diagnostic du banc |
| `MambaChooser_RDEV` | `build/retro68/MambaChooser.bin` | Entrée du Chooser seule, fichier `RDEV`, pour le banc avec `MambaTrace` |
| `MambaDisk` | `build/retro68/Mamba.dsk` | Disquette de distribution de 800 Ko : fichier « Mamba » et document « Lisez-moi » |
| `smb2mac` | bibliothèque statique | libsmb2 compilée pour le 68000 |

Les fichiers `.bin` sont au format MacBinary : ils conservent les deux forks, le type et le creator. Les extensions sont des ressources de code plates (`--mac-flat`) transformées en `INIT` par Rez ; le fichier [mamba_init.r](../../../src/extension/mamba_init.r) y ajoute la ressource `sysz` du profil. La version vient de `set(MAMBA_VERSION x.y.z)` dans `CMakeLists.txt`. À chaque construction, [make-version.py](../../../scripts/make-version.py) en tire la ressource `'vers'` 1 de l'extension et de l'entrée du Chooser, que montre « Get Info » du Finder, et la version longue de la disquette : `0.7.0 (ec5a6a5), © 2026 Jonathan Pepin, GPL-3.0`, où `d3` compte les commits depuis le dernier changement de `MAMBA_VERSION`. La règle de numérotation est dans [.claude/rules/versioning.md](../../../.claude/rules/versioning.md).

L'option CMake `MAMBA_GUEST_LOGIN`, désactivée par défaut (`-DMAMBA_GUEST_LOGIN=ON` à la configuration), ajoute la connexion en invité au dialogue du Chooser et au driver ([CH-07](../notes/ch-07-guest-login.md)).

La disquette de distribution est produite par [make-disk.py](../../../scripts/make-disk.py) avec les hfsutils de la toolchain Retro68. Le « Lisez-moi », écrit dans [src/disk/Lisez-moi.txt](../../../src/disk/Lisez-moi.txt), y est converti en MacRoman avec des fins de ligne CR, de type `TEXT` et de creator `ttxt` : TeachText ou SimpleText l'ouvre. Sa version est celle que rend `git describe` au moment de la construction. Les sources de `src/extension/` et de `src/test_app/` sont recherchées par motif : un fichier ajouté exige de relancer la configuration CMake.

## Installeur complet

L'installeur complet est une cible facultative de CMake, construite par la fonction `add_installer()` de retro68_makeinstaller : il dépend d'outils et de fichiers qui ne sont pas dans le dépôt.

- **Outils.** InstallerScript et MakeInstaller, construits dans le dossier de construction de [retro68_makeinstaller](https://github.com/jpep-in/retro68_makeinstaller) ; leur emplacement se donne par la variable `MAKEINSTALLER_TOOLS`, à la configuration.
- **Composants.** Le dossier `installer-kit/`, ignoré par Git, contient les fichiers d'Apple, de Dayna et de Wi-Fi DA que l'image livre : l'Installer 4.0.3 américain, MacTCP, EtherTalk Phase 2, les Network Resources de NSI 1.4.5 et de Dayna, Wi-Fi DA et sa licence, les disquettes des deux Network Software Installer, et une image partitionnée dont le driver SCSI est repris. Le tableau ci-dessous en donne la liste.
- **Kit.** [installer/kit.yaml](../../../installer/kit.yaml) décrit les paquets, les ensembles, l'écran d'accueil et la disposition du disque. [make-splash.sh](../../../installer/make-splash.sh) redessine, avec ImageMagick, les deux écrans d'accueil à partir de l'icône de `assets/icon` : `Splash.pict` en noir et blanc, et `Splash-colour.pict` dans les couleurs de la palette système, que l'Installer montre à la place sur un écran de 16 couleurs ou plus.

Le tableau suivant donne le contenu attendu de `installer-kit/`. Les fichiers sont en MacBinary sauf mention contraire, tous en version anglaise (États-Unis ou internationale).

| Fichier | Contenu | Version | Provenance |
| --- | --- | --- | --- |
| `Installer 4.0.3.bin` | Installer d'Apple, anglais (États-Unis) | 4.0.3 | SDK Installer 4.0.3 |
| `AppleTalk.bin` | AppleTalk | 58.1.4 | disquette Network Software Installer 1.4.5 |
| `Network Resources NSI.bin` | ressources System d'AppleTalk (`INIT` 18, `atlk`, `ltlk`, `iopc`…) | 1.4.5 | même disquette |
| `EtherTalk Phase 2.bin` | EtherTalk Phase 2 (`adev`) | 2.5.6 | même disquette |
| `Network.bin` | tableau de bord Network | 3.0.2 | même disquette |
| `Network Resources SCSI-Link.bin` | driver DaynaPORT, `DRVR` 62 `.ENET0` | 1.2.2 | DaynaPORT Installer 7.5.3 |
| `MacTCP.bin` | tableau de bord MacTCP | 2.0.6 | disquette MacTCP 2.0.6 |
| `driver-template.hda` | image System 6.0.8 partitionnée, dont seul le driver SCSI sert (`--driver-from`) | 6.0.8 | image de démarrage de l'utilisateur |
| `Wi-Fi DA.bin` | desk accessory Wi-Fi de BlueSCSI : valise « Wi-Fi », `DRVR` 12 et ses ressources possédées -16000 à -15996 | 1.4 | `wifi_da-1.4.sit`, [amendhub.com/jcs/wifi_da](https://amendhub.com/jcs/wifi_da) |
| `Wi-Fi DA LICENSE.txt` | licence ISC de Wi-Fi DA, livrée avec lui | 1.4 | même archive |
| `Network Software Installer 1.4.5.img` | disquette NSI d'Apple, HFS brut de 1,4 Mo (AppleTalk 58.1.4, System 6 et 7) | ZM-1.4.5 | [NSI_ZM-1.4.5.sea.bin](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/NSI_ZM-1.4.5.sea.bin), image Disk Copy 4.2 sans son en-tête de 84 octets |
| `Network Software Installer 1.5.1.img` | disquette NSI d'Apple, HFS brut de 1,4 Mo (AppleTalk 58.1.5, System 7 seulement) | ZM-1.5.1 | [ZM-NSI_1.5.1.sea.bin](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/ZM-NSI_1.5.1.sea.bin), même traitement |

Le site d'Apple propose aussi [MacTCP_2.0.6_Update.sea.bin](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Other_N-C/MacTCP_2.0.6_Update.sea.bin), qui met à jour MacTCP 2.0.4 en 2.0.6 mais ne contient pas MacTCP lui-même.

```bash
cmake --preset retro68-local -DMAKEINSTALLER_TOOLS=<dossier de construction de retro68_makeinstaller>
cmake --build build/retro68
```

La cible `MambaInstaller_INSTALLER` écrit dans `build/retro68/` le script de l'Installer, puis le disque `MambaInstaller.hda`, de 4 Mo, dont le volume s'appelle « Mamba Installer ». Elle n'existe que si `MAKEINSTALLER_TOOLS` désigne les outils et si `installer-kit/` contient l'Installer d'Apple ; sinon, la configuration le signale et construit le reste. Le disque est réécrit quand change `Mamba.bin`, le kit ou l'un des fichiers qu'il désigne. La clé `folders` du kit recopie chaque disquette de Network Software Installer dans son dossier : l'Installer, le script et les Read Me au premier niveau, les dossiers de la disquette dans un sous-dossier qui porte le nom de la disquette, « Network Software Installer », où l'Installer cherche ses sources. Le script de NSI 1.5.1, qui porte ce même nom, est renommé « NSI 1.5.1 Script » par la clé `renamed-files`. Ce qu'installe l'installeur, et ses essais, sont dans [NT-06](../notes/nt-06-installing-the-network-stack.md).

## libsmb2

libsmb2 est le sous-module `external/libsmb2`, épinglé sur la révision `42ae6b4` de `master`, postérieure à la version 7.0.0 dont Mamba emploie l'API (liste des partages par `smb2_share_enum_async`). Ses sources ne sont pas modifiées :

- `src/smb2port/config.h` remplace le `config.h` produit habituellement par la configuration de libsmb2 ;
- `src/smb2port/socket_shim.h`, inclus d'office, renomme les fonctions de socket vers l'implémentation de Mamba ;
- `src/smb2port/random_source.c` fournit la source d'aléa que libsmb2 ne connaît pas sur Macintosh : sans elle, `smb2_init_context()` échoue avec `ENOSYS`. Mamba l'enregistre par `smb2_set_random_provider()` avant chaque contexte ; le message de compilation de `init.c` qui signale l'absence de source native est attendu ([SM-14](../notes/sm-14-libsmb2-7.md)) ;
- les patches de `patches/libsmb2/` sont appliqués par CMake à des copies des fichiers concernés, dans un dossier de construction vidé à chaque configuration : un en-tête patché passe avant ceux du sous-module, un fichier source patché remplace l'original dans la bibliothèque.

| Patch | Effet |
| --- | --- |
| `0004-sha256-68k-block.patch` | SHA-256 : entrée par blocs entiers et compression d'un bloc par [sha256_68k.s](../../../src/smb2port/sha256_68k.s), en assembleur 68000, quand `MAMBA_SHA256_BLOCK` est défini ([Volume SMB](../how-it-works/smb-volume.md)) |
| `0005-skip-reply-signature-check.patch` | Vérification de la signature des réponses sautée quand `mamba_skip_reply_signatures` est posée, pour un montage choisi par l'utilisateur ([SM-13](../notes/sm-13-unchecked-replies.md)) |
| `0006-guest-session-unsigned.patch` | Session invitée ou anonyme jamais signée, même quand le serveur exige la signature : libsmb2 ignorait les indicateurs `IS_GUEST` et `IS_NULL` de la réponse SESSION_SETUP, et le serveur rejetait ensuite chaque requête signée (MS-SMB2 3.2.5.3.1, [CH-07](../notes/ch-07-guest-login.md)) |
| `0007-no-error-strings.patch` | Deux options de construction : `SMB2_NO_ERROR_STRINGS`, messages d'erreur copiés sans mise en forme, et `SMB2_NO_PASSWORD_FILE`, pas de lecture de `NTLM_USER_FILE`. Avec [no_error_strings.h](../../../src/smb2port/no_error_strings.h), la bibliothèque `smb2mac_quiet` du profil de production perd le texte des messages et garde le statut NT ([MM-04](../notes/mm-04-libsmb2-error-strings.md)) |

Les patches 0001 à 0003, repris par libsmb2 en amont, ont été retirés ([SM-14](../notes/sm-14-libsmb2-7.md)). `SMB2_MAX_VECTORS` reste fixé à 32 dans `CMakeLists.txt`, valeur par défaut de libsmb2 depuis, pour la raison donnée dans [Fichiers Macintosh](../how-it-works/macintosh-files.md).

La famille `printf` de libsmb2 est redirigée vers les versions entières de newlib, ce qui évite d'embarquer environ 26 Ko de code flottant.

## Tests sur l'hôte

Les parties pures du code, sans Toolbox, sont testées sur l'hôte, sous AddressSanitizer et UndefinedBehaviorSanitizer :

```bash
tests/host/run.sh
```

| Test | Code testé |
| --- | --- |
| `test_block_allocator.c` | Allocateur du bloc de libsmb2 : alignement, fusion, échec propre, mille opérations aléatoires |
| `test_file_types.c` | Table extension → type et creator |
| `test_mac_names.c` | Conversion des noms UTF-8 en noms Macintosh, raccourcissement, comparaison |
| `test_apple_double.c` | En-tête AppleDouble |
| `test_discovery.c` | Questions et réponses de la découverte, sur des réponses réelles capturées |

## Pièges

- La carte d'édition de liens de Retro68 est traduite selon la locale : poser `LC_ALL=C` avant de l'analyser.
- Un avertissement de GCC 12 sur les accès aux variables système en mémoire basse est neutralisé par `--param=min-pagesize=0` ; ne pas retirer cette option.
