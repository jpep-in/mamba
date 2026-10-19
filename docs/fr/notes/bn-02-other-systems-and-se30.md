# BN-02 · Autres systèmes et SE/30

[English](../../en/notes/bn-02-other-systems-and-se30.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, 6.0.7 et 7.0.1, AppleShare présent. Statut : exécuté en émulation.

**Banc** (16 octobre 2026) :
- Images « System 6.0.7 HD » et « System 7.0.1 HD » du dépôt [Infinite Mac](https://github.com/mihaip/infinite-mac/tree/main/Images) (SHA-256 `4a0c33fc…` et `b0132804…`). Ce sont des volumes HFS nus, que [scripts/partition-image.py](../../../scripts/partition-image.py) enveloppe dans la carte de partitions et le driver de `boot608.hda`, car Snow exige un disque SCSI partitionné.
- SE/30 : ROM `97221136`, option `--model SE30` et ROM vidéo `se30-video.rom` (32 Ko, même dépôt), que Snow exige pour ce modèle.
- [scripts/snow-matrix.sh](../../../scripts/snow-matrix.sh) joue MambaTest sur Plus et SE/30 × 6.0.8, 6.0.7 et 7.0.1, AppleShare présent.
- Sous System 7, `snow-bench.sh` copie l'extension dans `System Folder:Extensions`.

**Constaté** :
- **36 contrôles sur 36 dans les six cases.**
- Sous 7.0.1, `ToExtFS` reste `$FFFFFFFF` même avec AppleShare dans Extensions ; l'image contient aussi le File System Manager et File Sharing.
- Le Finder de 7.0.1 affiche le volume avec l'icône du driver et ouvre sa fenêtre : « 2 items », « 8 MB in disk », « zero K available », cadenas. Sur Plus, l'extension QuickTime de cette image affiche d'abord une alerte (machine non prise en charge).
- Sur SE/30 sous 6.0.8, navigation Finder et Get Info identiques au Plus.
- Sur SE/30, un `Close` d'un fichier Mamba arrive par le code System 6 en RAM (`$143BE`).

**Défaut trouvé par la SE/30** : bus error, cadre d'exception de format B, PC dans `record()` de MambaTrace. Le journal copiait le nom pointé par `ioNamePtr`, que `FSClose` laisse non initialisé (`$6BC4007F`). Sur Plus, l'adresse se replie en 24 bits et la lecture passe ; sur SE/30, elle fait un bus error. Le journal ne lit plus `ioNamePtr` pour les appels par refnum, ni au-delà de `MemTop`.

**Défaut du banc** : snow-runner convertissait les millisecondes en cycles à 7,83 MHz. Sur SE/30 (15,67 MHz), clics, touches et captures arrivaient deux fois trop tôt et les appuis étaient trop brefs pour l'ADB. La conversion dépend désormais du modèle.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code BN-02 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
