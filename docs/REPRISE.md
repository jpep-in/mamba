# Reprise du travail

État au **16 octobre 2026**, branche locale `etat-initial`, non poussée ; `main` reste au commit initial. Ce document permet de reprendre sans l'historique des conversations. La [planification](ROADMAP.md) reste la référence pour les jalons, hypothèses et décisions.

## Où en est le projet

Le premier code Macintosh existe : le squelette CMake et l'application de diagnostic MambaTest, exécutée sous Snow sur Plus et SE. Aucune extension ni volume Mamba n'existe encore.

| Acquis | Où | Statut |
| --- | --- | --- |
| Consignes, brief, planification, index des manuels | [AGENTS.md](../AGENTS.md), [brief](../Mamba_Codex_Brief.md), [ROADMAP.md](ROADMAP.md), [manuels](references/manuals/README.md) | Rédigé |
| Revue des pistes : lacunes, précédents, orientations | [ROADMAP §5](ROADMAP.md#5-hypothèses-expériences-et-décisions-à-prendre) et [Précédents et orientations](ROADMAP.md#précédents-et-orientations) | Proposé, sources citées |
| Catalogue des dépôts d'étude, clonés à la demande dans `reference/` | [scripts/fetch-reference.sh](../scripts/fetch-reference.sh) | libsmb2 `4cce769` clonée localement |
| Décision libsmb2 : adaptée en voie principale, fork réduit en repli | [Sonde libsmb2 et décision](ROADMAP.md#sonde-libsmb2-et-décision), [experiments/libsmb2](../experiments/libsmb2/README.md) | Mesuré : liaison Retro68, sessions hôte contre Samba 4.19.9 |
| Banc Snow v1.5.0 piloté sans fenêtre | [tools/snow-runner](../tools/snow-runner/README.md) | Constaté : ROM Plus v3 et System 6.0.8 démarrent jusqu'au Finder |
| Squelette CMake, MambaTest et MambaTrace, boucle de test | [CMakeLists.txt](../CMakeLists.txt), [MambaTest.c](../src/mambatest/MambaTest.c), [MambaTrace.c](../src/mambatrace/MambaTrace.c), [scripts/banc-snow.sh](../scripts/banc-snow.sh) | Exécuté sous Snow (Plus, SE), environ 1,2 s par essai ; constats dans la [roadmap M0](ROADMAP.md#m0--infrastructure-et-faisabilité) |

Cases M0 restantes : lancement sous 6.0.7 (image à fournir), fenêtre minimale ou écart assumé, SE/30, documentation complète du banc, note d'interface externe System 6.

## Boucle de test

```bash
cmake --preset retro68-local
```

```bash
scripts/banc-snow.sh
```

Le script reconstruit MambaTest, dérive au besoin l'image de base sans Responder, installe l'application comme Finder d'une copie, démarre Snow sans fenêtre et affiche le port modem jusqu'à `MAMBA-FIN`. `MAMBA_ROM` choisit la ROM ; les options supplémentaires passent à snow-runner. `CMakeUserPresets.json`, non suivi, porte le chemin de la toolchain Retro68 : le recréer sur un autre poste à partir du preset `retro68`.

## Prochaine étape

État : MambaTrace sert en principe le volume en lecture seule (catalogue, `Open`, `Read`, `GetEOF`, `GetFPos`, `SetFPos`, `Close`, démontage, refus d'écriture), mais **ce service n'est pas validé** : le montage par `NoMacDskErr` se bloque. Voir [Blocage du montage](notes/interface-externe-system6.md#blocage-du-montage-par-nomacdskerr) et le [contrat d'après les sources d'époque](notes/interface-externe-system6.md#contrat-daprès-les-sources-dépoque).

1. **Montage par lecteur propre** : MambaTrace inscrit un élément de lecteur avec `dQFSID` = `'MM'` ; `PBMountVol` sur ce lecteur monte le volume en mémoire, sans disquette ni lecture imbriquée.
2. **`Open` avec le FCB fourni dans D1**, conformément au contrat ; puis validation des contrôles M1 de MambaTest.
3. **Lire avant d'essayer** : `MountVol`, `Open` et `Close` dans `OS/HFS/TFSVOL.a`, `TFSRFN*.a` et `FileMgrHooks.a` de SuperMario ; noter les conventions dans la note d'interface.
4. **Asynchrone**, puis **Finder** réel, puis System 6.0.7 et SE/30.

En parallèle, sans dépendre de ce qui précède : déclarations MacTCP propres à Mamba ; pilote DaynaPORT et MacTCP sous Snow vers le Samba témoin ; mesure des correctifs libsmb2 (`SMB2_MAX_VECTORS`, table d'erreurs NT, `NTLM_USER_FILE`).

## Prérequis sur le poste

| Élément | Emplacement et version |
| --- | --- |
| Toolchain Retro68 | `../Retro68-build/toolchain`, GCC 12.2.0, checkout Retro68 `83b9c8d2c5` ; hfsutils (`hmount`, `hcopy`, `hls`…) dans `toolchain/bin` ; pas de `MacTCP.h` |
| Rust | 1.95.0 par rustup dans `~/.cargo` ; le `PATH` du shell n'est pas modifié : préfixer `PATH="$HOME/.cargo/bin:$PATH"` |
| Snow.app 1.5.0 | `~/Documents/MacEmulator/Snow-1.5.0/app/Snow.app` ; archive vérifiée par SHA-256 (voir [snow-runner](../tools/snow-runner/README.md)) |
| ROM | `~/Documents/MacEmulator/ROMs/Old_World_Mac_Roms/` : Plus v3 `4D1F8172`, SE `B2E362A8`, SE FDHD `B306E171`, IIx/IIcx/SE/30 `97221136`, Quadra 800 `F1ACAD13` |
| Images système | `/Applications/Mini vMac/boot608.hda` : System 6.0.8, table de partitions Apple, client AppleShare de 1989, extension Responder. Pas d'image 6.0.7 |
| Podman | 5.4.1, machine `podman-machine-default` arrêtée ; l'image Samba témoin se reconstruit au lancement |
| Outils hôte | CMake 4.3.3, Ninja 1.13.1, Apple clang 17.0.0, macOS 15.7.4 |
| Consignes RTK | `AGENTS.md` importe `/Users/john/.codex/RTK.md` ; les commandes shell sont préfixées par `rtk` |
| Dépôts voisins en lecture seule | `../shufflepuck-cybercafe` (méthodes Retro68), `../mac68k-rpi-circle` (Okapia, note AppleTalk/SMB), `../minivmac`, `../Retro68` |

À fournir par l'utilisateur : image System 6.0.7, MacTCP 2.0.6, pilote DaynaPORT compatible System 6, MacsBug, éventuellement les Universal Interfaces d'Apple.

## Reconstruire ce qui est hors Git

`build/` et `reference/` sont ignorés et se reconstruisent :

```bash
scripts/fetch-reference.sh libsmb2
```

```bash
experiments/libsmb2/run.sh m68k allege
```

```bash
cd tools/snow-runner && PATH="$HOME/.cargo/bin:$PATH" cargo build --release
```

L'image de base du banc, `build/snow/base/system608-mamba.img`, est `boot608.hda` sans l'extension Responder ; la commande exacte est dans [snow-runner](../tools/snow-runner/README.md#image-de-base-system-6). Les sessions contre le Samba témoin demandent `podman machine start` puis `experiments/libsmb2/run.sh samba-start`.

## Pièges déjà rencontrés

- **Images disque.** Snow écrit dans les images SCSI par `mmap` : snow-runner n'attache que des copies. Ne jamais modifier une image ouverte par un émulateur.
- **hfsutils** garde son volume courant dans `$HOME/.hcwd` : lancer `hmount` avec `HOME` pointé vers un dossier de `build/`.
- **Cargo.lock de snow-runner** : repris de Snow v1.5.0, sans quoi la résolution échoue sur des versions retirées de crates.io.
- **Carte d'édition de liens Retro68** : `ld` la traduit selon la locale ; forcer `LC_ALL=C` avant de l'analyser.
- **Signature libsmb2** : `smb2_set_security_mode(SIGNING_REQUIRED)` ne fait qu'annoncer ; `smb2_set_sign()` fait signer.
- **Mini vMac** n'émule pas, d'après ses sources, les erreurs d'adresse du 68000 : les bugs d'alignement ne s'y voient pas.
- **Snow** journalise au démarrage une instruction illégale en ROM (`$00400594`) et un registre SCC non implémenté, sans effet constaté.

## Décisions en attente de l'utilisateur

- Pousser `etat-initial` sur `origin` et l'intégrer à `main`.
- Budget résident cible sur Mac Plus, et place de Windows parmi les serveurs visés.

Le rapport détaillé de la sonde de compilation libsmb2 est resté hors dépôt, dans les notes de session ; ses chiffres utiles sont reportés dans la roadmap.
