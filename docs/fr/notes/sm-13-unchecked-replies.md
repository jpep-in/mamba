# SM-13 · Réponses non vérifiées, au choix de l'utilisateur

[English](../../en/notes/sm-13-unchecked-replies.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin, signature exigée par le client dans MambaTest. Révision de base `2c45f16` plus ce changement. Statut : exécuté en émulation, pas encore sur matériel.

## Objet

Avec un serveur qui exige la signature, comme le partage de fichiers de macOS, la vérification du HMAC-SHA256 de chaque réponse borne la lecture, même en assembleur ([SM-11](sm-11-read-throughput.md)). À la demande de l'utilisateur, le Chooser propose de ne plus vérifier les réponses, pour un montage à la fois. Cette note décrit l'option, ce qu'elle retire et ses essais.

## Ce que l'option retire

| Élément | Option décochée (défaut) | Option cochée |
| --- | --- | --- |
| Requêtes de la SE/30 | signées | signées |
| Réponse finale de l'ouverture de session, qui authentifie le serveur | vérifiée | vérifiée |
| Réponses suivantes : listes, métadonnées, données lues | vérifiées | **non vérifiées** |
| Confidentialité | aucune (SMB 2.1 ne chiffre pas) | aucune |

Sans vérification, une machine capable de modifier le trafic entre le Macintosh et le serveur, par usurpation ARP sur le même Wi-Fi par exemple, peut changer le contenu d'un fichier lu ou d'une liste sans que Mamba le voie. L'option ne convient donc qu'à un réseau de confiance.

## Réalisation

- **libsmb2, patch 0005** ([0005-skip-reply-signature-check.patch](../../../patches/libsmb2/0005-skip-reply-signature-check.patch)) : une variable `mamba_skip_reply_signatures`, nulle par défaut, saute la vérification des réponses autres que NEGOTIATE et SESSION_SETUP. La vérification de la réponse finale de SESSION_SETUP, dans `libsmb2.c`, n'est pas touchée.
- **Driver** : `MambaConnect` porte un champ `skip_reply_checks`. Seule la valeur `kMambaSkipReplyChecks` (`'NoCk'`) coupe la vérification : une requête d'une entrée du Chooser plus ancienne, où le champ n'existe pas, ne peut pas la couper par hasard. La variable n'est posée qu'une fois le partage connecté, et remise à zéro à la fin de la session, au démontage comme à l'abandon du choix. Les statistiques du driver l'exposent (`replies_unchecked`).
- **Chooser** : une case « Speed over safety (trusted network) » dans le dialogue du choix du partage, décochée à chaque ouverture et jamais enregistrée. La liste des partages s'affiche désormais même pour un partage unique, pour porter ce choix ; le montage direct d'un partage unique ([CH-05](ch-05-broadcast-discovery-and-dialog.md)) est abandonné.

## Essais

```bash
MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

| Essai, sous Snow | SE/30 | Plus |
| --- | --- | --- |
| Session libsmb2 sans signature, fichier de 64 Ko | 1 097 ticks | 1 716 ticks |
| Signée, réponses vérifiées | 1 220 ticks | 2 100 ticks |
| Signée, réponses non vérifiées | 1 103 ticks | 1 723 ticks |
| Cksum du fichier dans les trois cas | juste | juste |
| Driver : option active pendant le montage demandé, nulle après le démontage | constaté | constaté |
| Banc réseau, diagnostic | 135 contrôles sur 135 | 135 contrôles sur 135 |
| Chooser : case affichée, cochée, partage « temoin » monté | — | constaté |

Sans vérification, une session signée lit aussi vite qu'une session sans signature.

## Essai sur matériel

SE/30 réelle sous System 6.0.7, partage de fichiers d'un Mac sous macOS 15.7.4 Sequoia (version relevée le 21 octobre 2026), BlueSCSI en Wi-Fi, révision `0af0b98`, rapporté par l'utilisateur : copie d'un fichier de 8,1 Mo par le Finder.

| Copie de 8,1 Mo | Durée | Débit |
| --- | --- | --- |
| Avant le SHA-256 en assembleur | 5 min 30 | environ 25 Ko/s |
| Case décochée, réponses vérifiées | 4 min 23 | environ 31 Ko/s |
| Case cochée | 1 min 12 | environ 115 Ko/s |

Case cochée, la copie dépasse le débit de Fetch sur la même machine (88 Ko/s, [CH-05](ch-05-broadcast-discovery-and-dialog.md)).

## Limites

- L'option vaut pour toutes les réponses du montage, pas seulement pour les données lues.

## Révisions

| Date | Révision |
| --- | --- |
| 20 octobre 2026 | Rédaction. |
| 20 octobre 2026 | Copie de 8,1 Mo sur la SE/30 réelle, case cochée et décochée. |
| 21 octobre 2026 | Systèmes de la SE/30 et du Mac serveur précisés. |
