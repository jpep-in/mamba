# Mesures libsmb2 avant intégration

Expérience liée à la [décision libsmb2](../../docs/fr/notes/2026-10-16-libsmb2-probe.md) : libsmb2 adaptée est la voie principale, un fork réduit le repli. Ce dossier mesure ce qui départagera les deux sans rien exécuter sur Macintosh :

1. les allocations d'une session SMB en lecture seule, sur l'hôte ;
2. la taille d'une ressource de code plate liée par Retro68 pour 68000, et la pile des fonctions.

libsmb2 est épinglée à `4cce7691d2281dc9ecf0e5fa4d8d2f4860031df2` dans [run.sh](run.sh). Le script en prépare une copie dans `build/libsmb2/src`, depuis `reference/libsmb2` si elle contient cette révision, sinon depuis GitHub ; `reference/` n'est ni modifié ni compilé. Tous les produits restent dans `build/libsmb2/`, ignoré par Git. Ce n'est pas l'intégration M4 : aucune source libsmb2 n'entre dans le dépôt.

## Commandes

Taille liée par Retro68, telle quelle puis allégée :

```bash
experiments/libsmb2/run.sh m68k
```

```bash
experiments/libsmb2/run.sh m68k allege
```

Programme de session hôte :

```bash
experiments/libsmb2/run.sh host
```

Session contre le serveur Samba témoin, qui demande une machine Podman démarrée et télécharge l'image `alpine:3.20` au premier lancement :

```bash
podman machine start
```

```bash
experiments/libsmb2/run.sh samba-start
```

```bash
experiments/libsmb2/run.sh samba-session -v 3.02 -c 4096
```

```bash
experiments/libsmb2/run.sh samba-session -d Dossier-200 -m
```

```bash
experiments/libsmb2/run.sh samba-stop
```

Le mot de passe du compte `mamba` est généré dans `build/libsmb2/samba/test.env`, jamais versionné. Pour un partage macOS ou un NAS, saisir le mot de passe sans le laisser dans l'historique, puis viser un fichier existant :

```bash
read -rs MAMBA_SMB_PASSWORD && export MAMBA_SMB_PASSWORD
```

```bash
experiments/libsmb2/run.sh session -v 3.02 smb://utilisateur@serveur/partage/dossier/fichier
```

Options de session : `-v` dialecte (`2.02`, `2.10`, `3.0`, `3.02`, `3.1.1`, `any`), `-s` signature exigée, `-e` chiffrement, `-c` taille de lecture, `-d` dossier à énumérer, `-m` lecture du flux `AFP_AfpInfo`. `MAMBA_ALLOC_LIMIT=<octets>` refuse les allocations au-delà d'un volume vivant donné.

Contrôle de lecture : `temoin-64k.txt` doit donner `cksum : 1434117245 65536`, valeur obtenue sur l'hôte avec la commande du `Containerfile` :

```bash
yes "Mamba temoin 0123456789abcdef" | head -c 65536 | cksum
```

## Méthode

**Hôte** (`host/`). libsmb2 est compilée pour macOS avec [alloc_shim.h](host/alloc_shim.h) inclus de force : `malloc`, `calloc`, `realloc`, `free`, `strdup`, `asprintf` et `vasprintf` passent par [mamba_alloc.c](host/mamba_alloc.c), qui note la taille de chaque bloc. [session_probe.c](host/session_probe.c) appelle l'API asynchrone que Mamba utilisera et découpe la session en phases : contexte, connexion (négociation, authentification, partage), énumération, `stat`, lecture, Finder Info, déconnexion, destruction. Pour chaque phase : allocations, libérations, octets demandés, pic et volume vivant en fin de phase.

**68000** (`m68k/`). Les 53 `lib/*.c` sont compilés en `-m68000 -Os -ffunction-sections -fdata-sections -fstack-usage`. [net_stub.h](m68k/net_stub.h) déclare les types réseau absents du SDK, [net_stubs.c](m68k/net_stubs.c) remplace les fonctions réseau par des échecs `ENOSYS`, et [entry.c](m68k/entry.c) référence les 26 fonctions de l'API asynchrone en lecture seule. L'édition de liens `-Wl,--mac-flat -Wl,--gc-sections` produit `mesure.flt`, ressource plate non exécutable ; [mapsum.py](m68k/mapsum.py) répartit la carte par objet. La variante `allege` redirige à la compilation la famille `printf` vers les versions entières de newlib (`asiprintf`, `siprintf`, `sniprintf`, `vsniprintf`, `vasiprintf`) et retire les noms MacsBug ; la prise en charge de `%ll` par ces versions n'est pas vérifiée.

## Résultats du 16 octobre 2026

Environnement : macOS 15.7.4, Apple clang 17.0.0, CMake 4.3.3, Ninja 1.13.1, GCC 12.2.0 de Retro68 (checkout `83b9c8d2c5`), Podman 5.4.1.

### Ressource plate Retro68 — constaté

| Octets | Telle quelle | Allégée |
| --- | ---: | ---: |
| **Fichier `mesure.flt`** | **174 002** | **137 541** |
| Objets libsmb2 : code / données constantes / données | 82 308 / 30 840 / 204 | 82 308 / 30 840 / 204 |
| dont `errors.c` (textes des statuts NT) : code / données constantes | 7 470 / 15 698 | 7 470 / 15 698 |
| newlib : code / données constantes / données | 33 020 / 2 632 / 1 426 | 11 904 / 2 020 / 1 066 |
| libgcc : code | 6 750 | 3 096 |
| Runtime Retro68 : code | 1 070 | 1 016 |
| Noms MacsBug | 9 992, dans le fichier | 9 430, retirés du fichier |
| `.bss` | 40 | 40 |

Liaison sans symbole manquant ni erreur. Un seul avertissement dans la variante telle quelle : déclaration implicite d'`asprintf` dans `libsmb2.c:1298`. Le reste du fichier, environ 4 Ko, correspond à la table de relocation et à de petites sections annexes (déduit de la différence, non détaillé).

Pile la plus profonde par fonction (`-fstack-usage`) : `smb2_read_data` 2 164 o, `smb2_write_to_socket` 2 104 o, `share_enum_send_request` 1 168 o, `smb2_parse_url` 1 080 o, `smb2_init_context` 1 068 o, `SHA384_512ProcessMessageBlock` 828 o, `smb2_derive_key` 504 o, `smb2_calc_signature` 500 o.

Enseignements :

- **newlib pèse 37 Ko dans la variante telle quelle.** `asprintf`, `sprintf`, `snprintf` et `vsnprintf` tirent le `printf` complet avec flottants (`svfprintf`, `dtoa`, `mprec`, `assert`). La redirection vers les versions entières retire environ 26 Ko de code sans toucher aux sources.
- **`init.c` lit un fichier de mot de passe par stdio.** `fopen`, `fgets` et `getenv` servent `NTLM_USER_FILE` ; `time` et `srandom` sont aussi appelés. Dans un hook File Manager, stdio réentrerait dans le File Manager : ce chemin devra être neutralisé par un correctif. Il reste présent dans la variante allégée.
- **La table d'erreurs NT est le plus gros poste élaguable**, 23 Ko ; sans elle, les objets libsmb2 tomberaient vers 90 Ko (estimé).
- **Une pile privée est nécessaire** : deux fonctions du transport dépassent 2 Ko chacune, avant leurs appelants.

### Sessions hôte contre le Samba témoin — constaté

Banc : machine Podman `applehv` (Fedora 41, noyau 6.12.13, arm64), image `mamba-samba-temoin` `53b84d7b8437` construite sur Alpine 3.20.10 avec Samba 4.19.9, modules `catia fruit streams_xattr` et `fruit:metadata = stream`. Le Finder Info témoin de `temoin-64k.txt` (type `TEXT`, créateur `ttxt`) est posé par [entrypoint.sh](samba/entrypoint.sh). Depuis M5 (E4), il y a aussi `Avec-ressources`, avec le même Finder Info et une resource fork de 333 octets (`fruit:resource = stream`) ; les mesures ci-dessous sont antérieures. Tous les octets ci-dessous sont mesurés sur l'hôte 64 bits.

**Matrice des dialectes**, énumération de la racine (5 entrées) puis lecture de `temoin-64k.txt` par blocs de 4 096 octets :

| Dialecte | Connexion : allocations / pic | Lecture 64 Ko : allocations / octets demandés | Allocations totales | Pic global |
| --- | --- | --- | ---: | ---: |
| 2.02 | 52 / 34 694 | 98 / 241 788 | 225 | 58 145 |
| 2.02 signé | 53 / 34 694 | 98 / 241 788 | 226 | 58 161 |
| 2.10 | 52 / 34 694 | 98 / 241 788 | 225 | 58 145 |
| 2.10 signé | 53 / 34 694 | 98 / 241 788 | 226 | 58 161 |
| 3.02 | 52 / 34 694 | 98 / 241 788 | 225 | 58 145 |
| 3.02 signé | 56 / 34 694 | 136 / 311 233 | 287 | 58 313 |
| 3.1.1 | 57 / 34 694 | 98 / 241 788 | 230 | 58 161 |
| 3.1.1 signé | 58 / 34 694 | 136 / 311 233 | 289 | 58 313 |

Les huit sessions négocient le dialecte demandé, lisent `cksum : 1434117245 65536` et ne laissent aucun octet alloué après destruction.

**Énumération de `Dossier-200` et Finder Info**, dialecte 3.1.1 sans signature :

| Phase | Allocations | Octets demandés | Pic | Remarque |
| --- | ---: | ---: | ---: | --- |
| Contexte | 8 | 7 389 | 7 389 | |
| Connexion | 57 | 54 433 | 34 694 | négociation, NTLMSSP, partage |
| Énumération | 429 | 99 244 | 81 064 | 202 entrées, `.` et `..` compris |
| `stat` | 27 | 51 304 | 58 161 | |
| Lecture | 98 | 241 788 | 20 384 | 16 blocs de 4 096 octets |
| Finder Info | 17 | 38 471 | 20 420 | `AFP_AfpInfo` lu : `TEXT` / `ttxt` |
| Déconnexion | 7 | 25 184 | 32 621 | |

Total : 643 allocations, autant de libérations, plus grand bloc de 22 572 octets. Avec signature : 708 allocations, pic de 81 162 octets. En 2.02 : 638 allocations, pic de 81 048 octets. Le Finder Info est lu dans les trois cas.

**Essais complémentaires :**
- lecture par blocs de 16 384 octets (3.1.1) : 38 allocations au lieu de 98, même pic de 20 384 octets ;
- `MAMBA_ALLOC_LIMIT=60000` sur `Dossier-200` : l'énumération échoue proprement (« Failed to allocate dirent_internal »), la déconnexion se déroule normalement et rien ne reste alloué.

**Correspondance hôte → 68000.** Tailles sur l'hôte (`sizeof`) : `smb2_context` 7 280 o, `smb2_pdu` 12 576 o, `smb2_io_vectors` 6 168 o, `smb2_iovec` 24 o, `smb2dirent` 104 o. La sonde de compilation relève 4 060 o et 6 368 o pour le contexte et la requête sur 68000. Les nombres d'allocations et leurs durées de vie se transposent ; les octets de l'hôte majorent ceux du Macintosh.

Enseignements :

- **Les pics transitoires viennent des requêtes en cours.** Le pic de `stat`, 50 720 octets au-dessus du repos, correspond à quatre `smb2_pdu` simultanées. Sur 68000, cela ferait environ 25 Ko (estimé). Ramener `SMB2_MAX_VECTORS` de 256 à 16 est le levier principal ; ce sera un correctif.
- **`smb2_opendir` charge tout le dossier.** 202 entrées occupent 73,6 Ko au-dessus du repos, plus un bloc contigu de 22 572 octets pour la réponse `QUERY_DIRECTORY`. Mamba devra énumérer en flux par l'API bas niveau, avec un tampon de réponse borné.
- **La signature HMAC-SHA256 des dialectes 2.x n'ajoute aucune allocation en lecture ; AES-CMAC en 3.x en ajoute 38 pour 16 lectures**, environ deux par message.
- **Une allocation refusée est gérée proprement** dans le seul chemin testé, l'énumération.
- **Piège d'API.** `smb2_set_security_mode(SIGNING_REQUIRED)` ne fait qu'annoncer la signature, c'est `smb2_set_sign()` qui fait signer. Une première série signée avait échoué : Samba rejetait des signatures nulles (« Bad SMB2 signature »). La sonde appelle désormais les deux.
- Chaque session se termine par « Read from socket failed, errno:9 » : le serveur ferme la connexion après la déconnexion du partage. Le message vient de la boucle de la sonde et n'altère pas les mesures.

**Non exécuté :** partage macOS, NAS, serveur Windows ; exécution sur 68000 ; Finder Info d'un dossier entier ; extension AAPL, que libsmb2 ne demande pas.

## Suite

- Mêmes sessions contre un partage macOS, puis un NAS disponible.
- Correctifs à mesurer avant M4 : `SMB2_MAX_VECTORS`, table d'erreurs NT, chemin `NTLM_USER_FILE`, puis énumération en flux par l'API bas niveau.
- Coût du Finder Info pour tout un dossier, avec requêtes composées, et apport de l'extension AAPL.
