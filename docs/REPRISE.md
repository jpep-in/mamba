# Reprise du travail

État au **16 octobre 2026**, branche locale `etat-initial`, non poussée ; `main` reste au commit initial. Ce document permet de reprendre sans l'historique des conversations. La [planification](ROADMAP.md) reste la référence pour les jalons, hypothèses et décisions.

## Où en est le projet

Aucun code Macintosh de Mamba n'existe encore : ni squelette CMake, ni application de diagnostic, ni extension. Le travail fait prépare M0 et réduit deux risques :

| Acquis | Où | Statut |
| --- | --- | --- |
| Consignes, brief, planification, index des manuels | [AGENTS.md](../AGENTS.md), [brief](../Mamba_Codex_Brief.md), [ROADMAP.md](ROADMAP.md), [manuels](references/manuals/README.md) | Rédigé |
| Revue des pistes : lacunes, précédents, orientations | [ROADMAP §5](ROADMAP.md#5-hypothèses-expériences-et-décisions-à-prendre) et [Précédents et orientations](ROADMAP.md#précédents-et-orientations) | Proposé, sources citées |
| Catalogue des dépôts d'étude, clonés à la demande dans `reference/` | [scripts/fetch-reference.sh](../scripts/fetch-reference.sh) | libsmb2 `4cce769` clonée localement |
| Décision libsmb2 : adaptée en voie principale, fork réduit en repli | [Sonde libsmb2 et décision](ROADMAP.md#sonde-libsmb2-et-décision), [experiments/libsmb2](../experiments/libsmb2/README.md) | Mesuré : liaison Retro68, sessions hôte contre Samba 4.19.9 |
| Banc Snow v1.5.0 piloté sans fenêtre | [tools/snow-runner](../tools/snow-runner/README.md) | Constaté : ROM Plus v3 et System 6.0.8 démarrent jusqu'au Finder |

Cases M0 restantes : squelette Retro68/CMake, application de diagnostic, lancement sous 6.0.7, documentation complète du banc, note d'interface externe System 6.

## Prochaine étape : MambaTest et la boucle de test

1. **Application MambaTest (Retro68, M0).** Diagnostic en texte sur le port modem : `SysEnvirons` (machine, système), `FreeMem`, taille du tas système, valeur de `ToExtFS` (`$3F2`), parcours de la file des volumes et de la file des lecteurs, présence des pilotes `.XPP` (AppleShare) et `.IPP` (MacTCP). Écriture par le pilote `.AOut`, puis un marqueur de fin, par exemple `MAMBA-FIN`.
2. **Lancement au démarrage.** Le plus simple, à vérifier : dans une copie de l'image de base, renommer le Finder et installer MambaTest sous le nom `Finder`, que les blocs de démarrage lancent par défaut. Retro68 fait l'équivalent avec AutoQuit dans `LaunchAPPL/Client/MiniVMac.cc`. Copier avec `hcopy -m` pour préserver les forks.
3. **Boucle complète.** `snow-runner --until MAMBA-FIN` ; la sortie du port modem arrive dans `serie-a.log`. Code de sortie 2 si le marqueur n'arrive pas.
4. **Squelette CMake et presets** sur le modèle de Shufflepuck, en séparant presets partagés et chemins du poste.
5. **Puis :** image System 6.0.7, modèles SE et SE/30 ; traceur d'AppleShare et note d'interface externe ; M1.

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

- Lire ou non supermario (code Apple sans licence, en lecture seule).
- Pousser `etat-initial` sur `origin` et l'intégrer à `main`.
- Budget résident cible sur Mac Plus, et place de Windows parmi les serveurs visés.

Le rapport détaillé de la sonde de compilation libsmb2 est resté hors dépôt, dans les notes de session ; ses chiffres utiles sont reportés dans la roadmap.
