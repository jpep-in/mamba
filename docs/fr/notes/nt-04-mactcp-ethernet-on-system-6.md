# NT-04 · Ce qu'il faut à MacTCP pour l'Ethernet sous System 6

[English](../../en/notes/nt-04-mactcp-ethernet-on-system-6.md)

Banc : Snow v1.5.0, Plus de 4 Mo, System 6.0.8 en anglais, MacTCP 2.0.6, carte DaynaPORT émulée, Samba 4.19 témoin, extension de production `Mamba.bin`, révision `57a2e01`. Statut : exécuté en émulation ; rien n'a été essayé sur matériel.

## Objet

Un kit d'installation pour le BlueSCSI en DaynaPORT Wi-Fi doit poser le moins de fichiers possible : chaque extension prend de la place dans le system heap, et celle du Plus est déjà trop juste pour MacTCP ([CH-05](ch-05-broadcast-discovery-and-dialog.md)). Mamba n'emploie que TCP et UDP. Cette note cherche si MacTCP 2.0.6 atteint la carte DaynaPORT avec son seul driver, sans AppleTalk 58 ni EtherTalk Phase 2.

## Ce qu'installe le DaynaPORT Installer

Le « DaynaPORT Script » de l'image « DaynaPORT Installer » (Installer 3.4, DaynaPORT 7.5.3), lu hors de l'émulateur avec hfsutils et [list-resources.py](../../../scripts/list-resources.py) :

- **Constaté dans les fichiers.** « Network Resources SCSI/Link » ne contient que `DRVR` 62 `.ENET0`, 11 882 octets : c'est tout le driver SCSI/Link.
- **Lu dans le script.** Les champs des ressources `inpk`, `inra` et `infa` sont interprétés, pas documentés. Le paquet « DaynaPORT SCSI/Link » de « Customize » regroupe quatre paquets : `DRVR` 62 `.ENET0` après le retrait de tout autre `.ENET0` ; `DRVR` 127 `.ENET` (« Ethernet Shell » d'Apple) ; le tableau de bord Network ; EtherTalk Phase 2, après le retrait des anciennes versions d'EtherTalk. AppleTalk 58 forme un paquet à part, pour System 6 et pour System 7.

Sur le Plus, `DRVR` 127 ne s'installe pas à son numéro et MacTCP s'en passe ([NT-01](nt-01-mactcp-under-snow.md)).

## Images

Toutes dérivent de `build/snow/reseau/system608-reseau.hda` ([NT-01](nt-01-mactcp-under-snow.md)), dont MacTCP est réglé en `10.0.0.2`, passerelle `10.0.0.1`. Son System ne diffère de `System-avant.bin`, copie prise avant l'Installer, que par les ajouts de l'Installer : `DRVR` 62 et 127, `INIT` 18, `atlk` 1 et 3, `ltlk` 0 à 3, `iopc` 127 et 128, `ROv#` 1660 agrandi, et le retrait de `DRVR` 40 `.XPP`.

| Image | System | Fichiers retirés du System Folder |
| --- | --- | --- |
| `kit-enet0.hda` | `System-avant.bin` plus `DRVR` 62 seul | AppleTalk, EtherTalk Phase 2, Network, Responder |
| `kit-et2.hda` | même System | AppleTalk, Network, Responder |
| `kit-at58.hda` | celui de l'Installer | EtherTalk Phase 2, Network |
| `kit-sans-network.hda` | celui de l'Installer | Network |

Le System de `kit-enet0.hda` est produit par le Rez de Retro68 : `Rez --copy System-avant.bin --data <fork de données d'origine> -t ZSYS -c MACS`, avec `DRVR` 62 décrit en `data` et ses attributs `sysheap, locked`. Les drapeaux du Finder de l'original sont ensuite reportés dans l'en-tête MacBinary. Les images restent hors Git.

## Résultats

**Banc réseau.** Commande, `IMAGE` et `PRAM` variant d'une ligne à l'autre :

```bash
MAMBA_NETWORK_IMAGE=build/snow/reseau/IMAGE MAMBA_NETWORK_PRAM=build/snow/reseau/PRAM MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh
```

| Image | PRAM | Code de sortie | Observé |
| --- | --- | --- | --- |
| `system608-reseau.hda` | `pram-reseau.bin` (EtherTalk) | 0 | 113 contrôles, 0 échec |
| `kit-sans-network.hda` | `pram-reseau.bin` | 0 | 113 contrôles, 0 échec |
| `kit-sans-network.hda` | `pram-kit-et-inactive.bin` : EtherTalk, AppleTalk inactif (`$13` = `$20`) | 0 | 113 contrôles, 0 échec ; `$13` vaut encore `$20` en fin d'essai ; system heap avant le réseau identique à la ligne précédente : 707 378 octets, 11 300 libres |
| `kit-enet0.hda` | `pram-reseau.bin` | 2 | `.ENET0` s'ouvre ; `OpenDriver .IPP` ne rend pas la main avant le délai |
| `kit-enet0.hda` | `$E0`–`$E3` à zéro (LocalTalk) | 2 | même blocage |
| `kit-enet0.hda` | AppleTalk inactif (`$13` = `$20`) | 2 | même blocage |
| `kit-enet0.hda` | vierge, 256 octets nuls | 2 | même blocage ; la ROM a remis la PRAM aux valeurs par défaut (`$10` = `$A8`) |
| `kit-at58.hda` | `pram-reseau.bin`, puis vierge | 2 | même blocage |

**Interfaces proposées par MacTCP.** Le tableau de bord est ouvert dans le vrai Finder, par le Control Panel :

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=60 MAMBA_NETWORK_IMAGE=build/snow/reseau/IMAGE MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh --drag 20,9,40,139,26000 --click 140,195,45000 --screenshot-at 56000
```

| Image | Ce que montre MacTCP |
| --- | --- |
| `kit-enet0.hda` | LocalTalk seul |
| `kit-et2.hda` | LocalTalk seul |
| `kit-at58.hda` | alerte au démarrage, « A driver for the selected AppleTalk connection could not be found. The built-in LocalTalk port will be used instead. » |
| `kit-sans-network.hda` | « Ethernet Built-In », sous l'icône d'EtherTalk |

## Enseignements

- **Constaté en émulation.** Sous System 6.0.8, MacTCP 2.0.6 ne propose l'Ethernet que si AppleTalk 58 et EtherTalk Phase 2 sont installés tous deux. Le driver `.ENET0` seul ne suffit pas, avec aucune des PRAM essayées.
- **Déduit.** MacTCP trouve l'interface Ethernet par l'`adev` EtherTalk, que charge le LAP Manager d'AppleTalk 58 (`INIT` 18). L'AppleTalk de la ROM du Plus, de phase 1, ne connaît que LocalTalk et ne charge pas cet `adev`.
- **Constaté en émulation.** Le tableau de bord Network n'est pas nécessaire : sans lui, le banc passe entier. Son rôle ordinaire, choisir EtherTalk comme lien, est tenu ici par la PRAM.
- **Constaté en émulation.** MacTCP sur EtherTalk fonctionne quand AppleTalk est inactif dans le Chooser, ce qui concorde avec le guide MacTCP d'Eric Behr pour l'Ethernet direct. Il faut qu'AppleTalk 58 soit installé, mais pas actif. Le system heap mesuré avant l'ouverture du réseau est le même dans les deux cas : désactiver AppleTalk ne libère rien à ce stade.
- **Proposé.** Un kit pour System 6 installe donc `DRVR` 62, AppleTalk 58, EtherTalk Phase 2, MacTCP et Mamba. Sous System 7.5.3 avec Open Transport, `DRVR` 62 suffit ([NT-03](nt-03-system-7-network.md)).

## Limites

- Le blocage à l'ouverture de `.IPP` est observé sous Snow, qui n'émule pas LocalTalk. Sur un vrai Macintosh, MacTCP ouvrirait sans doute LocalTalk, sans voir davantage l'Ethernet ; non essayé.
- Sans le tableau de bord Network, la manière de choisir EtherTalk sur un vrai Macintosh reste à établir : garder Network, ou écrire la PRAM depuis l'installeur.
- Le journal ne dit pas si `.MPP` est ouvert : AppleTalk inactif est établi par la PRAM, pas par l'état du driver. Le system heap n'est pas mesuré après l'ouverture de `.IPP`.
- Seul AppleTalk 58 a été essayé ; la phase 2 apparaît avec AppleTalk 53, et les versions 53 à 57 n'ont pas été essayées ([NT-07](nt-07-appletalk-and-mactcp-versions.md)).
- Seul MacTCP 2.0.6 a été essayé ; ni les versions non officielles 2.0.7 à 2.1 ni System 6.0.7 ne l'ont été.
- La lecture du DaynaPORT Script est une interprétation de ses ressources.

## Révisions

| Date | Révision |
| --- | --- |
| 30 octobre 2026 | Rédaction. |
| 30 octobre 2026 | Essai avec AppleTalk inactif sur EtherTalk. |
| 2 novembre 2026 | Renvoi à NT-07 pour les versions 53 à 57. |
