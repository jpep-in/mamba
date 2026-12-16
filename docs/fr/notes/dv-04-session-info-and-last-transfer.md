# DV-04 · Informations de session et dernier transfert ; marge de `sysz`

[English](../../en/notes/dv-04-session-info-and-last-transfer.md)

Banc : Snow 85608d8 (snow-runner), Macintosh Plus, 4 Mo, System 6.0.8 sur l'image réseau du banc (MacTCP, `--ethernet 3`) ; Clarice 0.9.1 ; Mamba en profil de production, `0.7.1d16 (2f2c1cf-dirty)` ; serveur Samba témoin par `scripts/tcp-relay.py` (port 1446). Révision `2f2c1cf` plus l'arbre de travail. Statut : exécuté en émulation ; calcul des débits testé sur l'hôte.

## Objet

Le driver `.Mamba` reçoit trois codes, que la commande `smb` de Clarice emploie :
- `Status` 131 (`kMambaCsSession`) rend une structure `MambaSession` : état, dialecte négocié, serveur, partage, utilisateur, heure d'ouverture de la session, et dernier fichier lu sur le volume SMB (`MambaTransfer`) ;
- `Control` 133 (`kMambaCsResetStats`) remet à zéro les compteurs et le dernier transfert ;
- `Control` 134 (`kMambaCsClearTrace`) vide le trace log.

La note vérifie ces codes et la mesure du dernier transfert, et consigne la marge de la ressource `sysz` que l'essai a fait apparaître.

## Mesure du dernier transfert

[smb_files.c](../../../src/extension/smb_volume/smb_files.c) garde, pour chaque fork ouverte sur le serveur, l'heure de son `Open`, les octets rendus à l'application et les ticks passés dans ses `Read`. Au `Close`, si des octets ont été lus, il recopie ces valeurs, le nom et la fork dans `MambaTransfer`. Le temps de bout en bout va de l'`Open` à la fin du `Close`. L'horloge est `Ticks`, au soixantième de seconde, lue dans le hook sans appel au Memory Manager. Les forks servies depuis la mémoire, le Desktop et `Icon\r`, ne sont pas comptées.

`smb info` en tire deux débits en kilo-octets (1 024 octets) par seconde, calculés en entiers 32 bits ([smb_format.c](../../../src/clarice/smb_format.c)). La division 64 bits de libgcc apportait une section `.eh_frame` que le packer de modules de Clarice refuse (`unsupported relocation 0`). Le calcul est exact pour toute taille et toute durée tenant sur 32 bits ; `tests/host/test_smb_format.c` le vérifie, jusqu'à 4 Go en une seconde.

## Méthode

Une copie de l'image réseau reçoit le nouveau Mamba, avec un serveur enregistré, et le module `smb.clx`. Commandes tapées par `--keys`, sorties relues avec `hcopy -t` :

```sh
snow-runner --rom MacPlus-v3.ROM --hdd 0=net7.img --work-dir fil5 --pram pram.bin \
  --ethernet 3 --datetime "2026-12-16 12:00:00" --seconds 600 --cycles 7300000000 …
```

Deux exécutions : `x3` (codes isolés, `TeachText 1.2` pour une resource fork) et `fil5`, l'essai fil rouge dont le [README de la commande](../../../src/clarice/README.fr.md) reproduit les sorties.

## Résultats

| Commande | Sortie observée | Statut |
| --- | --- | --- |
| `smb info`, partage monté | serveur, partage `temoin`, utilisateur `mamba`, `SMB 2.1`, `replies checked`, durée de connexion | 0 |
| `smb stats --reset` | `SMB counters reset.` ; ensuite 0 appel, 0 octet | 0 |
| `smb trace --clear` | `Trace log cleared.` ; numéros d'ordre repartis de 0 | 0 |
| `cat temoin-64k.txt > /dev/null` puis `smb info` | 65 536 octets ; de bout en bout 1,8 s, 36,6 Ko/s ; dans Mamba 1,6 s, 40,0 Ko/s | 0 |
| `cp temoin-64k.txt copie.txt` puis `smb info` | de bout en bout 2,2 s, 28,9 Ko/s ; dans Mamba 1,6 s, 40,9 Ko/s | 0 |
| `cp 'TeachText 1.2' tt` puis `smb status` | `last file: TeachText 1.2 (resource fork), 19052 bytes in 0.8 s, 23.8 KB/s` | 0 |
| `smb info autre` | `no Mamba volume has that name.` | 1 |
| `smb stats --bogus` | `Usage: smb stats [--reset]` | 2 |

Le temps passé dans Mamba ne change pas entre `cat` vers `/dev/null` et `cp` ; l'écart de 0,6 s avec `cp` est l'écriture de la copie sur le disque de démarrage. Ces débits sont ceux de Snow et ne valent que pour comparer deux essais.

## Marge de `sysz`

La première exécution de cette version a échoué au montage : `the server could not be reached (error 0, MacTCP 0)`, et `smb stats` montrait un bloc de libsmb2 de 0 octet. La réservation du bloc de 112 Ko, au démarrage puis à la connexion, avait échoué (`memFullErr`). La ressource `sysz` du profil de production demandait 384 Ko de system heap. Le code a grossi depuis [MM-03](mm-03-production-profile.md), et environ 2 Ko de plus ont suffi à priver le bloc de place. La version `0.7.1d15` réservait encore ce bloc ([DV-03](dv-03-smb-commands-against-samba.md)) : la marge restante était donc inférieure à 2 Ko.

Avec `sysz` porté à 392 Ko ([mamba_init.r](../../../src/extension/mamba_init.r)), `smb stats` montre au démarrage `libsmb2 block 0 in use, 0 at peak, 114684 bytes` et `memory reserved 126976 bytes`, et le montage réussit. Le coût de ces 8 Ko pour les applications n'a pas été remesuré. La ressource a ensuite été ramenée à 344 Ko, une fois libsmb2 privée du texte de ses messages d'erreur ([MM-04](mm-04-libsmb2-error-strings.md)).

`smb` signalait ce cas par un message trompeur : `memFullErr`, rendu avant toute connexion, passait pour une erreur réseau. Il dit maintenant que Mamba n'a pas pu réserver sa mémoire dans le system heap ; ce message est compilé, pas exécuté.

## Limites

- Les durées sont mesurées au soixantième de seconde : un fichier lu en moins d'une seconde donne un débit approximatif.
- Seul le dernier fichier fermé est gardé ; une copie de plusieurs fichiers ne donne que le dernier.
- Non essayés : SE/30, System 7, matériel ; un fichier de plus de 64 Ko ; la mesure de la place libre restant dans le system heap.

## Révisions

| Date | Révision |
| --- | --- |
| 16 décembre 2026 | Rédaction. |
| 16 décembre 2026 | Renvoi vers MM-04 : `sysz` ramenée à 344 Ko. |
