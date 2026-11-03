# CH-04 · Découverte des serveurs

[English](../../en/notes/ch-04-server-discovery.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, vrai Finder ; partage de fichiers de macOS sur le Mac du banc (`macbook-01.local`), Samba 4.19 témoin avec `nmbd`. Révision de base `fb0c1bc` plus ce changement. Statut : exécuté en émulation ; balayage réel du sous-réseau non essayé.

## Objet

Quand l'utilisateur choisit l'entrée Mamba du Chooser, les serveurs SMB du réseau apparaissent dans la liste, sans saisie. Un nom `.local` peut aussi être tapé à la place de l'adresse. Cette note décrit la réalisation, fondée sur le banc de [CH-03](ch-03-shares-and-discovery.md), et ses essais.

## Fonctionnement pour l'utilisateur

1. Le curseur montre une montre pendant la recherche, environ deux secondes.
2. La liste affiche les serveurs enregistrés, puis les serveurs trouvés qui ne le sont pas, sous leur nom : « MacBook Pro du bureau 1 », « TEMOIN »…
3. « Connect » sur un serveur trouvé ouvre le dialogue avec son adresse, le curseur dans le champ de l'utilisateur. Après une connexion réussie, le serveur passe dans les serveurs enregistrés.
4. Dans le dialogue, un nom comme `macbook-01.local` est accepté : il est remplacé par l'adresse trouvée par la recherche.

## Conception

| Élément | Fichier | Rôle |
| --- | --- | --- |
| Questions et réponses | [discovery_packets.c](../../../src/net/discovery_packets.c) | question mDNS PTR `_smb._tcp.local` avec le bit de réponse unicast ; *node status* NetBIOS ; lecture des réponses, fusion par adresse, recherche d'un nom `.local` ; fonctions pures, testées sur l'hôte |
| Recherche UDP | [discovery.c](../../../src/net/discovery.c) | un flux UDP MacTCP, les questions, les réponses lues pendant l'envoi puis pendant le délai d'écoute |
| `Control` 132 | [discovery_control.c](../../../src/extension/discovery_control.c) | ouverture de MacTCP avec la place gardée pour lui ([CH-02](ch-02-chooser-connection.md)), sous-réseau ou cibles données, noms convertis en MacRoman |
| Chooser | [chooser.c](../../../src/chooser/chooser.c) | recherche à `fillList`, serveurs trouvés gardés dans un handle accroché au `refCon` de la liste et libéré à `terminate` |

**Questions.** Pour chaque adresse du sous-réseau donné par MacTCP, au plus un `/24`, Mamba envoie une question mDNS sur le port 5353 et un *node status* NetBIOS sur le port 137. Une réponse mDNS donne le nom de l'instance, le port SMB (SRV), le nom `.local` et l'adresse (A). Une réponse NetBIOS est retenue si elle annonce le suffixe `<20>`, serveur de fichiers. Un serveur qui répond aux deux n'apparaît qu'une fois, sous son nom mDNS.

**Deux tours.** UDP ne retransmet rien. Sous Snow, sur le Plus, une réponse NetBIOS a été perdue avant d'atteindre le Macintosh émulé, alors que le relais de l'hôte l'avait transmise : un serveur aurait disparu. La recherche pose donc ses questions en deux tours, chacun suivi de la moitié du délai d'écoute ; le second tour omet les adresses déjà trouvées.

**Lecture des noms.** La lecture des noms DNS, avec les pointeurs de compression, est adaptée de `mdns_get_next_substring`, `mdns_string_skip` et `mdns_string_extract` de [mjansson/mdns](https://github.com/mjansson/mdns), révision `a569c47`, dans le domaine public. Les champs sont lus octet par octet, les pointeurs de compression bornés à 16 sauts et les noms à 64 labels. L'envoi et la réception de la bibliothèque, écrits pour des sockets BSD, ne sont pas repris.

**Couche UDP de MacTCP.** `UDPCreate` (20), `UDPRead` (21), `UDPBfrReturn` (22), `UDPWrite` (23) et `UDPRelease` (24). Les décalages des champs ont été lus dans `UDPPB.h` de l'exemple TCP d'Apple, sans en reprendre de lignes, puis vérifiés par l'essai ([mactcp_defs.h](../../../src/net/mactcp_defs.h)). Chaque datagramme lu est rendu par `UDPBfrReturn`. Le port local est choisi au-dessus de 50000 : le NAT de Snow ne transmet pas l'UDP d'un port inférieur à 1024.

## Banc

Sous Snow, le sous-réseau du Macintosh émulé est celui du NAT, où il n'y a aucun serveur. Les essais emploient donc des cibles explicites :

- **MambaTest** demande au driver une recherche mDNS vers l'hôte (port 5353) et une recherche NetBIOS vers le `nmbd` du Samba témoin. Ce `nmbd` est atteint par un relais UDP de l'hôte, sur le port 1137 ([udp-relay.py](../../../scripts/udp-relay.py)), que le banc réseau lance et arrête comme le relais TCP.
- **Le Chooser** lit des cibles dans le fichier « Mamba Discovery » du System Folder, posé par `MAMBA_DISCOVERY`. En l'absence de ce fichier, il balaie le sous-réseau.

```bash
MAMBA_DISCOVERY="ADRESSE 5353 mdns,ADRESSE 1137 nbns" MAMBA_CHOOSER=1 MAMBA_SECONDS=60 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --screenshot-at 50000
```

`ADRESSE` est l'adresse de l'hôte vue par Snow.

## Résultats

| Essai | Plus | SE/30 |
| --- | --- | --- |
| Tests sur l'hôte : questions, réponses réelles du Mac, d'Avahi et de `nmbd`, toutes les troncatures, boucle de compression, fusion, nom `.local` | réussis | — |
| MambaTest, mDNS : « MacBook Pro du bureau 1 », `macbook-01.local`, `192.168.1.175`, port 445 | trois passages sur trois, environ 138 ticks | réussi, 122 ticks |
| MambaTest, NetBIOS : « TEMOIN » | trois passages sur trois, environ 140 ticks | réussi, 131 ticks |
| Chooser : « MacBook Pro du bureau 1 » apparaît sous les serveurs enregistrés | constaté | — |
| Chooser : serveur trouvé, « Connect », dialogue avec l'adresse, « Shares… », « Mac Classic » monté | constaté | — |
| Chooser : `macbook-01.local` tapé, partage « Mac Classic », volume monté | — | constaté |
| Banc réseau, diagnostic | 125 contrôles sur 125 | 125 contrôles sur 125 |
| Banc réseau, production | 68 contrôles sur 68 | 68 contrôles sur 68 |
| Matrice des systèmes, volume en mémoire | 57 contrôles sur 57 dans les six cases | |

Avant les deux tours, le Plus avait échoué deux passages sur trois sur la question NetBIOS, et un sur trois sur la question mDNS.

## Mémoire

La recherche alloue ses tampons dans le heap de l'application qui appelle le driver, ici le Chooser : 8 Ko de réception pour MacTCP, la liste des cibles et celle des serveurs, rendus à la fin. Le code de la recherche agrandit l'extension. Au démarrage, le system heap libre passe de 20 880 à 18 476 octets en production sur la SE/30. Sur la même machine, MambaTest, qui ouvre MacTCP lui-même avant la connexion, ne laisse plus que 432 octets de system heap libre. Le Chooser n'est pas concerné : la place gardée pour MacTCP est rendue avant son ouverture.

## Limites

- Le balayage d'un vrai sous-réseau n'a pas été essayé : ni sa durée sur un Plus (508 questions), ni les réponses d'autres appareils.
- La recherche bloque le Chooser pendant les questions et le délai d'écoute.
- Seuls les serveurs du sous-réseau du Macintosh sont trouvés, et seulement s'ils répondent à mDNS ou à NetBIOS.
- Un nom `.local` n'est résolu que si la recherche du Chooser a trouvé le serveur.
- Au plus 16 serveurs trouvés sont gardés.
- Les noms DNS classiques ne sont pas pris en charge : la découverte et les noms `.local` les remplacent.

## Révisions

| Date | Révision |
| --- | --- |
| 19 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 19 octobre 2026 | Le balayage unicast du sous-réseau est remplacé par une recherche par broadcast : voir [CH-05](ch-05-broadcast-discovery-and-dialog.md). |
| 3 novembre 2026 | Noms de machine, de compte et de box Internet anonymisés. |
