# CH-05 · Premier essai sur matériel, découverte par broadcast et dialogue simplifié

[English](../../en/notes/ch-05-broadcast-discovery-and-dialog.md)

Banc : Macintosh Plus et SE/30 réels sous System 6.0.8 français, BlueSCSI v2 en DaynaPORT Wi-Fi, MacTCP 2.0.6 ; Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Révision de base `19841ae` plus ce changement. Statut : essais sur matériel rapportés par l'utilisateur, avant et après les correctifs ; correctifs exécutés aussi en émulation.

## Objet

L'utilisateur a installé Mamba depuis la disquette de distribution sur ses machines. Cette note rend compte de ce premier essai sur matériel, des défauts qu'il a montrés et de leurs corrections : la recherche des serveurs par broadcast et le dialogue de connexion simplifié.

## Premier essai sur matériel

| Machine | Constat |
| --- | --- |
| Plus | L'entrée MambaChooser s'affiche. Liste vide après 2 à 3 secondes. Connexion par l'adresse : « The server could not be reached. Error -5 (MacTCP -108) » |
| Plus, MacTCP ouvert d'abord par MacTCP Ping | Le Chooser reste plusieurs minutes sur la montre en ouvrant l'entrée |
| SE/30 | Même attente à l'ouverture de l'entrée ; ensuite, connexion et volume monté |

**MacTCP -108.** L'erreur vient de la première ouverture de MacTCP, faute de place dans le system heap ([CH-02](ch-02-chooser-connection.md)). La place gardée depuis le démarrage, 24 Ko, n'a pas suffi sur ce Plus. La cause n'est pas mesurée : system heap plus chargé que celui du banc (System français, AppleTalk 58, Wi-Fi DA), besoin de MacTCP différent sur matériel, ou réservation échouée au démarrage. Sur la SE/30, la connexion a abouti.

**Recherche de plusieurs minutes.** La recherche questionnait chaque adresse du sous-réseau, 253 adresses, deux questions chacune, en deux tours. Sur un vrai réseau, chaque adresse sans machine coûte une requête ARP sans réponse. La recherche attendait chaque envoi jusqu'à 30 ticks avant le suivant, et réutilisait ensuite le même parameter block, peut-être encore détenu par MacTCP. Le banc ne l'avait pas montré : sous Snow, le Chooser lisait deux cibles explicites dans le fichier « Mamba Discovery », et le NAT répond pour toute adresse. [CH-04](ch-04-server-discovery.md) indiquait que le balayage d'un vrai sous-réseau n'avait pas été essayé.

**Liste vide sur le Plus.** La recherche ouvre MacTCP la première ; son échec par -108 n'était pas signalé.

## Recherche par broadcast

Une question mDNS (PTR `_smb._tcp.local`, bit de réponse unicast) envoyée à l'adresse de broadcast du sous-réseau, port 5353, et un *node status* NetBIOS envoyé à la même adresse, port 137, ont été essayés depuis le Mac hôte, sur le réseau de l'utilisateur (`192.168.1.255`) :

| Question | Réponses, en unicast vers le port de la question |
| --- | --- |
| mDNS, broadcast | Mac hôte (`192.168.1.175`), box Internet (`192.168.1.254`), moode (`192.168.1.158`) : les trois serveurs SMB que montre `dns-sd -B _smb._tcp` |
| *Node status* NetBIOS, broadcast, avec ou sans le bit B | moode (Samba avec `nmbd`) : sa table de noms complète, 193 octets |

La recherche du sous-réseau pose donc deux questions, à l'adresse de broadcast que donne MacTCP (`adresse | ~masque`), en deux tours : quatre envois au lieu de 1 012, et aucune requête ARP. Les cibles explicites du banc restent questionnées en unicast.

**Appels UDP.** Chaque question est lancée par `UDPWrite` asynchrone ; les réponses sont lues pendant l'attente de sa fin. Une écriture que MacTCP n'a pas terminée en 30 ticks n'est jamais réutilisée : la recherche n'envoie plus rien, puis `UDPRelease` termine les appels en cours, dont la fin est attendue avant que le tampon et la question ne soient rendus ([discovery.c](../../../src/net/discovery.c)).

**Erreurs.** Si MacTCP ne s'ouvre pas ou ne donne pas d'adresse, le driver rend l'erreur, et le Chooser l'affiche au lieu d'une liste vide. Une extension absente est signalée de même à l'ouverture de l'entrée.

## Dialogue de connexion

- **Sans champ de partage.** Le dialogue demande le serveur, l'utilisateur et le mot de passe. « Connect » ouvre la session et demande la liste des partages ; s'il n'y en a qu'un, Mamba le monte directement, sinon la liste s'affiche, le partage enregistré pour ce serveur sélectionné d'avance. Le bouton « Shares… » disparaît.
- **Saisie gardée.** Après un échec ou l'abandon du choix du partage, le dialogue s'ouvre de nouveau avec le serveur et l'utilisateur, le curseur dans le champ du mot de passe, vide.
- **MacTCP sans place.** Quand la dernière erreur de MacTCP est -108, l'alerte le dit : « MacTCP has no room in the system heap. Restart, then connect before opening other applications. »

## Essais en émulation

```bash
MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=200 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --click 385,178,46000 --keys "50000,ADRESSE:1446{tab}mamba{tab}xx" --keys "56000,{return}" --keys "92000,{return}" --keys "98000,MOT_DE_PASSE" --keys "104000,{return}" --keys "142000,{return}" --screenshot-at 185000
```

| Essai | Plus | SE/30 |
| --- | --- | --- |
| Banc réseau, diagnostic, avec la recherche du sous-réseau | 125 contrôles sur 125 | 125 contrôles sur 125 |
| Recherche du sous-réseau sous Snow : quatre questions acceptées par MacTCP, aucune erreur, aucune réponse (le NAT écarte les broadcasts) | 142 ticks | 142 ticks |
| Chooser : mot de passe faux, alerte -5023, dialogue rouvert avec serveur et utilisateur | constaté | non essayé |
| Chooser : bon mot de passe, liste des trois partages du Samba témoin, « temoin » monté et enregistré | constaté | non essayé |

Aucun journal du banc ne contient le mot de passe de test.

## Essai sur matériel après les correctifs

Révision `0e1bd53`, SE/30 réelle, rapporté par l'utilisateur :

| Essai | Constat |
| --- | --- |
| Wi-Fi du BlueSCSI réglé par `bluescsi.ini` plutôt que par le Wi-Fi DA | connexion plus régulière |
| Recherche des serveurs par broadcast | rapide, liste remplie |
| Copie d'un fichier de 38 Mo du volume Mamba vers le disque local | aboutie en 31 minutes, soit environ 21 Ko/s ; débit vu par la box Internet entre 130 et 220 kbit/s, en-têtes compris |
| Fetch, FTP en mode actif, depuis un serveur temporaire du Mac hôte | connexion et login acceptés ; chaque connexion de données que le serveur ouvre vers la SE/30 est refusée (`425`), même après 1,5 seconde d'attente. Fetch 2.1.2 n'offre pas le mode passif |
| Fetch 3, FTP en mode passif, fichier aléatoire de 10 Mo | 116,7 secondes, soit environ 88 Ko/s, selon le serveur comme selon Fetch ; environ 800 kbit/s vus par la box Internet, en-têtes compris |

Pour comparaison, la documentation de BlueSCSI donne environ 60 Ko/s avec Fetch sur un PowerBook 180 (68030 à 33 MHz) relié par le même BlueSCSI, et 80 Ko/s avec une vraie DaynaPORT. Sur la même SE/30 et le même BlueSCSI, Fetch reçoit donc environ quatre fois plus vite que Mamba, et plus vite que le PowerBook 180 de la documentation. Fetch écrit aussi sur le disque local : l'écart vient de Mamba, pas du disque. Où Mamba perd ce temps n'est pas mesuré. Les connexions entrantes vers la SE/30 échouent, alors que les connexions qu'elle ouvre aboutissent ; la cause, probablement le BlueSCSI en Wi-Fi, n'est pas établie. Mamba n'ouvre que des connexions sortantes.

## Limites

- La recherche par broadcast n'a été essayée que sur la SE/30 ; les serveurs trouvés n'ont pas été relevés.
- Mamba reçoit environ quatre fois moins vite que Fetch sur le même matériel ; la cause n'est pas mesurée.
- Un serveur Windows qui ne répond pas à un *node status* en broadcast n'est pas trouvé ; aucun n'a été essayé.
- Le montage direct d'un partage unique n'a pas été essayé : le Samba témoin et le Mac du banc en offrent plusieurs.
- La place que demande MacTCP sur le Plus réel n'est pas mesurée ; la réservation de 24 Ko reste celle de [CH-02](ch-02-chooser-connection.md).

## Révisions

| Date | Révision |
| --- | --- |
| 19 octobre 2026 | Rédaction. |
| 20 octobre 2026 | Essai sur matériel après les correctifs : recherche par broadcast, copie de 38 Mo. |
| 20 octobre 2026 | Durée de la copie ; essai de Fetch en FTP actif, connexions entrantes refusées. |
| 20 octobre 2026 | Fetch 3 en mode passif : 88 Ko/s, plafond du matériel. |
| 20 octobre 2026 | Le montage direct d'un partage unique est abandonné : la liste porte le choix de [SM-13](sm-13-unchecked-replies.md). |
| 3 novembre 2026 | Noms de machine, de compte et de box Internet anonymisés. |
