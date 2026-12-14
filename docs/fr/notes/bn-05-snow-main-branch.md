# BN-05 · Passage à la branche principale de Snow

[English](../../en/notes/bn-05-snow-main-branch.md)

Banc : Snow, révision `85608d8` de la branche principale (8 décembre 2026), comparée à v1.5.0 et v1.6.0 ; Plus de 4 Mo sous System 6.0.8, SE/30 de 8 Mo sous 6.0.8, 6.0.7 et 7.0.1, LC sous 7.0.1 ; Samba 4.19 témoin. Révision de base `67f1c79` plus ce changement, version `0.7.0d29`. Statut : exécuté en émulation ; rien n'a été essayé sur matériel.

## Objet

Le banc reposait sur Snow v1.5.0, avec un correctif local de son NAT ([SM-11](sm-11-read-throughput.md)). Snow v1.6.0 ajoute le Macintosh LC et sa vidéo couleur intégrée, ce qui permet de voir les icônes en couleur de System 7 ([FN-07](fn-07-volume-colour-icon.md)), et sa réécriture du NAT corrige la perte d'octets de SM-11. Mais v1.6.0 casse la carte DaynaPORT : sous System 6.0.8, sur le Plus, `OpenDriver(".ENET0")` rend −1, et MambaTest s'arrête avant le réseau. Annuler localement quatre commits du contrôleur SCSI 5380 de v1.6.0 (`31ba219`, `4b827dd`, `6b5c637`, `f4ced35`) rend la carte au driver. Cette note établit que la branche principale corrige ce défaut sans correctif local, décrit le portage de snow-runner et rend compte de la vérification complète du banc.

## Portage de snow-runner

La branche principale décrit les périphériques par une liste de configurations : bus, emplacement, modèle de périphérique, ROM et fonction. [main.rs](../../../tools/snow-runner/src/main.rs) en tient compte :

- les disques SCSI, la carte DaynaPORT (`DaynaPortScsiLink`, lien NAT ou tap) et la vidéo de la SE/30 sont donnés à `Emulator::new` ; snow-runner refuse de démarrer si Snow écarte l'un d'eux ;
- la disquette passe par `LoadMedia` sur l'emplacement `1` du bus SWIM ;
- la capture réseau et la souris nomment l'adaptateur et l'écran ;
- la lecture de la mémoire, qui reposait sur `Disassemble` et l'événement `NextCode`, disparus, passe par `MemoryExport` en adresses logiques. Snow écrit la plage dans un fichier pendant le tick qui suit la commande, et rend en zéros ce qu'il ne peut pas lire. Les vidages (`--dump`, `--dump-deref`) et le relevé des arrêts (`--break`, `--watch`) en dépendent.

Le correctif du NAT, la copie de Snow préparée par `prepare-snow.sh` et le dossier `patches/snow` sont retirés : la branche principale contient la correction amont de SM-11.

**Vérification du portage.** Le même essai, le vrai Finder sous 6.0.8 sur le Plus pendant 40 secondes avec MambaTrace, a été joué avec l'ancien snow-runner (v1.5.0) et le nouveau :

```bash
MAMBA_SECONDS=40 MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin scripts/snow-bench.sh --finder --dump-deref 3F2,-4,41D0 --dump 3F2,4 --watch 3F2 --break-max 3
```

| Relevé | v1.5.0 | Branche principale |
| --- | --- | --- |
| Code de sortie | 0 | 0 |
| Cycles émulés en 40 s | 2 865 981 542 | 6 507 889 248 |
| `--dump 3F2,4` | identique | identique |
| `--dump-deref` | `$0003F2 → $0242B8 → $065B94`, 16 848 octets | même chaîne, mêmes 16 848 octets |
| Trace log décodé par `trace-log.py` | 19 entrées, aucune perdue | texte identique |
| `--watch 3F2`, `arrets.log` | 3 arrêts | 3 arrêts aux mêmes PC et registres ; les octets sous A0 diffèrent aux deux derniers, une zone de pile relevée à un instant différent |

La branche principale émule 2,3 fois plus de cycles dans le même temps réel.

## Deux défauts du banc

Sur la branche principale, le banc réseau du Plus trouve la carte (`.ENET0` err 0) et joue ses 203 contrôles, dont trois échouent. Les mêmes trois échouent avec v1.6.0 corrigée localement. Ils viennent du banc, non de Snow ni de Mamba.

**Relais de commande.** Les contrôles de coupure et de relais muet envoient un octet au port de commande du [relais](../../../scripts/tcp-relay.py). Le relais garde dans sa liste les connexions que le Macintosh a déjà fermées. Avec le nouveau NAT, ces fermetures parviennent à l'hôte ; macOS refuse alors `SO_LINGER` sur leur socket (`EINVAL`), l'exception termine le thread de commande, la coupure n'a pas lieu, et la commande suivante est refusée (−23015). Le relais ignore désormais cette erreur : il n'y a rien à réinitialiser sur une connexion déjà fermée.

**Écho asynchrone.** Le contrôle « tcp async echo, application not blocked » exigeait que MambaTest compte au moins un tour de boucle pendant l'attente de la réception. Le NAT de la branche principale renvoie l'écho pendant l'envoi, qui est synchrone : la réception est terminée avant l'attente, et le compte est nul. Le contrôle vérifie désormais que la réception est encore en cours quand `TCPRcv` rend la main ([tcp_tests.c](../../../src/test_app/tcp_tests.c)) ; le nombre de tours est seulement affiché.

## Résultats

```bash
scripts/network-bench.sh
```

```bash
MAMBA_MACHINE=SE30 MAMBA_NETWORK_IMAGE=build/snow/reseau/se30-701-enet.hda MAMBA_NETWORK_PRAM=build/snow/reseau/pram-se30-701.bin scripts/network-bench.sh
```

```bash
scripts/snow-matrix.sh
```

| Essai | Code de sortie | Résultat |
| --- | --- | --- |
| Banc réseau, Plus, 6.0.8 | 0 | 203 contrôles sur 203 ; réception encore en cours après `TCPRcv` ; coupure : erreur −36 en 1 tick ; relais muet : erreur −36 après 902 ticks |
| Banc réseau, SE/30, 7.0.1 | 0 | 205 contrôles sur 205 ; coupure : −36 en 0 tick ; relais muet : −36 après 900 ticks |
| Matrice, Plus et SE/30, 6.0.8, 6.0.7, 7.0.1 | 0 | 105 contrôles sur 105 dans chacune des six cases |
| LC, 7.0.1, 256 couleurs, vrai Finder et Chooser | 0 | icône du volume `temoin` et icône du dialogue « Other… » en couleur ([FN-07](fn-07-volume-colour-icon.md)) |

Le délai du relais muet est celui de Snow v1.5.0 (902 ticks) ; la coupure, vue après 57 ticks avec v1.5.0, l'est maintenant presque aussitôt.

`MAMBA_MACHINE=SE30` employé seul garde l'image et la PRAM du Plus : la ROM de la SE/30 réinitialise cette PRAM, AppleTalk ne désigne plus EtherTalk, et `.ENET0` rend −1. Le constat est le même avec v1.5.0, v1.6.0 corrigée et la branche principale ; ce n'est pas une régression.

## Limites

- La révision `85608d8` n'est pas une version publiée de Snow. Elle est épinglée dans [Cargo.toml](../../../tools/snow-runner/Cargo.toml) et `Cargo.lock`.
- Le banc réseau de la SE/30 sous 6.0.8 n'a pas été rejoué : aucune PRAM de la SE/30 pour l'image 6.0.8 n'est conservée.
- Les retards du NAT décrits dans [test-bench.md](../contributing/test-bench.md), environ 200 ms par acquittement et 45 secondes de garde après une fermeture ([SM-10](sm-10-intermittent-connection-refusal.md)), ont été mesurés avec v1.5.0 et n'ont pas été remesurés.
- La carte Ethernet PDS du LC et la DaynaPORT E/si30 de la SE/30, ajoutées par la branche principale, ne sont pas employées.
- Le profil de production, System 7.5.3 et le banc de comparaison avec AppleShare ([BN-04](bn-04-appleshare-comparison.md)), dont l'interface tap ne se construit que sous Linux, n'ont pas été rejoués.

## Révisions

| Date | Révision |
| --- | --- |
| 14 décembre 2026 | Rédaction. |
