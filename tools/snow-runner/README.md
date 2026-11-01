# snow-runner — Snow sans fenêtre

Exécutant en ligne de commande fondé sur `snow_core`, le cœur de l'émulateur [Snow](https://github.com/twvd/snow) (licence MIT), révision publiée `v1.5.0`. Il sert de banc itératif pour Mamba : Macintosh Plus, SE ou SE/30 fidèles, System 6, erreurs d'adresse du 68000 émulées, carte DaynaPORT en NAT, historique des traps système.

Snow a été retenu parce que son cœur se pilote entièrement par programme (disques SCSI, Ethernet, port série, breakpoints, registres, mémoire, historique des traps, sauvegardes d'état), alors que sa documentation ne décrit que l'interface graphique.

## Installation sur le poste

| Élément | Emplacement | Vérification |
| --- | --- | --- |
| Rust 1.95.0, même chaîne que Snow v1.5.0 | `~/.cargo`, `~/.rustup` ; le `PATH` du shell n'est pas modifié | `rustc 1.95.0`, `cargo 1.95.0`, `rustup 1.29.1` |
| Snow.app 1.5.0, frontal graphique de référence | `~/Documents/MacEmulator/Snow-1.5.0/app/Snow.app` | archive `Snow.MacOS.App.Bundle.universal.zip`, SHA-256 `ea6f8bcff1dc3de5324b8b7632e752b1b2b21dd14ac3b724a9dc23656a94006b`, identique à l'empreinte publiée par GitHub |
| ROM | `~/Documents/MacEmulator/ROMs/Old_World_Mac_Roms/` | Plus v3 `4D1F8172`, SE `B2E362A8`, SE FDHD `B306E171`, IIx/IIcx/SE/30 `97221136` |

Les ROM, images système et produits restent hors Git.

## Construction

```bash
tools/snow-runner/prepare-snow.sh
```

```bash
cd tools/snow-runner && PATH="$HOME/.cargo/bin:$PATH" cargo build --release
```

Le binaire est produit dans `build/snow-runner/release/snow-runner` ([.cargo/config.toml](.cargo/config.toml)). [Cargo.lock](Cargo.lock) part de celui de Snow v1.5.0 : sans lui, la résolution échoue, car `fluxfox`, dépendance de Snow, exige une crate dont toutes les versions compatibles ont été retirées de crates.io. Les fonctionnalités activées sont `mmap` (disques inscriptibles), `ethernet_nat`, `ethernet_nat_mactcp_helpers` (serveur RARP pour MacTCP) et `savestates`.

Le NAT de Snow est construit depuis une copie corrigée : [prepare-snow.sh](prepare-snow.sh) clone Snow `v1.5.0` (révision `317c188`, vérifiée) dans `build/snow-patched` et y applique les patches de [patches/snow](../../patches/snow) ; la section `[patch]` de [Cargo.toml](Cargo.toml) y renvoie. Le script s'arrête si la révision diffère ou si un patch ne s'applique pas. Il se relance avant de reconstruire, après un nettoyage de `build/` ou un changement de patch. Le patch `0001` empêche le NAT de perdre des octets vers le Macintosh émulé ([SM-11](../../docs/fr/notes/sm-11-read-throughput.md)) ; il n'est pas encore signalé en amont. Snow reste sous licence MIT, dont la notice est dans le fichier `LICENSE` de la copie.

## Usage

```bash
build/snow-runner/release/snow-runner --rom ROM --hdd 0=image.img --work-dir build/snow/essai --seconds 30 --screenshot build/snow/essai/ecran.png
```

| Option | Effet |
| --- | --- |
| `--rom`, `--model` | ROM ; le modèle est déduit de son empreinte, sinon imposé (`Plus`, `SE`, `SeFdhd`, `MacIIx`, `SE30`…) |
| `--ram Ko` | Mémoire vive, parmi celles que le modèle admet : 1024, 2048 ou 4096 Ko pour un Plus ; à défaut, celle du modèle (4 Mo pour un Plus, 8 Mo pour une SE/30) |
| `--pram fichier` | PRAM conservée d'un essai à l'autre (AppleTalk actif, réglages réseau) ; créée vide si absente |
| `--video-rom` | ROM vidéo de la SE/30, que Snow exige pour ce modèle en plus de la ROM `97221136` |
| `--hdd ID=image` | Disque SCSI. L'image est **copiée** dans `--work-dir` (`scsiID.img`) avant d'être attachée : Snow y écrit par `mmap` |
| `--ethernet ID`, `--pcap fichier` | Carte DaynaPORT en NAT, capture pcap de son trafic |
| `--tap interface` | Sous Linux, avec `--features tap` : carte DaynaPORT reliée à une interface tap existante au lieu du NAT ; AppleTalk et le multicast passent ([BN-04](../../docs/fr/notes/bn-04-appleshare-comparison.md)) |
| `--datetime "AAAA-MM-JJ HH:MM:SS"` | Horloge reproductible |
| `--until texte` | Arrêt dès que la sortie du port modem contient ce texte |
| `--seconds`, `--cycles` | Délai réel et nombre de cycles maximaux |
| `--screenshot`, `--traps` | Capture PNG de la dernière image ; historique des traps (cycle, PC, trap) |
| `--accurate` | Vitesse du matériel réel au lieu de la vitesse maximale |
| `--floppy image`, `--floppy-after texte` | Disquette insérée en lecture seule, au départ ou dès que le texte paraît sur le port modem ; au départ, la ROM tente d'y démarrer et éjecte un disque illisible |
| `--break adresse`, `--watch adresse` | Point d'arrêt traceur sur exécution, ou sur lecture et écriture d'une adresse : registres, `--break-dump` octets à l'adresse de A0 et 16 octets de pile relevés dans `arrets.log`, puis reprise ; `--break-max` arrêts au plus |
| `--click X,Y,MS`, `--double-click X,Y,MS` | Clic ou double-clic à la position donnée, à l'instant MS de temps émulé (7 834 cycles par milliseconde sur Plus et SE, 15 667 sur SE/30 et Mac II) |
| `--drag X1,Y1,X2,Y2,MS` | Glisser : appui en X1,Y1, déplacement en 40 pas de 15 ms, relâchement en X2,Y2 vers 800 ms |
| `--keys MS,SÉQUENCE` | Frappe à l'instant MS : lettres, chiffres, ponctuation simple et ponctuation obtenue avec la majuscule du clavier américain (`:`, `!`, `?`…), `{return}`, `{tab}`, `{delete}`, `{cmd-X}` ; codes de touches virtuels Macintosh, traduits par Snow pour le clavier du modèle |
| `--screenshot-at MS` | Capture intermédiaire `ecran-MS.png` |
| `--dump adresse,longueur` | Vidage mémoire en fin d'exécution dans `memoire-ADRESSE.bin` (valeurs hexadécimales) |
| `--dump-deref adresse,décalage,longueur` | Vidage indirect : pointeur lu à l'adresse, second pointeur au décalage signé, puis la zone ; `3F2,-4,41D0` lit le journal de MambaTrace (400 entrées) ; rien n'est écrit si le pointeur est illisible (MambaTrace unhooked) |

La sortie des deux ports série est écrite dans `serie-a.log` et `serie-b.log` du dossier de travail. Codes de sortie : 0 marqueur trouvé ou limite atteinte sans marqueur demandé, 2 délai dépassé sans marqueur, 3 émulateur arrêté, 1 erreur. Les disques modifiés restent lisibles après l'exécution, par exemple avec `hcopy`.

## Image de base System 6

`boot608.hda`, image SCSI avec table de partitions Apple et System 6.0.8, démarre sur l'extension Responder 1.1.1, qui bloque sur une demande de nom du Macintosh. L'image de banc en est dérivée sans Responder, avec les hfsutils de Retro68 ; `HOME` pointe vers `build/snow` pour que `hmount` n'écrive pas son état dans le dossier personnel :

```bash
cd build/snow && cp "/Applications/Mini vMac/boot608.hda" base/system608-mamba.img && T=../../../Retro68-build/toolchain/bin && HOME=$PWD $T/hmount base/system608-mamba.img && HOME=$PWD $T/hdel ":System Folder:Responder" && HOME=$PWD $T/humount
```

Le disque contient aussi le client AppleShare de 1989 (`RDEV/afps`), utile pour observer le contrat de l'external file system.

## Essais du 16 octobre 2026 — constaté

| Essai | Résultat |
| --- | --- |
| ROM Plus v3, `boot608.hda`, 30 s | Modèle `Plus` détecté ; 2 091 138 138 cycles, soit environ 9 fois la vitesse d'un Plus réel ; arrêt sur la boîte « Please name your Macintosh computer » de Responder ; 10 000 traps dans l'historique |
| ROM Plus v3, image de base sans Responder, 25 s | Bureau du Finder affiché, volume « System 6.0.8 » monté, sans intervention |

Avertissements de Snow observés et sans effet constaté : instruction illégale en `$00400594` (ROM, pendant le démarrage), registre 4 du SCC non implémenté. L'original `boot608.hda` n'est jamais attaché ; la copie de travail est modifiée par le système invité au démarrage.

**Non vérifié :** sortie de l'application de test par le port série, System 6.0.7, modèles SE et SE/30, carte DaynaPORT et MacTCP, accès au Samba témoin, sauvegardes d'état.
