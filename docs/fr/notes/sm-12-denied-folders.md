# SM-12 · Dossiers refusés par le serveur

[English](../../en/notes/sm-12-denied-folders.md)

Banc : SE/30 réelle sous System 6.0.7 en français, partage de fichiers de macOS ; Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, vrai Finder, Samba 4.19 témoin. Révision de base `554c122` plus ce changement. Statut : défaut constaté sur matériel ; correctif exécuté en émulation, pas encore sur matériel.

## Objet

Sur le partage « Mac Classic » du Mac de l'utilisateur, la plupart des dossiers s'ouvraient vides depuis la SE/30. Cette note en établit la cause, côté serveur, et décrit comment Mamba signale désormais un dossier que le serveur refuse de lister.

## Constat

| Dossier du partage | Droits Unix | Depuis la SE/30 |
| --- | --- | --- |
| `LOGS`, `src`, `Dossier vide` | `755` | contenu affiché |
| `Applications`, `Jeux`, `Systèmes`, `macpack`… | `700`, propriété de l'utilisateur du Mac | fenêtre vide |

Le dossier partagé porte une entrée d'ACL pour le compte `mamba` (« list, search, readattr, readextattr, readsecurity »), sans héritage. Le compte voit donc le nom des sous-dossiers, mais macOS refuse de les ouvrir : le CREATE du dossier reçoit `STATUS_ACCESS_DENIED`. Il en va de même pour les fichiers en `600`, que le compte ne peut pas lire.

## Défaut de Mamba

Le listage échoué n'était pas signalé : la valence du dossier valait 0, et le Finder affichait une fenêtre vide. Une trace du Finder du Plus, sous Snow, montre comment il ouvre un dossier :

| Appel | Réponse avant | Réponse après |
| --- | --- | --- |
| `GetCatInfo` d'index -1 (le dossier, par son dirID) | `noErr`, valence 0 | `afpAccessDenied` (-5000) |
| `GetCatInfo` d'index 1 (premier élément) | -5000, pris par le Finder pour la fin de la liste | non demandé |

Avec -5000 sur le dossier lui-même, le Finder affiche « The folder/disk "Prive" couldn't be opened (access privileges error). », comme pour un volume AppleShare. Deux autres réponses ont été essayées sans effet visible : l'octet `ioACUser` de `GetCatInfo`, et une réponse à `GetVolParms` annonçant le contrôle d'accès ; le Finder n'a pas demandé `GetVolParms` et n'a pas tenu compte de `ioACUser`. Elles n'ont pas été gardées.

## Réalisation

- [smb_listing.c](../../../src/extension/smb_volume/smb_listing.c) : un CREATE refusé (`STATUS_ACCESS_DENIED`, `EACCES` ou `EPERM`) rend `afpAccessDenied`.
- [smb_volume.c](../../../src/extension/smb_volume/smb_volume.c) : `GetCatInfo` d'index 0 ou négatif sur un tel dossier rend -5000 ; l'énumération de son contenu et `GetFileInfo` aussi.
- [smb_catalog.c](../../../src/extension/smb_volume/smb_catalog.c) : un chemin qui traverse un tel dossier rend -5000.
- Le dossier reste dans la liste de son parent, qui ne le liste pas.

Le Samba témoin contient désormais un dossier `Prive`, en `700` et propriété de root, que le compte de test ne peut pas lister ([Containerfile](../../../scripts/samba/Containerfile)).

## Essais

```bash
MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

```bash
MAMBA_FINDER=1 MAMBA_SECONDS=170 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 472,170,75000 --double-click 80,216,110000 --screenshot-at 150000
```

| Essai | Plus | SE/30 |
| --- | --- | --- |
| MambaTest : `Prive` et `Prive:Secret.txt` rendent -5000 | constaté | constaté |
| Banc réseau, diagnostic | 127 contrôles sur 127 | 127 contrôles sur 127 |
| Banc réseau, production | 70 contrôles sur 70 | 70 contrôles sur 70 |
| Vrai Finder : double-clic sur `Prive`, alerte d'accès | constaté | non essayé |

## Fichiers refusés

Sous System 7.6, sur matériel, la copie par le Finder de certains fichiers du même partage échoue avec l'alerte « Vous n'avez pas les autorisations nécessaires » (constat de l'utilisateur, 11 novembre 2026). Le texte de l'alerte est celui du Finder : Mamba ne rend que le code `afpAccessDenied` (-5000) à l'ouverture du fichier, que le serveur a refusée par `STATUS_ACCESS_DENIED` ([smb_files.c](../../../src/extension/smb_volume/smb_files.c)). La même copie a réussi sous System 7.5.3, en émulation, sur un fichier lisible du Samba témoin.

Relevé des droits Unix à la racine du dossier partagé, le 11 novembre 2026 :

| Droits | Éléments | Lisibles par le compte de partage |
| --- | --- | --- |
| `-rw-r--r--` | 76 fichiers | oui |
| `-rw-------` | 37 fichiers | non |
| `-rwx------` | 2 fichiers | non |
| `drwx------` | 13 dossiers | non |

Tous appartiennent à l'utilisateur du Mac. Les fichiers fermés sont anciens, téléchargés ou copiés à des dates diverses ; les fichiers ajoutés récemment sont en `644`, téléchargés ou non. Le masque de création de l'utilisateur est `022`. Ce qui a fermé les fichiers anciens n'est pas établi ; les dates et les métadonnées conservées ne permettent pas de remonter à la copie, à la décompression ou au téléchargement qui l'a fait.

## Côté serveur

Pour que le compte ouvre tout le partage de macOS, il faut lui donner la lecture sur les éléments contenus : dans le Finder de macOS, « Lire les informations » du dossier partagé, ajouter le compte en lecture seule, puis, dans le menu d'action, « Appliquer aux éléments inclus ». En ligne de commande, une entrée d'ACL héritée produit le même effet sans changer les droits Unix ni le propriétaire ; l'utilisateur l'a appliquée au partage le 11 novembre 2026 :

```bash
chmod -R +a "COMPTE allow list,search,read,readattr,readextattr,readsecurity,file_inherit,directory_inherit" "DOSSIER_PARTAGÉ"
```

`COMPTE` est le compte de partage, `DOSSIER_PARTAGÉ` le chemin du dossier partagé. Après elle, 967 des 968 éléments portent l'entrée ; le dernier est un lien symbolique. Monté depuis l'hôte par `mount_smbfs` avec ce compte, le partage laisse lire des fichiers auparavant refusés, en `600` et en `700`, et lister des dossiers en `700`. La copie depuis le Macintosh n'a pas été refaite.

## Limites

- Le correctif n'a pas été essayé sur matériel.
- La copie d'un fichier refusé n'a été observée que sous System 7.6 ; son ouverture et sa copie sous System 6 ne l'ont pas été.
- L'origine des droits `600` et `700` du partage n'est pas établie.
- Un dossier refusé est redemandé au serveur à chaque appel qui le désigne.

## Révisions

| Date | Révision |
| --- | --- |
| 20 octobre 2026 | Rédaction. |
| 21 octobre 2026 | Système de la SE/30 réelle corrigé : System 6.0.7 en français, et non 6.0.8. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
| 3 novembre 2026 | Noms de machine, de compte et de box Internet anonymisés. |
| 11 novembre 2026 | Fichiers refusés : copie sous System 7.6, relevé des droits du partage. |
