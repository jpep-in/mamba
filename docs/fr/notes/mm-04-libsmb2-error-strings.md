# MM-04 · libsmb2 sans le texte de ses messages d'erreur

[English](../../en/notes/mm-04-libsmb2-error-strings.md)

Banc : Snow 85608d8 (snow-runner), Macintosh Plus, 4 Mo, System 6.0.8 sur l'image réseau du banc (MacTCP, `--ethernet 3`) ; Clarice 0.9.1 et la commande `smb` ; Mamba en profil de production, `0.7.1d16 (2f2c1cf-dirty)` ; serveur Samba témoin par `scripts/tcp-relay.py` (port 1446). Révision `2f2c1cf` plus l'arbre de travail. Statut : tailles mesurées sur les binaires ; fonctionnement exécuté en émulation.

## Objet

La ressource `sysz` du profil de production avait dû passer de 384 à 392 Ko, la marge étant tombée sous 2 Ko ([DV-04](dv-04-session-info-and-last-transfer.md)). La note répartit le code résident par composant, retire ce qui ne sert pas, puis mesure la marge restante.

## Méthode de répartition

Chaque symbole du binaire lié (`MambaInit.flt.gdb`, `m68k-apple-macos-nm -S`) est rattaché au fichier objet qui le définit : fichiers de l'extension, `libsmb2mac.a`, libc, libgcc, runtime de Retro68. Les chaînes littérales n'ont pas de symbole ; elles sont repérées dans `.data` par les plus grands intervalles sans symbole (`objcopy -O binary -j .data`). La répartition est juste à 1 Ko près.

## Répartition avant le changement

Profil de production, 201,2 Ko de code et de données et 56,6 Ko de BSS :

| Composant | Taille |
| --- | ---: |
| libsmb2, code | 88 Ko |
| libsmb2, noms des statuts NT (`STATUS_NO_SUCH_FILE`…) | 16 Ko |
| libsmb2, autres messages d'erreur | 13 Ko |
| Table des nœuds (BSS, 512 nœuds de 94 octets) | 47 Ko |
| libc : `printf` 3,9 Ko, stdio 5,7 Ko, `strerror` 2,7 Ko, divers | 14 Ko |
| Reste du volume SMB : session, fichiers, listage, volume | 17 Ko |
| Réseau : couche socket, TCP, recherche des serveurs | 14,5 Ko |
| Métadonnées, dont un tampon de 4,8 Ko | 8 Ko |
| Icônes, types de fichiers, noms | 6 Ko |
| Driver, trace log, hook, installation | 3,5 Ko |

Deux parties ne servent pas à l'extension :
- **Le texte des messages.** libsmb2 rédige un message à chaque erreur (`smb2_set_error`, `smb2_set_nterror`), avec `vsnprintf` et, pour les erreurs du serveur, `nterror_to_str`. L'extension ne lit jamais ce texte (`smb2_get_error`) ; elle n'emploie que le statut NT et le code rendu à ses callbacks.
- **La lecture de `NTLM_USER_FILE`.** `smb2_set_password_from_file` lit un mot de passe dans le fichier qu'indique cette variable d'environnement. Elle lie `fopen`, `fgets` et le reste de stdio, et n'a pas de sens sur un Macintosh.

La division 64 bits de libgcc (2,7 Ko) sert aux conversions de dates SMB ; la table des nœuds est un choix de conception, presque sans remplissage.

## Changement

- Patch 0007 de libsmb2 (`lib/init.c`) : deux options de construction. `SMB2_NO_ERROR_STRINGS` copie le message sans le mettre en forme. `SMB2_NO_PASSWORD_FILE` vide `smb2_set_password_from_file`. Les définitions de `smb2_set_error` et `smb2_set_nterror` écrivent le nom entre parenthèses, pour qu'une macro du même nom ne les développe pas.
- [no_error_strings.h](../../../src/smb2port/no_error_strings.h), inclus en tête de chaque fichier de libsmb2 dans une seconde construction (`smb2mac_quiet`) : à chaque appel, le texte et ses arguments sont remplacés par une chaîne vide, ou par une espace quand le message n'était pas vide, car `smb2_set_error` n'efface le statut NT que pour un message vide. Les 773 appels ont été relus automatiquement : aucun argument n'a d'effet de bord.
- [CMakeLists.txt](../../../CMakeLists.txt) : le profil de production est lié à `smb2mac_quiet`. Le profil de diagnostic et MambaTest, qui affiche les messages, gardent `smb2mac`. `SMB2_NO_PASSWORD_FILE` vaut pour les deux constructions.

## Tailles

| Binaire | Code et données avant | Après | BSS |
| --- | ---: | ---: | ---: |
| `MambaInit.flt`, production | 201,2 Ko | 150,9 Ko | 56,6 Ko |
| `MambaTrace.flt`, diagnostic | — | 207,7 Ko | 76,9 Ko |

En production, le code perd 18,7 Ko et les données 31,6 Ko, soit 50,3 Ko. `nterror_to_str`, `vsnprintf`, `strerror` et stdio ne sont plus liés. `_svfiprintf_r` reste, pour les `snprintf` de l'extension et de libsmb2. En diagnostic, seule la lecture de `NTLM_USER_FILE` disparaît : le fichier `MambaTrace.flt` perd 6,7 Ko.

## Essai

Image réseau avec le nouveau Mamba (un serveur enregistré) et `smb.clx`, commandes tapées par `--keys`, sorties relues par `hcopy -t` (exécution `q1`) :

| Commande | Sortie observée | Statut |
| --- | --- | --- |
| `smb stats` au démarrage | `libsmb2 block 0 in use, 0 at peak, 114684 bytes`, `memory reserved 126976 bytes` | 0 |
| `smb mount`, mot de passe faux | `the server refused the user name or the password (-5023)` | 1 |
| `smb mount` sur le port 1447, fermé | `the server could not be reached (error -128, MacTCP -23005)` | 1 |
| `smb mount` d'un partage absent | `the server could not be reached (error -2, MacTCP -23012)` | 1 |
| `smb mount` du partage `temoin` | `mounted: /mnt/temoin` | 0 |
| `ls -l`, `cat temoin-64k.txt`, `cp 'TeachText 1.2'` | listage complet, 65 536 octets lus, resource fork de 19 052 octets copiée | 0 |
| `cat /mnt/temoin/absent.txt` | `No such file or directory` | 1 |
| `smb shares`, puis `smb mount -s 1` et `smb umount` | trois partages, montage et démontage | 0 |

Le refus du mot de passe est toujours reconnu : il repose sur le statut NT, conservé. Le partage absent présenté comme un serveur injoignable, et le compteur `connections lost` porté à 1 par l'attente expirée sur le port fermé, ne dépendent pas du texte des messages. Ils sont antérieurs à ce changement.

## Marge de la ressource `sysz`

Démarrages de 60 secondes avec une copie du fichier Mamba dont seule la valeur de `sysz` change, lecture de `memory reserved` par `smb stats` :

| `sysz` | Bloc et pile réservés au démarrage |
| ---: | --- |
| 312 Ko | non |
| 320 Ko | non |
| 328 Ko | non |
| 336 Ko | oui |

La valeur retenue, 344 Ko ([mamba_init.r](../../../src/extension/mamba_init.r)), laisse donc entre 8 et 16 Ko de marge, contre moins de 2 Ko auparavant. Elle est inférieure de 48 Ko aux 392 Ko précédents.

## Limites

- Le coût pour les applications, mesuré par la mémoire libre du Finder dans [CH-02](ch-02-chooser-connection.md), n'a pas été remesuré.
- Le montage n'a été essayé qu'avec 344 Ko ; à 336 Ko, seule la réservation au démarrage l'a été.
- Non essayés : SE/30, System 7, matériel.
- La ressource `sysz` du profil de diagnostic, 536 Ko, n'a pas été revue.

## Révisions

| Date | Révision |
| --- | --- |
| 16 décembre 2026 | Rédaction. |
