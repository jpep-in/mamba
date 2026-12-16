# DV-03 · Commandes `smb` de Clarice contre le serveur Samba du banc

[English](../../en/notes/dv-03-smb-commands-against-samba.md)

Banc : Snow 85608d8 (snow-runner), Macintosh Plus, 4 Mo, System 6.0.8 sur l'image réseau du banc (`system608-reseau.hda`, MacTCP, `--ethernet 3`) ; Clarice 0.9.1 (build 2026112112) ; Mamba en profil de production (`Mamba.bin`, `'vers'` `0.7.1d14 (73c1977-dirty)`) ; serveur Samba témoin du banc, partage `temoin`, atteint par `scripts/tcp-relay.py` sur le port 1446 et `scripts/udp-relay.py` sur le port 1137. Révision `033b39d` plus les fichiers `src/clarice/smb_*.c` de l'arbre de travail. Statut : exécuté en émulation.

## Objet

Vérifier que les commandes de la page [Commande `smb` pour Clarice](../how-it-works/clarice.md) atteignent le driver `.Mamba`, montent et démontent un partage SMB, et rendent les bons statuts de sortie. [DV-02](dv-02-smb-command-in-clarice.md) ne couvrait que `smb` et `smb status`, sans réseau.

## Méthode

Le module, de 20 896 octets dans sa dernière version, importe `strcmp`, `OPENDRIVER`, `memset`, `strlen`, `cli_write`, `vsnprintf`, `memcpy`, `cli_read`, `strtol`, `malloc`, `free`, `atoi`, `snprintf`, `strncpy`, `strchr`, `strcpy`, `strrchr`, `cli_isatty` et `strncmp`, tous exportés par le Core de Clarice 0.9.1. Il est copié avec l'installeur de Clarice et `Mamba.bin` sur une copie de l'image réseau, puis Clarice est installée dans le Finder. Le mot de passe du compte du banc est copié dans un fichier `pw` de l'image, jamais tapé : la commande le lit par `cat /mnt/Sys*/pw | smb … --password-stdin`. Le nom du compte est passé en argument depuis `build/samba/test.env` et n'est pas reproduit ici.

Chaque commande est tapée par `--keys`, avec ses sorties standard et d'erreur et son statut redirigés vers un fichier du dossier personnel de Clarice. `exit` termine Clarice, qui vide le volume ; les fichiers sont relus avec `hcopy -t`. Forme de la commande, avec `S` l'adresse de l'hôte suivie de `:1446` :

```sh
snow-runner --rom MacPlus-v3.ROM --hdd 0=net2.img --work-dir n8 --pram pram.bin \
  --ethernet 3 --datetime "2026-12-16 12:00:00" --seconds 400 --cycles 3600000000 \
  --double-click 472,52,30000 --double-click 300,105,37000 \
  --keys "80000,cat /mnt/Sys*/pw | smb mount S temoin -u USER --password-stdin > m1.txt 2>&1; echo \$? >> m1.txt{return}" \
  … --keys "270000,exit{return}"
```

Trois exécutions : `n4` (premières commandes), `n6` (montage, refus d'un second montage), `n8` (démontage, invité, choix du partage, désinstallation).

## Résultats

| Commande | Sortie observée | Statut |
| --- | --- | --- |
| `clarice install /mnt/Sys*/smb.clx smb` | `appinstall: complete` | 0 |
| `smb stats` | 20 lignes, session `none`, compteurs à 0 | 0 |
| `smb servers` | `No server is saved in the Chooser.` | 0 |
| `smb discover HÔTE:1137/nbns` | `192.168.1.175:445 TEMOIN (NetBIOS)`, `1 server found in 185 ticks.` | 0 |
| `smb shares S -u USER --password-stdin` | `temoin`, `temoin-flux`, `temoin-ad` | 0 |
| `smb mount S temoin -u USER --password-stdin` | `mounted: /mnt/temoin` | 0 |
| `smb status`, partage monté | `volume: /mnt/temoin`, `session: connected` | 0 |
| `ls /mnt/temoin` | les fichiers du partage | — |
| `cp /mnt/temoin/Lisez-moi.txt …` | contenu `Fichier temoin Mamba.` | — |
| `smb trace -n 8` | `20 calls logged, 20 kept (capacity 32)`, 8 lignes `A207` | 0 |
| second `smb mount`, partage monté | `a share is already mounted; …` | 1 |
| `smb uninstall`, partage monté | `a Mamba volume is mounted; unmount it first.` | 1 |
| `umount /mnt/temoin` (Clarice) | `only online native HFS volumes are supported` | 1 |
| `smb umount /mnt/temoin/` | `unmounted: /mnt/temoin` | 0 |
| `smb mount S temoin`, en invité | `the server refused the user name or the password (-5023).` | 1 |
| `(cat pw; echo 1) \| smb mount S -u USER --password-stdin` | liste numérotée, `Share number:`, `mounted: /mnt/temoin` | 0 |
| `smb umount`, sans argument | `unmounted: /mnt/temoin` | 0 |
| `smb umount`, aucun volume | `no Mamba volume is mounted.` | 1 |
| `smb close`, aucune session | rien | 0 |
| `smb uninstall` | `Mamba is uninstalled until the next restart.` | 0 |
| `smb bogus` | ligne d'usage | 2 |

## Essai fil rouge

Une quatrième exécution, `fil`, enchaîne toutes les commandes dans un seul démarrage ; ses sorties sont reproduites telles quelles dans le [README de la commande](../../../src/clarice/README.fr.md). Pour donner une entrée à `smb servers`, le fichier Mamba de l'image est remplacé par une copie à laquelle `Rez --copy` ajoute une ressource `'MbSv'` -4080 : un serveur `192.168.1.175:1446`, le partage `temoin`, l'utilisateur `mamba`. Résultats nouveaux par rapport aux trois premières exécutions :

| Commande | Sortie observée | Statut |
| --- | --- | --- |
| `smb discover`, sans argument | `0 servers found in 172 ticks.` | 0 |
| `smb servers`, une entrée | `1  192.168.1.175:1446/temoin  mamba` | 0 |
| `cat pw \| smb mount -s 1 --password-stdin` | `mounted: /mnt/temoin` | 0 |
| `(cat pw; echo 2) \| smb mount S -u mamba --password-stdin` | `mounted: /mnt/temoin-flux` | 0 |
| `smb uninstall`, nouveau message | `Mamba no longer mounts volumes until the next restart; …` | 0 |
| `smb status` après `smb uninstall` | driver trouvé, `last network error: -23012` | 0 |

Le serveur témoin refuse l'invité par configuration : `map to guest = Never` dans [smb.conf](../../../scripts/samba/smb.conf).

## Second essai fil rouge

Une cinquième exécution, `fil3`, reprend l'essai fil rouge après quatre changements : durées en secondes, refus de `shares` et `mount` quand une session sans volume est ouverte, messages de `uninstall` et d'une commande inconnue, et refus par le driver d'une connexion après la désinstallation. L'extension est reconstruite : `0.7.1d15 (033b39d-dirty)`. Les sorties du [README de la commande](../../../src/clarice/README.fr.md) viennent de cette exécution, et le README est produit par un script à partir de ses fichiers. Résultats nouveaux :

| Commande | Sortie observée | Statut |
| --- | --- | --- |
| `smb discover HÔTE:1137/nbns 192.168.1.20/nbns` | `TEMOIN` et `WINMAMBA`, `2 servers found in 2.3 s.` | 0 |
| `smb discover -t 4 HÔTE/mdns` | le Mac hôte, par son nom Bonjour, `1 server found in 4.2 s.` | 0 |
| `smb stats` | `longest request    0.8 s` | 0 |
| `smb shares`, partage monté | `a share is mounted, and Mamba keeps a single SMB session; …` | 1 |
| `smb mount -s 1` après `smb uninstall` | `Mamba is off until the next restart (smb uninstall).` | 1 |
| `smb mout` | `unknown command: mout`, puis la ligne d'usage | 2 |

**Défaut corrigé.** Dans l'exécution précédente, `fil2`, `smb mount -s 1` après `smb uninstall` rendait 0 sans rien écrire, et `smb status` montrait ensuite `session: connected` sans volume. Le driver ouvrait la session, mais ne trouvait plus de drive où monter le volume. Il refuse maintenant la connexion et la liste des partages avec `nsDrvErr` après la désinstallation ([driver.c](../../../src/extension/driver.c)). De son côté, `smb mount` ne signale plus de succès sans volume monté.

La sortie mDNS nomme l'ordinateur personnel de l'hôte ; elle n'est pas reproduite dans le README.

## Enseignements

- Le second `smb mount` rendait d'abord `error -127, MacTCP 0` : c'est `-EISCONN`, que le driver rend quand une session est déjà montée. La commande le reconnaît maintenant et le dit (exécution `n6`).
- Le `umount` de Clarice refuse les volumes d'un file system externe ; `smb umount` a été ajouté pour appeler `UnmountVol` (exécution `n8`).
- Après `smb uninstall`, `smb status` dit encore Mamba installé : le hook devient transparent, mais le driver reste dans l'unit table. Le message de `smb uninstall` a été reformulé en conséquence, après l'exécution `n8`, et exécuté dans l'essai fil rouge.
- La réponse à `Share number:` est lue sur la même entrée standard que le mot de passe, à la ligne suivante.

## Limites

- Non exécutés : `--no-reply-check`, un nom de serveur à la place d'une adresse, la recherche du sous-réseau sur un réseau réel, le refus de `shares` et `mount` quand le Chooser liste des partages, `smb servers` avec une liste enregistrée par le Chooser lui-même, `smb servers` pendant que le Chooser est ouvert.
- Un montage en invité réussi n'a pas été essayé.
- Un seul système, une seule machine émulée ; pas de matériel.

## Révisions

| Date | Révision |
| --- | --- |
| 16 décembre 2026 | Rédaction. |
| 16 décembre 2026 | Essai fil rouge, serveur enregistré, cause du refus de l'invité. |
| 16 décembre 2026 | Second essai fil rouge ; défaut de connexion après la désinstallation corrigé. |
