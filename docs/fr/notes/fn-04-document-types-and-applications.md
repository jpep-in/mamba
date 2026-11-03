# FN-04 · Types de documents et application lancée depuis le partage

[English](../../en/notes/fn-04-document-types-and-applications.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, vrai Finder, Samba 4.19 témoin (partage `temoin`), profil de diagnostic. Révision de base `dd58255` plus ce changement. Statut : exécuté en émulation.

## Objet

Jusqu'ici, un seul document du partage, un fichier texte reconnu par son extension, avait été ouvert depuis le Finder, et seulement sur un Plus ([SM-03](sm-03-smb-volume.md)). Cette note vérifie, sur Plus et SE/30 :

- un document texte dont le type et le creator viennent du serveur (flux `AFP_AfpInfo`) ;
- un document d'un autre type, ouvert par une autre application ;
- une application lancée depuis le partage, c'est-à-dire dont le code est chargé par le Segment Loader depuis la resource fork servie par Mamba ;
- un document ouvert par le dialogue d'ouverture de cette application (Standard File).

## Applications et documents

Les applications viennent de l'image MacPack de l'utilisateur (`MacPack-20240825-RC1/boot.dsk`), extraites au format MacBinary dans `build/snow/applications/`, hors Git :

| Application | Origine dans l'image | Types déclarés (`FREF`) |
| --- | --- | --- |
| TeachText 1.2 | `:Utilities:Text/PDF:TeachText:` | `APPL`, `TEXT`, `ttro` |
| MacPaint 1.5 | `:Applications:Graphics:MacPaint:` | `APPL`, `PNTG` |

TeachText 1.2 ne déclare pas le type `PICT`. Un premier essai avec un document `PICT`/`ttxt` sur le partage s'est terminé par l'alerte « TeachText cannot display this kind of document. » ; le document graphique retenu est donc un document MacPaint.

Le partage `temoin` reçoit deux fichiers de plus :

- **`Dessin`**, document MacPaint écrit par [entrypoint.sh](../../../scripts/samba/entrypoint.sh) : en-tête de 512 octets nuls, puis 720 lignes de 72 octets compressées une à une par PackBits, blanches sauf un rectangle noir de 64 points sur les lignes 100 à 199 (2 352 octets). Son Finder Info `PNTG`/`MPNT` est dans le flux `AFP_AfpInfo`.
- **`TeachText 1.2`**, copié au démarrage du Samba témoin par [share-application.py](../../../scripts/samba/share-application.py) lorsque `build/snow/applications/TeachText-1.2.bin` existe : data fork vide, Finder Info `APPL`/`ttxt` dans `AFP_AfpInfo` (bit `fInited` effacé), resource fork de 19 052 octets dans `AFP_Resource`. L'application ne fait partie ni du dépôt ni de l'image du conteneur.

La racine du partage compte alors dix éléments visibles, dans cet ordre de listage : `Archive.sit`, `Avec-ressources`, `Dossier-200`, `Dossier-400`, `Lisez-moi.txt`, `Noms`, `PHOTO.JPG`, `temoin-64k.txt`, `Dessin`, `TeachText 1.2`.

## Méthode

```bash
scripts/samba.sh start
```

**Essai A**, TeachText et MacPaint sur le disque de démarrage. Le Finder ouvre `Avec-ressources` (`TEXT`/`ttxt` venu du serveur), puis `Dessin`. Après ⌘Q dans TeachText, la fenêtre du volume est rouverte :

```bash
MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin,build/snow/applications/MacPaint-1.5.bin MAMBA_FINDER=1 MAMBA_SECONDS=300 scripts/network-bench.sh --double-click 472,52,26000 --double-click 236,105,32000 --double-click 472,170,75000 --screenshot-at 105000 --double-click 148,105,110000 --click 113,167,150000 --click 149,219,170000 --screenshot-at 185000 --keys "190000,{cmd-Q}" --double-click 472,170,205000 --screenshot-at 220000 --double-click 208,165,225000 --click 113,167,265000 --screenshot-at 295000
```

**Essai B**, aucune application sur le disque de démarrage. Le Finder lance `TeachText 1.2` depuis le partage ; ⌘W ferme la fenêtre vide, ⌘O ouvre le dialogue, et `Lisez-moi.txt` y est ouvert :

```bash
MAMBA_FINDER=1 MAMBA_SECONDS=215 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --screenshot-at 105000 --double-click 272,165,110000 --screenshot-at 145000 --keys "150000,{cmd-W}" --keys "155000,{cmd-O}" --screenshot-at 172000 --double-click 162,195,175000 --click 149,219,195000 --screenshot-at 210000
```

Chaque essai est lancé une fois avec `MAMBA_MACHINE=Plus` et une fois avec `MAMBA_MACHINE=SE30`. Le relevé des requêtes reçues par le hook ajoute `--dump-deref 3F2,-4,FD0` et se lit par `scripts/trace-log.py`.

Coordonnées, dans l'écran de 512 × 342 points des deux machines :

| Cible | Essai A | Essai B |
| --- | --- | --- |
| MambaTest dans la fenêtre du disque de démarrage | 236,105 | 112,105 |
| Icône du volume « temoin » sur le bureau | 472,170 | 472,170 |
| `Avec-ressources` ; `Lisez-moi.txt` | 148,105 ; 354,105 | — |
| `Dessin` ; `TeachText 1.2` | 208,165 ; — | — ; 272,165 |
| Bouton OK de l'alerte du Finder ; de TeachText | 113,167 ; 149,219 | — ; 149,219 |
| `Lisez-moi.txt` dans le dialogue d'ouverture | — | 162,195 |

## Résultats

Les deux essais terminent avec le code de sortie 0 sur les deux machines ; les captures sont identiques du Plus à la SE/30.

| Étape | Plus | SE/30 |
| --- | --- | --- |
| Fenêtre du volume : 10 éléments ; icône de document TeachText pour les fichiers `TEXT`, icône de document MacPaint pour `Dessin`, icône d'application générique pour `TeachText 1.2` | constaté | constaté |
| A : `Avec-ressources` ouvert par TeachText, « Fichier avec ressources. » | constaté | constaté |
| A : `Dessin` ouvert par MacPaint 1.5, rectangle noir à sa place | constaté | constaté |
| B : TeachText lancé depuis le partage, fenêtre « Untitled » | constaté | constaté |
| B : dialogue d'ouverture sur « temoin », qui ne liste que les dossiers et les fichiers `TEXT` (`Avec-ressources`, `Lisez-moi.txt`, `temoin-64k.txt`) | constaté | constaté |
| B : `Lisez-moi.txt` ouvert depuis le dialogue, « Fichier temoin Mamba. » | constaté | constaté |

Observations :

- **Alertes de verrouillage.** À chaque ouverture depuis le Finder, celui-ci prévient d'abord que le document est verrouillé. TeachText affiche ensuite sa propre alerte ; MacPaint n'en affiche pas.
- **Fenêtre du volume non rouverte.** Après ⌘Q dans TeachText, le Finder revient sans rouvrir la fenêtre du volume : l'état des fenêtres ne peut pas être enregistré sur un volume verrouillé. Un nouveau double-clic sur l'icône la rouvre.
- **Menus de TeachText 1.2.** « New » et « Open… » restent grisés tant qu'une fenêtre est ouverte : l'application ne gère qu'un document à la fois.
- **`HSetVol` refusé.** Au lancement de TeachText depuis le partage, le journal de MambaTrace montre un `HSetVol` sur le volume (`$A215`) auquel Mamba répond `paramErr` (-50). Dans les sources (`TFSVOL.a`, `SetDir`), la variante HFS de `SetVol` passe par `FndFilName`, qui renvoie la requête à l'external file system d'un volume étranger. Ni le volume SMB ni le volume en mémoire ne servent cet appel. Le lancement aboutit malgré ce refus, et le dialogue d'ouverture s'ouvre sur le bon volume. Les deux volumes servent désormais cet appel, et l'essai B refait le montre accepté ([FS-08](fs-08-hsetvol-default-directory.md)).

## Essais de non-régression

La racine du partage ayant changé, le banc réseau a été relancé :

| Essai | Résultat |
| --- | --- |
| Profil de diagnostic, SE/30 | 111 contrôles sur 111, code de sortie 0 |
| Profil de diagnostic, Plus | 1er passage : 2 échecs, le client résident n'a pas obtenu de connexion (`err=-36`, `result=-111`) ; 2e et 3e passages : 111 contrôles sur 111, code de sortie 0 |
| Profil de production, Plus | 58 contrôles sur 58, code de sortie 0 |

Le refus de connexion du premier passage sur le Plus venait du NAT de Snow, qui ignorait l'ouverture TCP d'un port local réutilisé par MacTCP ([SM-10](sm-10-intermittent-connection-refusal.md)).

## Limites

- Exécuté en émulation seulement ; les durées ne valent pas mesure.
- Deux applications tierces seulement, et des documents à la racine du partage ; un document ouvert depuis un sous-dossier reste à essayer.
- `HSetVol` n'était pas servi lors de cet essai ; il l'est depuis [FS-08](fs-08-hsetvol-default-directory.md). Depuis [FN-05](fn-05-list-view-by-name.md), la fenêtre du volume s'ouvre en liste : les coordonnées de l'essai B ne valent plus que pour la vue par icônes.
- L'application du partage montre une icône générique : le Desktop synthétisé ne contient pas ses `BNDL`, `FREF` et icônes.

## Révisions

| Date | Révision |
| --- | --- |
| 18 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Origine du refus de connexion sur le Plus, d'après SM-10. |
| 19 octobre 2026 | `HSetVol` servi : renvoi vers FS-08, qui refait l'essai B. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
