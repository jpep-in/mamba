# ST-02 · Sonde de compilation de libsmb2

[English](../../en/notes/st-02-libsmb2-probe.md)

Compilation d'essai hors dépôt, puis mesures sur l'hôte. Statut : compilé ; sessions exécutées sur l'hôte, non sur le Macintosh.

Compilation d'essai du 16 octobre 2026, hors dépôt et **sans exécution** : libsmb2 `4cce7691d2281dc9ecf0e5fa4d8d2f4860031df2`, GCC 12 de Retro68, `-m68000 -Os -ffunction-sections -fdata-sections`, sources amont inchangées.

| Mesure | Résultat | Statut |
| --- | --- | --- |
| Compilation des 53 `lib/*.c` | 49/53 sans complément ; 53/53 avec un en-tête de déclarations d'environ 110 lignes. Échecs initiaux : `socket.c`, `sync.c`, `libsmb2.c` (sockets et `poll` absents du SDK), `aes.c` (`aes.h` n'inclut pas `<stdint.h>`) | Constaté |
| Taille totale | Code 127 104 o, données constantes 38 377 o, noms MacsBug 14 240 o, `.data` 208 o, `.bss` 24 o | Constaté, avec le script de liens m68k générique et non celui de Retro68 |
| Client lecture seule | 120,7 Ko sans modification ; 96,4 Ko en neutralisant serveur et commandes d'écriture par `--wrap` ; 74 Ko sans la table d'erreurs NT | Constaté sur des binaires de mesure non exécutables |
| Objets et pile | `struct smb2_context` 4 060 o ; `struct smb2_pdu` 6 368 o par requête en vol ; jusqu'à 2 164 o de pile dans `smb2_read_data` | Constaté statiquement |
| Symboles à fournir | 15 fonctions réseau/POSIX absentes ; 10 suffisent en lecture seule : `socket`, `connect`, `getsockopt`, `setsockopt`, `fcntl`, `close`, `readv`, `writev`, `getaddrinfo`, `freeaddrinfo`. Les helpers libgcc 64 bits sont présents | Constaté |
| Allocations | Environ 265 sites (`malloc` 71, `calloc` 120, `strdup` 30, `realloc` 1, `smb2_alloc_*` 42), tous via la libc et donc substituables à l'édition de liens | Constaté ; substitution non essayée |
| Alignement | Aucune structure `packed` ; 13 lectures UTF-16 par `uint16_t *` calculé depuis le tampon reçu, dont 9 côté client. Un décalage impair envoyé par le serveur provoquerait une erreur d'adresse sur 68000 ; trois fonctions à corriger | Déduit du code, non exécuté |
| Liaison Retro68 `--mac-flat`, API lecture seule | Ressource plate de 174 002 o ; 137 541 o avec le `printf` entier de newlib et sans noms MacsBug, sources inchangées. Objets libsmb2 : 82 308 o de code et 30 840 o de données constantes, dont 23 168 o pour la table d'erreurs NT | Constaté, ressource non exécutable ([détail](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md#résultats-du-16-octobre-2026)) |
| Dépendances libc | `asprintf`, `sprintf`, `snprintf`, `vsnprintf` tirent le `printf` flottant de newlib (environ 26 Ko de code) ; `init.c` lit `NTLM_USER_FILE` par `fopen`/`fgets`, donc stdio, à neutraliser pour un hook File Manager | Constaté dans la carte d'édition de liens |
| Sessions hôte, Samba 4.19.9 | Dialectes 2.02, 2.10, 3.02 et 3.1.1, avec et sans signature : lecture exacte de 64 Ko, aucune fuite. Pics transitoires dominés par les requêtes en cours (quatre pendant un `stat`) ; `smb2_opendir` charge tout le dossier (202 entrées : 73,6 Ko sur l'hôte, plus un bloc contigu de 22,5 Ko) ; Finder Info lu par `AFP_AfpInfo` ; allocation refusée gérée proprement | Constaté sur l'hôte 64 bits ([détail](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md#sessions-hôte-contre-le-samba-témoin--constaté)) |

**Décision : libsmb2 adaptée est la voie principale.** Sources amont intactes en sous-module, adaptateur MacTCP pour les dix fonctions de transport sur le modèle `smb2_net_*` déjà employé par libsmb2 pour Wii/GameCube/NDS, allocateur sur un bloc fixe substitué à l'édition de liens, correctifs d'alignement et d'élagage minimes dans `patches/libsmb2/`. Motifs : la valeur de libsmb2 tient dans ses encodeurs et décodeurs, NTLMSSP, signature, crédits et requêtes composées, éprouvés contre des serveurs réels ; le brief exclut une réimplémentation prématurée du protocole ; la taille relevée paraît compatible avec un Mac Plus de 4 Mo.

**Repli : fork réduit.** Reprendre les primitives autonomes (MD4, MD5, HMAC, SHA, AES, ASN.1, UTF-16, horodatages, environ 15,5 Ko) et le codage des commandes utiles avec un modèle mémoire propre, seulement si la mesure sur cible dépasse le budget résident ou si l'adaptateur exige de réécrire au-delà du rôle de `socket.c`. La sonde, qui recommandait ce fork en voie principale, estimait un client minimal à 22–32 Ko de code ; cette estimation n'est pas une mesure.

**Estimation à confirmer, sans engagement :** 110–160 Ko de code et données constantes, 20–30 Ko de contexte et requêtes, 8–16 Ko de tampon de flux MacTCP, soit 150–250 Ko résidents hors caches. Un Mac Plus de 1 ou 2,5 Mo ne serait alors pas une cible.

Contraintes valables quelle que soit l'implémentation : le client SMB ne s'exécute qu'au niveau tâche ; un hook File Manager tourne sur la pile de l'application appelante, d'où une pile privée probable ; aucun appel au Memory Manager pendant un appel File Manager, une application pouvant passer un handle déréférencé comme tampon.

La taille liée par Retro68 et les sessions hôte contre Samba sont mesurées. Conséquences pour l'adaptation : ramener `SMB2_MAX_VECTORS` à une valeur basse, énumérer les dossiers en flux par l'API bas niveau plutôt que par `smb2_opendir`, appeler `smb2_set_sign()` pour signer (annoncer `SIGNING_REQUIRED` ne suffit pas). Restent les sessions contre macOS et un NAS, puis la mesure des correctifs. Procédure et résultats : [experiments/libsmb2](https://github.com/jpep-in/mamba/blob/4673f40/experiments/libsmb2/README.md). La sonde a quitté le dépôt le 3 novembre 2026 ; elle se reconstruit depuis la révision `4673f40`, et le Samba témoin se trouve désormais dans [scripts/samba](../../../scripts/samba/).

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code ST-02 ; liens et noms de fichiers mis à jour. |
| 3 novembre 2026 | Sonde retirée du dépôt : ses fichiers restent à la révision `4673f40` ; Samba témoin déplacé dans `scripts/samba`. |
