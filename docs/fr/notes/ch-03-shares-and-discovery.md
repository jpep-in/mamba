# CH-03 · Partages d'un serveur et découverte des serveurs

[English](../../en/notes/ch-03-shares-and-discovery.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, vrai Finder ; Samba 4.19 témoin, avec `nmbd` et Avahi pour le banc de découverte ; partage de fichiers de macOS sur le Mac du banc (`macbook-01.local`). Révision de base `36ac019` plus ce changement. Statut : liste des partages exécutée en émulation ; découverte étudiée sur le banc de l'hôte, pas encore programmée dans Mamba.

## Objet

Depuis le Chooser, l'utilisateur peut désormais choisir le partage dans la liste de ceux du serveur, et oublier un serveur enregistré. Cette note décrit ces deux fonctions et leurs essais. Elle établit ensuite, par un banc, comment Mamba pourra trouver les serveurs du réseau sans multicast, que MacTCP n'offre pas.

## Trois besoins distincts

| Besoin | Ce que l'utilisateur tape | Mécanisme | État |
| --- | --- | --- | --- |
| Partages d'un serveur | l'adresse du serveur ; Mamba propose ses partages | srvsvc sur `IPC$` | fait |
| Nom du serveur | un nom (`macbook-01.local`, `nas.maison`) au lieu de l'adresse | mDNS ou DNS | étudié |
| Découverte des serveurs | rien : le Chooser affiche les serveurs du réseau | mDNS (`_smb._tcp`) et NetBIOS | étudié |

## Liste des partages

- **libsmb2.** La révision épinglée contient un client srvsvc autonome, `smb2_share_enum_async` ([smb2-share-enum.c](../../../external/libsmb2/lib/smb2-share-enum.c)), sans libdcerpc. Son tampon de lecture de 64 Ko n'est alloué que si la réponse dépasse la sortie de l'IOCTL, de 64 Ko aussi, ce qui ne se produit pas pour quelques dizaines de partages.
- **Un seul login.** Une connexion libsmb2 vise un seul partage. Une fois le partage choisi, Mamba envoie dans la même session un `TREE_CONNECT` brut (`smb2_cmd_tree_connect_async`) ; libsmb2 fait du nouvel arbre celui des requêtes suivantes. La négociation et le login, environ 20 secondes sur le Plus, ne sont faits qu'une fois.
- **Driver.** `Control` 130 (`kMambaCsListShares`) ouvre une session sur `IPC$`, rend jusqu'à 24 partages de disque (sans les partages cachés ni ceux dont le nom finit par `$`) et garde la session. Le `Control` 129 qui suit, pour le même serveur et le même utilisateur, ne fait que le `TREE_CONNECT` et l'indique par le champ `same_session` de `MambaConnect`. `Control` 131 (`kMambaCsCloseSession`) ferme la session sans choix.
- **Chooser.** « Shares… » présente la liste dans un second dialogue ; un double-clic ou « Connect » monte le partage. « Forget » retire un serveur enregistré.

| Essai | Résultat |
| --- | --- |
| Plus, Samba témoin : « Shares… », puis « temoin » | trois partages listés ; « temoin » monté ; une seule connexion TCP vue par le relais |
| SE/30, partage de macOS : « Shares… », puis « Mac Classic » | cinq partages listés, dont le dossier personnel du compte ; volume monté, fenêtre ouverte |
| Plus : « Forget » sur un serveur enregistré | serveur retiré de la liste |
| Banc réseau, diagnostic, Plus et SE/30 | 123 contrôles sur 123 |
| Banc réseau, production, Plus et SE/30 | 66 contrôles sur 66 |
| Matrice des systèmes, volume en mémoire | 57 contrôles sur 57 dans les six cases |

MambaTest vérifie la liste, la connexion dans la même session et la fermeture sans choix. Sur le Plus, la liste prend 1 351 ticks, login compris, et la connexion du partage choisi 1 095 ticks avec 4 requêtes SMB, montage compris ; le pic du bloc de libsmb2 est de 72 888 octets. Un essai de débit de MambaTest a échoué une fois sur la SE/30 avec l'erreur MacTCP -23016 (`duplicateSocket`), sans se reproduire.

## Comment un Mac trouve les serveurs

Le Finder de macOS trouve les serveurs SMB par Bonjour : mDNS, service `_smb._tcp`. Sur le réseau du banc, `dns-sd -B _smb._tcp` montre le Mac lui-même, « moode » et le serveur de la box Internet.

mDNS questionne normalement par multicast, que MacTCP n'offre pas. Mais un répondeur mDNS répond aussi à une question envoyée **en unicast** sur son port 5353, depuis un port ordinaire, si elle vient de son sous-réseau (RFC 6762, sections 5.5 et 6.7). Le banc le vérifie :

| Question unicast | Répondeur | Réponse |
| --- | --- | --- |
| PTR `_smb._tcp.local`, vers `192.168.1.175:5353` | mDNSResponder du Mac | 270 octets : instance « MacBook Pro du bureau 1 », SRV port 445 sur `macbook-01.local`, A `192.168.1.175` |
| PTR `_smb._tcp.local`, depuis un conteneur voisin | Avahi du Samba témoin | instance « Samba temoin », SRV port 445 sur `temoin.local`, A `10.88.0.26` |
| La même, depuis l'hôte par la redirection de port de Podman | Avahi du Samba témoin | aucune : la question n'arrive pas du sous-réseau du conteneur |

Une seule question rend donc le nom du serveur, son port et son adresse IPv4.

## NetBIOS avec un serveur Linux

Avec `nmbd` actif, le Samba témoin répond en unicast, sur son port 137, depuis l'hôte :

| Question | Réponse |
| --- | --- |
| *Node status* | `TEMOIN <00>`, `TEMOIN <03>`, `TEMOIN <20>` (serveur de fichiers), `WORKGROUP <00>`, `WORKGROUP <1E>` |
| Nom `TEMOIN <20>` | adresse `10.88.0.26` |

Le Mac du banc, lui, ne répond à aucune question NBNS.

## Conséquences pour Mamba

- **Découverte.** Mamba peut questionner chaque adresse de son sous-réseau, au plus 254, en UDP unicast : sur le port 5353 pour les Mac, les Linux avec Avahi et les NAS qui annoncent Bonjour ; sur le port 137 pour Windows et Samba avec `nmbd`. Ni multicast ni broadcast ne sont nécessaires : MacTCP suffit, avec une couche UDP (UDPCreate, UDPWrite, UDPRead) à écrire.
- **Noms `.local`.** Les réponses de cette recherche donnent aussi les noms : `macbook-01.local` peut être résolu sans serveur de noms.
- **Limite.** Un répondeur ne répond qu'aux questions de son sous-réseau. Un Mac relié par une passerelle MacIP doit recevoir une adresse de ce sous-réseau, ce qui est le cas habituel.
- **Banc en émulation.** Le NAT de Snow envoie les questions du Macintosh émulé depuis l'hôte : le Mac du banc et les appareils du réseau local les voient venir de leur sous-réseau et répondront. Le Samba du conteneur ne répondra pas en mDNS, à cause de la redirection de Podman, mais répondra en NBNS sur le port 1137 de l'hôte.

## Bibliothèque mdns

[mjansson/mdns](https://github.com/mjansson/mdns) est une bibliothèque C mDNS et DNS-SD, sans allocation, du domaine public (Unlicense), sans version publiée. Elle n'a pas été clonée ; son fichier `mdns.h` a été lu en ligne.

- **Réutilisable telle quelle.** Le décodage des enregistrements : `mdns_string_extract`, `mdns_record_parse_ptr`, `mdns_record_parse_srv`, `mdns_record_parse_txt`, `mdns_record_parse_a`. Ces fonctions travaillent sur un tampon, lisent les champs par `memcpy`, ce qui convient au 68000, bornent les pointeurs de compression (16 sauts) et n'emploient ni entier de 64 bits ni flottant.
- **À remplacer.** L'envoi et la réception, `mdns_query_send` et `mdns_query_recv`, supposent des sockets UDP BSD et appellent `sendto`, `recvfrom` et `getsockname`. Sous MacTCP, la question, quelques dizaines d'octets, sera construite par Mamba, et les réponses passées au décodeur.
- **Intégration.** Sous-module épinglé sur un SHA dans `external/`, sans modification ; `mdns_record_parse_a` écrit une `struct sockaddr_in`, déjà fournie par la couche de sockets de Mamba.

## Méthode

Recherche Bonjour sur l'hôte : `dns-sd -B _smb._tcp local.` et `dns-sd -G v4 macbook-01.local`. Questions unicast écrites pour ce banc en Python (hors dépôt) : PTR `_smb._tcp.local` puis SRV vers le port 5353 d'une adresse ; *node status* et question de nom NBNS vers le port 137.

Le Samba témoin lance désormais `nmbd` (nom `TEMOIN`) et Avahi, qui annonce `_smb._tcp` par un fichier de service ([smb.service](../../../scripts/samba/smb.service)). `run.sh samba-start` publie leurs ports UDP sur l'hôte :

```bash
scripts/samba.sh start
```

Port 137 du conteneur sur `127.0.0.1:1137`, port 5353 sur `127.0.0.1:15353`.

## Limites

- La découverte et les noms `.local` sont étudiés, pas programmés.
- Un nom DNS classique (`nas.maison`) demande le resolver de MacTCP et un serveur de noms. Deux versions de l'interface du resolver, lues sans en reprendre de lignes, divergent sur la taille du sélecteur : une expérience doit trancher.
- Un nom de partage tapé dans le dialogue est transmis tel quel ; un nom non ASCII doit être choisi dans la liste.
- La session de liste reste ouverte si le Chooser est fermé autrement que par « Cancel » ; la connexion suivante la ferme.

## Révisions

| Date | Révision |
| --- | --- |
| 19 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Réécriture autour des trois besoins ; banc de découverte : mDNS unicast sur le Mac et Avahi, NBNS avec `nmbd`, examen de la bibliothèque mdns. |
| 19 octobre 2026 | La découverte et les noms `.local` sont réalisés : voir [CH-04](ch-04-server-discovery.md). |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
| 3 novembre 2026 | Noms de machine, de compte et de box Internet anonymisés. |
