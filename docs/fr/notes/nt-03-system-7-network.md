# NT-03 · Réseau sous System 7.0.1 et 7.5.3 sur la SE/30

[English](../../en/notes/nt-03-system-7-network.md)

Banc : Snow v1.5.0, SE/30 de 8 Mo, System 7.0.1 avec MacTCP 2.0.6, System 7.5.3 avec Open Transport, carte DaynaPORT émulée, Samba 4.19 témoin. Révision de base `1609494` plus ce changement. Statut : exécuté en émulation ; rien n'a été essayé sur matériel.

## Objet

Jusqu'ici, le réseau n'avait été essayé que sous System 6.0.8. Cette note rend compte du banc réseau complet, MambaTest et le volume SMB, joué sur la SE/30 sous System 7.0.1 avec MacTCP, puis sous System 7.5.3 avec Open Transport et sa compatibilité MacTCP. Elle décrit la préparation des deux images et les deux écarts trouvés dans MambaTest.

## Résultats

| Essai | 7.0.1, MacTCP | 7.5.3, Open Transport |
| --- | --- | --- |
| Banc réseau, profil de diagnostic | 124 contrôles sur 124 | 124 contrôles sur 124 |
| Banc réseau, profil de production | 67 contrôles sur 67 | 67 contrôles sur 67 |
| Session libsmb2 sur le partage `temoin` | 610 ticks | 739 ticks |
| Lecture de 64 Ko par le File Manager, volume Mamba | 984 ticks | 828 ticks |
| Découverte par MambaTest : mDNS vers le Mac du banc, NetBIOS vers le Samba témoin | les deux serveurs trouvés, 135 et 143 ticks | les deux serveurs trouvés, 243 et 242 ticks |
| System heap libre au démarrage, production | 109 328 octets | 302 120 octets |

Les deux systèmes servent le volume SMB comme sous 6.0.8 : découverte UDP, listage, lecture, resource fork lu par le Resource Manager, noms Macintosh, éviction des nœuds, perte du réseau, reconnexion et libération du bloc après le démontage. Le driver `.Mamba` et MacTCP s'ouvrent sans changement du code de l'extension. Sous System 7, le system heap grandit à la demande : la place gardée pour MacTCP ([CH-02](ch-02-chooser-connection.md)) n'y est pas nécessaire, mais ne gêne pas.

## Images réseau

Les deux images restent hors Git, dans `build/snow/reseau/`, et partent des volumes d'[Infinite Mac](https://github.com/mihaip/infinite-mac) enveloppés par [partition-image.py](../../../scripts/partition-image.py). La PRAM désigne EtherTalk (`$E0`–`$E3` = `00 00 00 0A`), comme sous 6.0.8 ([NT-01](nt-01-mactcp-under-snow.md)).

**7.0.1 : `se30-701-enet.hda`, PRAM `pram-se30-701.bin`.** MacTCP 2.0.6, MacTCP Prep et MacTCP DNR sont copiés dans le System Folder. L'installeur DaynaPORT 7.5.3 se termine sans erreur mais n'ajoute rien au System : sa liste de drivers reste celle de l'original, et le tableau de bord MacTCP n'affiche aucune connexion Ethernet ; MambaTest reçoit alors `-43` à l'ouverture de `.IPP`. Deux ressources ont été reprises du System 6.0.8 où le même installeur avait réussi, puis ajoutées au System 7.0.1 par Rez :

| Ressource | Origine | Rôle |
| --- | --- | --- |
| `DRVR` 62 `.ENET0` | DaynaPORT SCSI/Link 1.2.2f0 | Driver de la carte |
| `DRVR` 127 `.ENET` | Ethernet Shell 127.0.5, Apple | Remplace le shell 127.0.1 de 7.0.1 |

Les deux ont été ajoutées ensemble : l'ajout du seul `.ENET0` sous le shell 127.0.1 n'a pas été essayé. MacTCP trouve alors la carte ; son adresse et sa passerelle (`10.0.0.2`, `10.0.0.1`) sont celles de l'image 6.0.8.

**7.5.3 : `se30-753-ot.hda`, PRAM `pram-se30-753.bin`.** L'image contient Open Transport 68K, ENET Compatibility et le tableau de bord TCP/IP, mais pas MacTCP. Seul `DRVR` 62 `.ENET0` est ajouté : le shell Ethernet 127.2 de 7.5.3 le trouve. Le tableau de bord TCP/IP, ouvert dans l'émulateur, propose alors « Alternate Ethernet » ; il est réglé à la main, le NAT de Snow n'offrant pas de serveur DHCP :

| Champ | Valeur |
| --- | --- |
| Connect via | Alternate Ethernet |
| Configure | Manually |
| IP Address | `10.0.0.2` |
| Subnet mask | `255.255.255.0` |
| Router address | `10.0.0.1` |

## Commandes

```bash
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

```bash
MAMBA_SECONDS=300 MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-753-ot.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-753.bin scripts/network-bench.sh
```

`MAMBA_INIT=build/retro68/Mamba.bin` choisit le profil de production. Sous 7.5.3, le démarrage prend environ 80 secondes émulées, d'où le délai de 300 secondes.

## Installation depuis la disquette de distribution

Les trois fichiers de `Mamba.dsk` ([construction](../contributing/build.md)) ont été copiés dans un dossier de l'image 7.5.3, qui ne contenait pas Mamba ; la ROM éjecte une disquette sans System, d'où cette copie. Dans le Finder, sous l'émulateur :

| Étape | Constat |
| --- | --- |
| Double-clic sur « Lisez-moi » | SimpleText l'ouvre ; accents et version corrects |
| Mamba glissé sur l'icône du System Folder | le Finder propose de le ranger dans Extensions ; « OK » l'y range |
| MambaChooser glissé de même | même dialogue, même résultat |
| Redémarrage, Chooser | l'icône MambaChooser apparaît ; un clic affiche « Select an SMB server: », liste vide faute de serveur sur le sous-réseau du NAT |

## Écarts trouvés

**Temps donné au driver.** Après le démontage, le bloc de libsmb2 est rendu au system heap par le `accRun` du driver `.Mamba`. Sous 7.0.1, la boucle d'attente de MambaTest, qui n'appelait que `SystemTask`, n'a jamais obtenu ce `accRun` : trois contrôles échouaient, avec un compteur de libérations à zéro. Avec `GetNextEvent`, masque vide, dans la même boucle, le bloc est rendu. MambaTest initialise désormais le Toolbox pour pouvoir l'appeler ; sans cette initialisation, `GetNextEvent` bloquait l'essai. Le Finder appelle les routines d'événements dans sa boucle principale : la libération devrait donc s'y produire, mais elle n'a pas été observée sous le Finder de System 7.

**Compatibilité MacTCP d'Open Transport.** Deux comportements diffèrent de MacTCP :

| Essai | MacTCP | Open Transport 7.5.3 |
| --- | --- | --- |
| Connexion refusée par l'hôte | `openFailed` (-23015) | `connectionTerminated` (-23012) |
| 64 Ko reçus dans un tampon de flux de 8 Ko | reçus | 8 760 octets, puis plus rien jusqu'au délai, dans les trois passages |
| 64 Ko reçus avec 32 ou 64 Ko de tampon | reçus | reçus |

Le contrôle du refus accepte les deux codes. Le tampon de 8 Ko n'est plus que mesuré : les sockets de Mamba emploient 32 Ko ([transport](../how-it-works/transport.md)). Ce retrait fait passer le banc de diagnostic de 125 à 124 contrôles, et celui de production de 68 à 67.

## Limites

- La connexion par le Chooser n'a été essayée ni sous 7.0.1 ni sous 7.5.3 ; sous 7.5.3, seul l'affichage de l'entrée l'a été.
- L'installation du driver DaynaPORT par Rez remplace l'installeur ; sur matériel, l'installeur ou un System déjà équipé reste à essayer.
- La libération du bloc sous le Finder de System 7 n'a pas été observée.

## Révisions

| Date | Révision |
| --- | --- |
| 19 octobre 2026 | Rédaction. |
