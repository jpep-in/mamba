# SM-11 · Débit de lecture

[English](../../en/notes/sm-11-read-throughput.md)

Banc : SE/30 réelle sous System 6.0.8, BlueSCSI v2 en DaynaPORT Wi-Fi, MacTCP 2.0.6 ; Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin derrière le relais du banc. Révision de base `8baa7f7` plus ce changement. Statut : écart mesuré sur matériel ; correctifs exécutés en émulation, pas encore sur matériel.

## Objet

Sur la SE/30 réelle, Mamba lit environ quatre fois moins vite que Fetch sur le même matériel ([CH-05](ch-05-broadcast-discovery-and-dialog.md)). Cette note cherche où passe le temps et décrit deux changements de la lecture : une lecture anticipée plus grande, et des requêtes READ envoyées ensemble.

## Écart sur matériel

| Transfert, SE/30 réelle | Débit |
| --- | --- |
| Fetch 3, FTP passif, 10 Mo | environ 88 Ko/s |
| Mamba, copie de 38 Mo dans le Finder, révision `0e1bd53` | environ 21 Ko/s |

## Où passe le temps

**Sous Snow, le même écart.** Dans MambaTest, 64 Ko de TCP brut arrivent en 235 à 281 ticks ; les mêmes 64 Ko lus par libsmb2, en requêtes de 16 Ko, en 1 100 ticks. L'écart est en dessous du File Manager.

**Capture.** Une capture de la carte DaynaPORT émulée (`snow-runner --pcap`) montre, pour chaque READ de 16 Ko :

| Étape, depuis l'envoi du READ | Temps |
| --- | --- |
| Premier octet de la réponse | 0,32 s |
| Réponse reçue, sauf le dernier segment | 0,36 s |
| Dernier segment, envoyé seulement après l'acquittement du Macintosh | 0,46 s |
| READ suivant | 0,50 s |

Chaque requête paie donc un coût fixe, latence et attente du dernier segment, plus grand que le transfert de ses données. Sous Snow, le NAT et le relais du banc grossissent ce coût ; sur matériel, il n'est pas mesuré.

**Lectures du Finder.** Un point d'arrêt sur la trap `_Read`, pendant la copie d'un fichier de 64 Ko par le Finder du Plus, montre une lecture asynchrone et une lecture de 64 Ko ; le parameter block n'a pas pu être relevé, son adresse portant un bit de poids fort. Le Finder semble donc lire par grands blocs : c'est le chemin de lecture directe, sans lecture anticipée, qui compte pour une copie.

## Changements

| Élément | Avant | Après |
| --- | --- | --- |
| Lecture anticipée, pour une lecture plus courte qu'elle | 16 Ko | 32 Ko |
| Lecture longue | READ de 32 Ko au plus, l'un après l'autre | READ de 60 Ko au plus, jusqu'à quatre envoyés ensemble, de tailles égales par multiples de 4 Ko |

Les READ envoyés ensemble se recouvrent : pendant que la réponse de l'un arrive, les autres sont déjà au serveur, et le dernier segment de l'un part avec le début du suivant. Chaque READ de moins de 64 Ko ne coûte qu'un crédit SMB 2.1. Toutes les réponses sont attendues avant de rendre la main : aucune requête ne reste en cours avec le tampon de l'appelant ([smb_files.c](../../../src/extension/smb_volume/smb_files.c)).

**Mémoire.** Le pic du bloc de libsmb2 passe de 73 752 à 90 140 octets, sur 114 688 en production. Une lecture anticipée de 64 Ko ne tiendrait pas dans le bloc de production.

## Résultats en émulation

```bash
MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

MambaTest ajoute un contrôle : le fichier de 64 Ko lu en un seul `FSRead`.

| Lecture de 64 Ko, volume Mamba | SE/30, avant | SE/30, après | Plus, avant | Plus, après |
| --- | --- | --- | --- | --- |
| `FSRead` de 4 Ko (lecture anticipée) | 955 ticks | 682 ticks | 1 531 ticks | 1 174 ticks |
| Un seul `FSRead` de 64 Ko (lecture directe) | 613 ticks | 514 à 533 ticks | non mesuré | 712 à 811 ticks |

Sous Snow, le gain des READ envoyés ensemble est faible : le NAT et le relais imposent leur propre attente. Seul le matériel dira le gain réel.

## Signature des messages

Après ces changements, la SE/30 réelle a copié un fichier de 8,1 Mo depuis le partage de macOS en 5 minutes 30, soit environ 25 Ko/s, contre 21 avant.

Le partage de macOS exige la signature. Une fois la signature en vigueur, libsmb2 recalcule et compare la signature de chaque message reçu, réponses READ comprises : en SMB 2.1, un HMAC-SHA256 sur tout le message ([socket.c](../../../external/libsmb2/lib/socket.c)). Le Samba témoin ne l'exige pas : le banc ne payait pas ce calcul. MambaTest mesure désormais un HMAC-SHA256 de 64 Ko par le code de libsmb2 ([signing_cost.c](../../../src/test_app/signing_cost.c)) :

| Machine, sous Snow | HMAC-SHA256 de 64 Ko | Débit du calcul |
| --- | --- | --- |
| SE/30 | 154 ticks | 25,5 Ko/s |
| Plus | 660 ticks | 6,0 Ko/s |

Le débit du calcul sur la SE/30 est celui de la copie sur la SE/30 réelle : la vérification des signatures borne la lecture depuis un serveur qui les exige. Compilé en `-O2` au lieu de `-Os`, le code de libsmb2 ne gagne que 3 % (150 ticks) ; ce changement n'est pas gardé.

## SHA-256 en assembleur 68000

La signature est gardée : le calcul est accéléré. Le patch 0004 de libsmb2 remplace l'entrée octet par octet de `SHA256Input` par une copie par blocs entiers, et la compression d'un bloc par [sha256_68k.s](../../../src/smb2port/sha256_68k.s). Le code reste valable sur le 68000 : les rotations sont faites de `SWAP` et de décalages d'au plus 7 bits ; le FPU de la SE/30, flottant, ne sert à rien ici.

| Version, sous Snow | HMAC-SHA256 de 64 Ko, SE/30 | Plus |
| --- | --- | --- |
| C de libsmb2, `-Os` | 154 ticks, 25,5 Ko/s | 660 ticks, 6,0 Ko/s |
| Assembleur, variables en mémoire, 8 tours déroulés | 114 ticks | 411 ticks |
| Assembleur, variables en registres, 8 tours déroulés | 106 ticks | 379 ticks |
| Assembleur, variables en registres, un tour par boucle (gardée) | **88 ticks, 44,7 Ko/s** | **397 ticks, 9,9 Ko/s** |

La compression seule prend 111 des 114 ticks de la première version : l'entrée et le HMAC autour ne coûtent presque rien. La boucle d'un seul tour tient dans le cache d'instructions de 256 octets du 68030, contrairement aux huit tours déroulés ; elle perd 5 % sur le Plus, qui n'a pas de cache.

**Contrôles.** MambaTest compare SHA-256 de « abc » (FIPS 180), le cas 1 de la RFC 4231, un message à une adresse impaire et 64 Ko de zéros aux empreintes calculées sur l'hôte. Une seconde session libsmb2 exige la signature du Samba témoin et relit le fichier de 64 Ko : le cksum est juste, chaque réponse ayant passé la vérification du HMAC.

| Session libsmb2, fichier de 64 Ko, sous Snow | SE/30 | Plus |
| --- | --- | --- |
| Sans signature | 1 042 ticks | 1 621 ticks |
| Avec signature | 1 211 ticks | 2 087 ticks |
| Banc réseau, diagnostic | 131 contrôles sur 131 | 131 contrôles sur 131 |
| Banc réseau, production | 74 contrôles sur 74 | 74 contrôles sur 74 |

Le partage de macOS n'a pas pu être rejoué sous Snow : le mot de passe de test du compte `mamba` y est désormais refusé.

## Limites

- Avec un serveur qui exige la signature, le débit reste borné par le calcul du HMAC-SHA256, désormais vers 45 Ko/s sur la SE/30 sous Snow ; le gain sur la SE/30 réelle n'est pas mesuré.
- La taille des lectures du Finder sur un gros fichier n'est pas relevée.
- Le temps propre de libsmb2 sur le 68030 et la copie des données hors du tampon de MacTCP ne sont pas mesurés.

## Révisions

| Date | Révision |
| --- | --- |
| 20 octobre 2026 | Rédaction. |
| 20 octobre 2026 | Copie de 8,1 Mo sur la SE/30 réelle ; coût de la vérification des signatures. |
| 20 octobre 2026 | SHA-256 en assembleur 68000, session signée vérifiée. |
