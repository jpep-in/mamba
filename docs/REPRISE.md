# Reprise du travail

État au **16 octobre 2026**, branche locale `etat-initial`, non poussée ; `main` reste au commit initial. Ce document permet de reprendre sans l'historique des conversations. La [roadmap](fr/project/roadmap.md) tient l'avancement par jalon ; la [planification](ROADMAP.md) garde l'étude initiale, les hypothèses et les décisions.

## Où en est le projet

Le premier code Macintosh existe : le squelette CMake et l'application de diagnostic MambaTest, exécutée sous Snow sur Plus et SE. Aucune extension ni volume Mamba n'existe encore.

| Acquis | Où | Statut |
| --- | --- | --- |
| Consignes, brief, planification, index des manuels | [AGENTS.md](../AGENTS.md), [brief](../Mamba_Codex_Brief.md), [ROADMAP.md](ROADMAP.md), [manuels](references/manuals/README.md) | Rédigé |
| Revue des pistes : lacunes, précédents, orientations | [ROADMAP §5](ROADMAP.md#5-hypothèses-expériences-et-décisions-à-prendre) et [Précédents et orientations](ROADMAP.md#précédents-et-orientations) | Proposé, sources citées |
| Catalogue des dépôts d'étude, clonés à la demande dans `reference/` | [scripts/fetch-reference.sh](../scripts/fetch-reference.sh) | libsmb2 `4cce769` clonée localement |
| Décision libsmb2 : adaptée en voie principale, fork réduit en repli | [Sonde libsmb2 et décision](ROADMAP.md#sonde-libsmb2-et-décision), [experiments/libsmb2](../experiments/libsmb2/README.md) | Mesuré : liaison Retro68, sessions hôte contre Samba 4.19.9 |
| Banc Snow v1.5.0 piloté sans fenêtre | [tools/snow-runner](../tools/snow-runner/README.md) | Constaté : ROM Plus v3 et System 6.0.8 démarrent jusqu'au Finder |
| Squelette CMake, MambaTest et MambaTrace, boucle de test | [CMakeLists.txt](../CMakeLists.txt), [src/test_app](../src/test_app), [src/extension](../src/extension), [scripts/snow-bench.sh](../scripts/snow-bench.sh) | Exécuté sous Snow (Plus, SE), environ 1,2 s par essai ; constats dans la [roadmap M0](ROADMAP.md#m0--infrastructure-et-faisabilité) |

Cases M0 restantes : fenêtre minimale ou écart assumé, documentation complète du banc, note d'interface externe System 6. Base retenue par l'utilisateur : System 6.0.8 ; 6.0.7 et 7.0.1 essayés régulièrement, sur Plus et SE/30 ([détail](notes/interface-externe-system6.md#autres-systèmes-et-se30)).

## Organisation des sources

Depuis le 18 octobre 2026, code, commentaires, scripts et messages sont en anglais, en fichiers courts à responsabilité unique :

- `src/extension/` : l'INIT (installation, hook `ToExtFS`, driver `.Mamba`, CmdDone différé, trace log, appels du File Manager) ; `ram_volume/` pour le volume en mémoire du profil de diagnostic, `smb_volume/` pour le volume SMB (session, catalogue, listage, métadonnées, fichiers) ;
- `src/net/` : transport MacTCP (`tcp_stream.c`) et sockets pour libsmb2 (`socket_shim.c`) ;
- `src/memory/` : le bloc de libsmb2 (`block_allocator.c`) et la redirection de `malloc` ;
- `src/smb2port/` : configuration de libsmb2 ;
- `src/test_app/` : MambaTest, un fichier par groupe d'essais (`tests.h` les énumère) ;
- `scripts/` (`snow-bench.sh`, `network-bench.sh`, `snow-matrix.sh`, `trace-log.py`…) et `tests/host/`.

Le rapport de MambaTest s'écrit entre `MAMBA-BEGIN` et `MAMBA-END` : une ligne `PASS` ou `FAIL` par contrôle, puis `summary RAM volume: …` et `summary total: …`. Les fichiers déposés par le banc dans le System Folder s'appellent « Mamba Host », « Mamba Account » et « Mamba Connect » ; les variables correspondantes sont `MAMBA_HOST`, `MAMBA_ACCOUNT` et `MAMBA_CONNECT`.

Vérification de la réorganisation (18 octobre 2026, révision de base `4a8eb84` plus ce changement), en émulation sous Snow, 4 Mo :

- `cmake --build build/retro68` : trois cibles, sans avertissement ;
- `tests/host/run.sh` : allocateur et table d'extensions, réussis ;
- `scripts/snow-matrix.sh` : 53/53 dans les six cases (Plus et SE/30 × 6.0.8, 6.0.7, 7.0.1) ;
- `scripts/network-bench.sh` sous 6.0.8 : profil de diagnostic 93/93 sur Plus et SE/30, profil de production (`MAMBA_INIT=build/retro68/Mamba.bin`) 40/40 sur Plus et SE/30 ;
- vrai Finder (`MAMBA_FINDER=1`, Plus) : volume « temoin » monté, fenêtre de 7 éléments, `Dossier-400` ouvert, `Lisez-moi.txt` lu par TeachText.

Mêmes résultats qu'avant la réorganisation. Non traduits : `tools/snow-runner` (il écrit toujours `serie-a.log` et `ecran-MS.png`), `experiments/`, et les dossiers locaux `build/snow/reseau` et `build/snow/systemes`, gardés pour ne pas déplacer les images du poste.

## Boucle de test

```bash
cmake --preset retro68-local
```

```bash
scripts/snow-bench.sh
```

Le script reconstruit MambaTest, dérive au besoin l'image de base sans Responder, installe l'application comme Finder d'une copie, démarre Snow sans fenêtre et affiche le port modem jusqu'à `MAMBA-END`. `MAMBA_ROM` choisit la ROM ; les options supplémentaires passent à snow-runner. `CMakeUserPresets.json`, non suivi, porte le chemin de la toolchain Retro68 : le recréer sur un autre poste à partir du preset `retro68`.

## Prochaine étape

Fait : M1 de bout en bout en émulation. Volume « Mamba » monté au démarrage, affiché et ouvert par le Finder, « Lisez-moi » lu par TeachText 1.2. Voir [Finder réel](notes/interface-externe-system6.md#finder-réel). Le volume a son icône de disque réseau et des informations justes grâce au driver `.Mamba` ([détail](notes/interface-externe-system6.md#icône-et-informations-du-volume)).

Fait aussi : un `Read` asynchrone est terminé 30 ticks plus tard par une VBL task qui saute à l'adresse de CmdDone gardée, d'après la convention d'AppleShare ([détail](notes/interface-externe-system6.md#appel-asynchrone-et-cmddone-différé)) ; 16 contrôles MambaTest.

Fait ensuite : uninstall par `Control` du driver `.Mamba`, refusé quand le volume est monté, transparent si un autre hook est chaîné au-dessus ; requête étrangère transmise ; requête locale servie après le CmdDone différé ; 21 contrôles avec et sans AppleShare ([détail](notes/interface-externe-system6.md#uninstall-et-coexistence-avec-appleshare)).

Fait aussi : arborescence avec dossiers, WDCB par `SetupWDCB`, chemins complets et relatifs, noms MacRoman sans casse, fichier de 8 Mo ; signature `$4244` pour que le Finder voie les dossiers ; 33 contrôles et navigation dans le vrai Finder ([détail](notes/interface-externe-system6.md#arborescence-et-noms)).

Fait aussi : attente async à la manière d'AppleShare ; parameter block sorti de la FSQueue et `FSBusy` libéré pendant l'attente ; au réveil, remise en tête, ou en queue de FSQueue si le File Manager est occupé ; VBL task one-shot ; 36 contrôles ([détail](notes/interface-externe-system6.md#appel-asynchrone-et-cmddone-différé)).

Fait aussi : matrice Plus et SE/30 × 6.0.8, 6.0.7 et 7.0.1, 36 contrôles partout (`scripts/snow-matrix.sh`) ; la SE/30 a révélé un bus error dans le journal de MambaTrace, corrigé.

Fait aussi : écriture sur le volume en mémoire. Création, écriture, EOF, renommage, déplacement, suppression, verrous et disque plein ; 51 contrôles dans les six cases. Dans le vrai Finder : copie de TeachText vers Mamba, TeachText lancé depuis Mamba, document enregistré, rouvert et recopié ([détail](notes/interface-externe-system6.md#écriture-sur-le-volume-en-mémoire)).

1. **Transport MacTCP (M3)** : MacTCP sous Snow sur DaynaPORT, échange TCP avec le Samba témoin.
   Fait le 17 octobre 2026, en émulation (Plus, 6.0.8) : driver DaynaPORT SCSI/Link 1.2.2 installé, AppleTalk sur EtherTalk par la PRAM, MacTCP configuré ; écho TCP vers l'hôte et **SMB2 NEGOTIATE accepté par le Samba témoin** (dialecte 2.1), sans libsmb2. Procédure, pièges et limites : [MacTCP sous Snow](notes/mactcp-snow.md). Depuis : transport asynchrone `src/net/tcp_stream.c` (routine de fin, délais, abandon) et banc automatique `scripts/network-bench.sh` ; 58 contrôles sur Plus et SE/30. Puis M4 : libsmb2 en sous-module `external/libsmb2` (4cce769), adaptateur sockets `src/net/socket_shim.c`, correctif gros-boutiste `patches/libsmb2/` ; **session SMB complète depuis MambaTest** (NTLMSSP, énumération, lecture de 64 Ko vérifiée), 64 contrôles sur Plus et SE/30 ([détail](notes/libsmb2-mactcp.md)). Les durées réseau sous Snow sont faussées par le NAT et l'accélération ; suite : M5, le volume Mamba servi par SMB.
   Puis M5, option C ([conception](notes/m5-conception.md)) : libsmb2 dans l'extension, sur une pile privée et un bloc du system heap, connectée par le `Control` 129 du driver `.Mamba`. **Volume SMB « temoin » monté, affiché et ouvert par le vrai Finder ; `Lisez-moi.txt` lu par TeachText.** MambaTest : 74 contrôles sur Plus et SE/30, sous 6.0.8 seulement (`MAMBA_FINDER=1 scripts/network-bench.sh` pour le Finder). Puis listage de dossier par morceaux, par l'API raw de libsmb2 : le pic du bloc de libsmb2 passe de 111 à 73 Ko. Et lecture anticipée de 16 Ko : 64 Ko lus en 1 483 ticks au lieu de 4 180 sur Plus ([E3 bis](notes/m5-conception.md#expériences)). Puis E4 : WDCB des sous-dossiers ; Finder Info (`AFP_AfpInfo`) et resource forks (`AFP_Resource`) lus par lots de requêtes composées ; ressource lue par le Resource Manager ; correctif libsmb2 0002 (`SMB2_MAX_VECTORS` à 32) ; double tampon d'envoi MacTCP ; 80 contrôles sur Plus et SE/30. Puis table d'extensions de Basilisk II pour les fichiers sans Finder Info (`src/extension/file_types.c`, 81 contrôles). Puis E5 : AAPL `readdirattr` (Finder Info dans le listage, 40 → 18 requêtes), énumération linéaire, positions d'icônes fournies ; `Dossier-200` s'ouvre en 8 à 15 s émulées au lieu de plusieurs minutes. Puis E6 : éviction LRU dans la table de 512 nœuds, avec des IDs stables (FileId, sinon hachage du parent et du nom), index par ID, valences de sous-dossiers différées ; 85 contrôles. Puis E7 : démontage = déconnexion, bloc et pile rendus au system heap par l'`accRun` du driver, volume glissé à la corbeille dans le Finder (`Eject` accepté), perte réseau (coupure ou silence) détectée avec des erreurs immédiates ensuite, journal de MambaTrace circulaire. Le critère d'acceptation est révisé : base 6.0.8, avec 6.0.7 et 7.0.1 en contrôle régulier ([critère de système](fr/project/roadmap.md#critère-de-système)). Mémoire mesurée sur un Plus de 4 Mo (E8) : Mamba prend environ 496 Ko aux applications (3,40 → 2,90 Mo libres) ; le system heap garde environ 27 Ko libres d'un seul tenant ; le bloc de libsmb2 rendu à la déconnexion ne revient qu'au system heap. Profil de production `Mamba` (E9) : sans le volume en mémoire, avec pile de 12 Ko, bloc de 112 Ko et `sysz` de 360 Ko ; il coûte 346 Ko aux applications au lieu de 496. Le banc le prend avec `MAMBA_INIT=build/retro68/Mamba.bin`. Suite proposée pour clore M5 :
   - un second serveur (Samba sans AAPL, partage macOS), puis le repli AppleDouble ;
   - les noms : `:`, plus de 31 octets, NFD.
2. **Coexistence avec un volume AFP monté** par AppleShare (Netatalk), quand le banc réseau sera prêt.

Banc : `scripts/snow-bench.sh --finder` garde le vrai Finder ; `MAMBA_APPLICATIONS` installe des applications (par exemple `build/snow/applications/TeachText-1.2.bin`, extrait de l'image MacPack de l'utilisateur : `/Users/john/Mac Classic/macpack/MacPack-20240825-RC1/boot.dsk`, dossier `:Utilities:`, où d'autres logiciels sont disponibles) ; `--double-click X,Y,MS`, `--click`, `--keys MS,SÉQUENCE` et `--screenshot-at MS` pilotent et photographient ; `--dump-deref 3F2,-4,41D0` et `scripts/trace-log.py` lisent le journal de MambaTrace.

En parallèle, sans dépendre de ce qui précède : déclarations MacTCP propres à Mamba ; driver DaynaPORT et MacTCP sous Snow vers le Samba témoin ; mesure des correctifs libsmb2 (`SMB2_MAX_VECTORS`, table d'erreurs NT, `NTLM_USER_FILE`).

## Prérequis sur le poste

| Élément | Emplacement et version |
| --- | --- |
| Toolchain Retro68 | `../Retro68-build/toolchain`, GCC 12.2.0, checkout Retro68 `83b9c8d2c5` ; hfsutils (`hmount`, `hcopy`, `hls`…) dans `toolchain/bin` ; pas de `MacTCP.h` |
| Rust | 1.95.0 par rustup dans `~/.cargo` ; le `PATH` du shell n'est pas modifié : préfixer `PATH="$HOME/.cargo/bin:$PATH"` |
| Snow.app 1.5.0 | `~/Documents/MacEmulator/Snow-1.5.0/app/Snow.app` ; archive vérifiée par SHA-256 (voir [snow-runner](../tools/snow-runner/README.md)) |
| ROM | `~/Documents/MacEmulator/ROMs/Old_World_Mac_Roms/` : Plus v3 `4D1F8172`, SE `B2E362A8`, SE FDHD `B306E171`, IIx/IIcx/SE/30 `97221136`, Quadra 800 `F1ACAD13` |
| Images système | `/Applications/Mini vMac/boot608.hda` : System 6.0.8, table de partitions Apple, client AppleShare de 1989, extension Responder. `build/snow/systemes/` (hors Git) : « System 6.0.7 HD.dsk », « System 7.0.1 HD.dsk » et `se30-video.rom` d'[Infinite Mac](https://github.com/mihaip/infinite-mac), avec leurs versions partitionnées `system6.0.7.hda` et `system7.0.1.hda`. D'autres systèmes y sont disponibles |
| Podman | 5.4.1, machine `podman-machine-default` arrêtée ; l'image Samba témoin se reconstruit au lancement |
| Outils hôte | CMake 4.3.3, Ninja 1.13.1, Apple clang 17.0.0, macOS 15.7.4 |
| Consignes RTK | `AGENTS.md` importe `/Users/john/.codex/RTK.md` ; les commandes shell sont préfixées par `rtk` |
| Dépôts voisins en lecture seule | `../shufflepuck-cybercafe` (méthodes Retro68), `../mac68k-rpi-circle` (Okapia, note AppleTalk/SMB), `../minivmac`, `../Retro68` |

À fournir par l'utilisateur : MacTCP 2.0.6, driver DaynaPORT compatible System 6, MacsBug, éventuellement les Universal Interfaces d'Apple.

## Reconstruire ce qui est hors Git

`build/` et `reference/` sont ignorés et se reconstruisent :

```bash
git submodule update --init
```

```bash
scripts/fetch-reference.sh libsmb2
```

```bash
experiments/libsmb2/run.sh m68k allege
```

```bash
cd tools/snow-runner && PATH="$HOME/.cargo/bin:$PATH" cargo build --release
```

Images 6.0.7 et 7.0.1, puis matrice :

```bash
python3 -I scripts/partition-image.py "/Applications/Mini vMac/boot608.hda" "build/snow/systemes/System 6.0.7 HD.dsk" build/snow/systemes/system6.0.7.hda
```

```bash
scripts/snow-matrix.sh
```

L'image de base du banc, `build/snow/base/system608-mamba.img`, est `boot608.hda` sans l'extension Responder ; la commande exacte est dans [snow-runner](../tools/snow-runner/README.md#image-de-base-system-6). Les sessions contre le Samba témoin demandent `podman machine start` puis `experiments/libsmb2/run.sh samba-start`.

## Pièges déjà rencontrés

- **Images disque.** Snow écrit dans les images SCSI par `mmap` : snow-runner n'attache que des copies. Ne jamais modifier une image ouverte par un émulateur.
- **hfsutils** garde son volume courant dans `$HOME/.hcwd` : lancer `hmount` avec `HOME` pointé vers un dossier de `build/`.
- **Cargo.lock de snow-runner** : repris de Snow v1.5.0, sans quoi la résolution échoue sur des versions retirées de crates.io.
- **Carte d'édition de liens Retro68** : `ld` la traduit selon la locale ; forcer `LC_ALL=C` avant de l'analyser.
- **Signature libsmb2** : `smb2_set_security_mode(SIGNING_REQUIRED)` ne fait qu'annoncer ; `smb2_set_sign()` fait signer.
- **Mini vMac** n'émule pas, d'après ses sources, les erreurs d'adresse du 68000 : les bugs d'alignement ne s'y voient pas.
- **`hls`** de hfsutils rend 0 même pour un chemin absent : tester la liste du dossier.
- **Contrôles d'écriture** : sur un volume externe, permission du FCB et verrouillage sont à la charge de l'external file system ; `ioACUser` doit être écrit à 0, sinon Standard File grise Save.
- **Réseau sous Snow** : AppleTalk ne se charge pas sur LocalTalk ; la PRAM `$E0`–`$E3` = `00 00 00 0A` (EtherTalk Phase 2) et `--pram` la conservent. MacTCP traite `127.0.0.1` comme son bouclage : viser l'adresse réelle de l'hôte, avec la passerelle `10.0.0.1`. Couper `scripts/tcp-relay.py` après chaque essai.
- **Bloc** : `scripts/ram-volume-forks.py` reconstruit les forks à partir de `--dump` des allocation blocks, des nœuds et de leur chaînage, dont les adresses sont dans l'en-tête du journal ; `--drag` copie dans le Finder.
- **VBL task** : le Vertical Retrace Manager retire une tâche laissée à `vblCount` 0 ; la ROM du Plus recalcule le compteur initial selon la phase.
- **SE/30** : une lecture à une adresse non initialisée passe sur Plus (repli 24 bits) mais fait un bus error ; les instants de snow-runner sont en millisecondes émulées, converties selon le modèle.
- **Snow** journalise au démarrage une instruction illégale en ROM (`$00400594`) et un registre SCC non implémenté, sans effet constaté.

## Décisions en attente de l'utilisateur

- Pousser `etat-initial` sur `origin` et l'intégrer à `main`.
- Budget résident cible sur Mac Plus, et place de Windows parmi les serveurs visés.

Le rapport détaillé de la sonde de compilation libsmb2 est resté hors dépôt, dans les notes de session ; ses chiffres utiles sont reportés dans la roadmap.
