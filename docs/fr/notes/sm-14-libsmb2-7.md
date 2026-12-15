# SM-14 · Passage à libsmb2 7

[English](../../en/notes/sm-14-libsmb2-7.md)

Banc : Snow 85608d8, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Révision `dc89ca8`. Statut : compilé, exécuté en émulation, pas encore sur matériel.

## Objet

libsmb2 était épinglée sur `4cce769` (14 octobre 2026), une révision de `master` postérieure à la version 6.2. L'amont a publié depuis 6.3, 6.3.1 et 6.3.2 sur la branche de maintenance `libsmb2-6-branch`, puis 7.0.0 sur `master` le 19 novembre 2026. Cette note examine les 271 commits qui séparent `4cce769` de `6923153` (14 décembre 2026), vérifie les patches de `patches/libsmb2/` et consigne les essais de Mamba sur la nouvelle révision.

## Ligne de version

La note de version de 7.0.0 annonce une rupture d'API et d'ABI : la liste des partages devient l'API `smb2_share_enum_*()`, signalée par `LIBSMB2_SRVSVC_V2`. Constaté dans les sources : `4cce769` définit déjà `LIBSMB2_SRVSVC_V2`, et Mamba appelle `smb2_share_enum_async` avec `struct smb2_share_enum_reply`. `4cce769` est un ancêtre du tag `libsmb2-7.0.0` et n'a en commun avec la ligne 6.x que ce qui précède 6.2 : 430 de ses commits manquent à `libsmb2-6.3.2`. La branche 6.x, maintenue pour les correctifs de sécurité, demanderait donc de réécrire la liste des partages du Chooser. Les autres changements d'API de 7.0.0 (`smb2_set_seal`, `smb2_notify_change_filehandle_async`, contextes d'un serveur, soname) ne concernent pas Mamba, qui lie libsmb2 statiquement.

La révision retenue, `6923153`, ajoute à 7.0.0 des correctifs utiles à Mamba : lecture des unités UTF-16 sans accès non aligné (`e732be8`), données alignées comme `calloc()` les rend (`76851db`), tampon de réception libéré deux fois (`c8d4f05`), un seul élément d'une réponse composée ignoré au lieu de la chaîne (`6923153`), connexion fermée quand une PDU expire à moitié écrite (`e839cf0`).

libdcerpc 1.0.0, publiée avec 7.0.0, est une bibliothèque de DCE/RPC rangée dans le dossier `libdcerpc/` du même dépôt. Mamba ne la compile pas : `CMakeLists.txt` ne prend que `lib/*.c`, et `lib/smb2-share-enum.c` code lui-même l'appel srvsvc.

## Patches

Chaque patch, appliqué par `patch --dry-run` à `6923153`, s'applique. Pour les hunks appliqués avec fuzz, l'emplacement a été relu dans le fichier produit.

| Patch | Application | Encore utile |
| --- | --- | --- |
| 0001 portable-endian | sans décalage | oui : fichier inchangé, toujours sans branche GCC gros-boutiste |
| 0002 SMB2_MAX_VECTORS | fuzz 2, emplacement juste | oui : toujours 256 sans `#ifndef` |
| 0003 horodatage NTLMv2 | décalages seulement | oui : le client lit toujours son horloge ; `MsvAvTimestamp` n'est écrit que par le serveur |
| 0004 SHA-256 68000 | sans décalage | oui : fichier inchangé |
| 0005 réponses non vérifiées | fuzz 2, emplacement juste | oui : la condition amont a gagné une clause propre au serveur, le test de Mamba s'y insère |
| 0006 invité non signé | fuzz 2, emplacement juste | oui : l'amont ne lit `IS_GUEST` que dans son serveur |

## Source d'aléa

Depuis le commit `ce32473`, libsmb2 exige une source d'aléa du système pour l'authentification et le chiffrement. Sous Retro68 elle n'en connaît aucune : la compilation de `lib/init.c` l'annonce par un `#pragma message`, et `smb2_init_context()` échoue avec `ENOSYS`. L'ancienne révision se rabattait sur `random()` initialisé par `time(NULL) ^ getpid()`.

Mamba enregistre sa propre source par `smb2_set_random_provider()`, sans patch : [random_source.c](../../../src/smb2port/random_source.c). Chaque sortie est le SHA-256 d'une réserve de 32 octets et d'un échantillon (Ticks, Time, RawMouse, octets hauts des compteurs des timers 1 et 2 du VIA, instants des réceptions, compteur d'appels) ; la réserve prend un second hachage, distinct de la sortie. Lire l'octet haut d'un compteur du VIA n'efface pas son indicateur d'interruption, à la différence de l'octet bas. Ce générateur fait de son mieux mais n'est pas cryptographique. Avec SMB 2.1 et NTLMSSP, libsmb2 n'en tire que le challenge client de NTLMv2 et le GUID du client ; le client ne négocie pas `NTLMSSP_NEGOTIATE_KEY_EXCH`, et la clé de signature ne dépend pas de ces octets.

## Signature annoncée

Depuis le commit `2c50473`, un client qui signe annonce `SIGNING_ENABLED` et `SIGNING_REQUIRED` dans NEGOTIATE et SESSION_SETUP. Mamba n'appelle pas `smb2_set_sign()` : sa NEGOTIATE est inchangée. Mais libsmb2 pose `smb2->sign` quand la réponse NEGOTIATE exige la signature, comme celle du partage de fichiers de macOS ; la SESSION_SETUP annonce alors `SIGNING_REQUIRED`. Pour une session authentifiée, c'est conforme à MS-SMB2. Pour une session invitée (patch 0006, [CH-07](ch-07-guest-login.md)), un serveur pourrait la refuser : non essayé.

## Tailles

Compilé avec les options de Mamba (`-m68000 -Os`, `SMB2_MAX_VECTORS=32`), sans exécution :

| Mesure | `4cce769` | `6923153` |
| --- | --- | --- |
| `sizeof(struct smb2_context)` | 1372 octets | 1512 octets |
| `sizeof(struct smb2_pdu)` | 992 octets | 1004 octets |
| `.text` de `libsmb2mac.a` | 180 109 octets | 196 754 octets |
| `Mamba.bin` | 223 360 octets | 230 912 octets |

La colonne `6923153` est mesurée avant l'ajout de `random_source.c`.

## Essais

Commandes, chacune avec le code de sortie 0 :

```bash
scripts/network-bench.sh
MAMBA_MACHINE=SE30 scripts/network-bench.sh
MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh
```

| Machine | Profil | Contrôles | Pic du bloc de libsmb2 |
| --- | --- | --- | --- |
| Plus, 4 Mo | diagnostic | 203 sur 203 | 60 408 octets |
| SE/30, 8 Mo | diagnostic | 203 sur 203 | 60 408 octets |
| Plus, 4 Mo | production | 115 sur 115 | 60 408 octets |

Attendu et observé dans chaque essai : connexion NTLMSSP au partage `temoin`, liste de sa racine, lecture de `temoin-64k.txt` au cksum `1434117245` sans signature, signée avec le HMAC de chaque réponse vérifié, et signée sans vérification ([SM-13](sm-13-unchecked-replies.md)) ; session entière dans le bloc de libsmb2 ; lecture par le File Manager. Un banc du 3 novembre 2026, sur une révision antérieure de Mamba, donnait un pic de 60 248 octets ; l'écart de 160 octets s'accorde avec la croissance de `smb2_context`, sans comparaison à révision de Mamba égale.

## Matrice des systèmes

Commande : `scripts/snow-matrix.sh`, révision `730923e` plus la correction du banc décrite ici.

Un premier passage a échoué dans les deux cases en System 6.0.8, au contrôle « HFS: reference file written on the boot disk », avec l'erreur −34 (`dskFulErr`). Le volume de 2 Mo dérivé de `boot608.hda` n'avait que 485 888 octets libres ; MambaTest et MambaTrace, qui gagnent chacun environ 8 Ko avec libsmb2 7, n'y tenaient plus ensemble. `hcopy` de `MambaTrace.bin` avait échoué (« volume full ») sans arrêter `snow-bench.sh`, une commande au milieu d'une liste `&&` échappant à `set -e`. La même case sur le Plus, avec les binaires de `main`, passait 105 contrôles sur 105.

Correction du banc : `snow-bench.sh` retire de l'image de base les pilotes d'imprimante de System 6 et s'arrête sur l'échec d'une copie ([Banc d'essai](../contributing/test-bench.md)). Second passage, code de sortie 0 :

| Machine | 6.0.8 | 6.0.7 | 7.0.1 |
| --- | --- | --- | --- |
| Plus | 105 sur 105 | 105 sur 105 | 105 sur 105 |
| SE/30 | 105 sur 105 | 105 sur 105 | 105 sur 105 |

## Patches repris en amont

Les patches 0001, 0002 et 0003 ont été proposés à libsmb2 et fusionnés par le mainteneur le 15 décembre 2026 : [sahlberg/libsmb2#559](https://github.com/sahlberg/libsmb2/pull/559), [#560](https://github.com/sahlberg/libsmb2/pull/560) et [#561](https://github.com/sahlberg/libsmb2/pull/561), commits `1d2fd37`, `eb25fe7` et `42ae6b4`. Le mainteneur a ensuite fait de 32 la valeur par défaut de `SMB2_MAX_VECTORS` (`736b9eb`) et réduit le commentaire du patch 0001 au seul Retro68 (`cf5ca28`) : la PR citait à tort AmigaOS 3 et 4, que `portable-endian.h` traite dans une branche à part.

Le sous-module passe à `42ae6b4`, et les trois patches quittent `patches/libsmb2/`. CMake vide désormais le dossier des copies patchées à chaque configuration : sans cela, la copie de `portable-endian.h` ou de `libsmb2-private.h` laissée par un patch retiré masquait encore le fichier du sous-module. `CMakeLists.txt` garde `SMB2_MAX_VECTORS=32` explicite, le bloc de libsmb2 étant dimensionné pour cette valeur.

Essais sur `42ae6b4`, révision `a4db1ba` plus ce changement, chacun avec le code de sortie 0 : bancs réseau (mêmes commandes que plus haut) sur le Plus et la SE/30 en profil de diagnostic, 203 contrôles sur 203, et sur le Plus en profil de production, 115 sur 115, pic du bloc de libsmb2 à 60 408 octets ; `scripts/snow-matrix.sh`, 105 contrôles sur 105 dans chacune des six cases.

## Limites

- Non exécutés : le serveur de macOS, une session invitée face à un serveur qui exige la signature, le matériel réel.
- La qualité de la source d'aléa n'a pas été mesurée.

## Révisions

| Date | Révision |
| --- | --- |
| 15 décembre 2026 | Rédaction. |
| 15 décembre 2026 | Matrice des systèmes, après correction du disque de banc en System 6.0.8. |
| 15 décembre 2026 | Patches 0001 à 0003 repris en amont ; révision `42ae6b4` et nouveaux essais. |
