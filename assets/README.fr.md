# Assets de Mamba

[English](README.md)

## Icône du volume

L’icône adoptée pour le volume représente un serpent qui porte le plateau de fichiers, avec une sonnette compacte à gauche et une langue bifide tournée vers la droite. Elle conserve la silhouette de la référence Macintosh historique fournie pendant la conception. L’icône ne contient aucune lettre ni prolongement du câble à droite.

Le serpent est centré horizontalement dans le cadre 32 × 32, avec deux pixels de marge de chaque côté. Le plateau de fichiers garde sa position.

![Icône du volume Mamba](icon/mamba.svg)

## Icône de l’extension

L’icône adoptée pour l’extension représente deux Macintosh dans un cadre en pièce de puzzle. Le petit Macintosh de gauche repose directement sur la sonnette compacte, sans câble intermédiaire. Le serpent conserve son œil, son coude fermé et sa langue bifide.

![Icône de l’extension Mamba](icon/mamba-extension.svg)

## Sources de pixels et exports

Les matrices de pixels du [volume](icon/mamba-32.txt) et de l’[extension](icon/mamba-extension-32.txt) sont les seules sources à modifier : 32 lignes de 32 caractères, avec `#` pour le noir et `.` pour le blanc. Le [script de construction](icon/build.py) régénère les dix exports avec la bibliothèque standard de Python.

| Volume | Extension | Format |
| --- | --- | --- |
| [mamba.svg](icon/mamba.svg) | [mamba-extension.svg](icon/mamba-extension.svg) | SVG sur la grille native 32 × 32, affiché en 128 × 128 avec des contours nets |
| [mamba-32.png](icon/mamba-32.png) | [mamba-extension-32.png](icon/mamba-extension-32.png) | PNG natif 32 × 32, niveaux de gris sur 1 bit |
| [mamba-32.bmp](icon/mamba-32.bmp) | [mamba-extension-32.bmp](icon/mamba-extension-32.bmp) | BMP natif 32 × 32, 1 bit, palette noir et blanc |
| [mamba-32.bits](icon/mamba-32.bits) | [mamba-extension-32.bits](icon/mamba-extension-32.bits) | 128 octets, quatre octets par ligne, ligne supérieure en premier, bit de poids fort en premier, 1 = noir |
| [mamba-zoom.png](icon/mamba-zoom.png) | [mamba-extension-zoom.png](icon/mamba-extension-zoom.png) | PNG 512 × 512, 1 bit ; chaque pixel natif devient un bloc de 16 × 16 |

Les deux SVG utilisent une fine trame noire et blanche à 50 % pour retrouver le gris des références Macintosh. Leurs surfaces fermées gardent un intérieur blanc opaque et leurs contours noirs d’origine. Les exports bitmap conservent leur fond blanc.

Les bitmaps bruts ne contiennent que l’image. Ce ne sont pas des ressources `ICN#` avec masque.

## Reconstruction et contrôle

Lancer depuis la racine du dépôt ; Python 3 suffit, sans paquet à installer :

```bash
rtk proxy python3 -I assets/icon/build.py
rtk proxy python3 -I assets/icon/build.py --check
```

La première commande écrit les exports absents ou modifiés pour les deux icônes. La seconde ne modifie aucun fichier et rend un code de sortie 1 si un export manque ou diffère de sa source. Les chemins sont résolus depuis le script : les commandes fonctionnent donc aussi depuis un autre dossier avec le chemin absolu du script.

## Intégration et vérification

Seule l’icône du volume est raccordée aux ressources. À chaque construction, [scripts/make-icons.py](../scripts/make-icons.py) lit sa matrice et en tire, avec son masque, deux ressources. La première est l’icône que le driver `.Mamba` rend au Finder par `Control` 21 et 22. La seconde est l’`ICN#` 128 du bundle du fichier « Mamba », que montrent le Chooser et le Finder. Le masque est la silhouette de l’icône : tout pixel que les pixels blancs reliés au bord n’atteignent pas, de sorte que les surfaces blanches fermées restent opaques sur le bureau.

**Version en couleur.** [mamba-colour-32.txt](icon/mamba-colour-32.txt) est la source de la version en couleur, de 32 lignes de 32 caractères : `#` noir, `.` blanc, et une lettre par couleur, dont la table est dans `make-icons.py`. Chaque pixel blanc de `mamba-32.txt` y reste blanc ou prend une couleur, chaque pixel noir reste noir ou prend une couleur ; `make-icons.py` le vérifie. Il en tire l’`icl8` 128 et l’`icl4` 128 du bundle, que le Finder de System 7 montre à la place de l’`ICN#`, avec le masque de ce dernier. Les couleurs sont celles de la table par défaut de 8 bits ; en 16 couleurs, chacune prend l’entrée de même teinte de la table par défaut de 4 bits, choisie à la main. System 6 et l’icône que rend le driver restent en noir et blanc ; sous System 7, le volume SMB montre la version en couleur par la resource fork de son fichier « Icon\r », que `make-icons.py` génère avec les mêmes données en ID −16455. La version adoptée est la proposition « six couleurs » de [color-proposals](icon/color-proposals/comparison.png) : dossier lavande, documents blancs, serpent vert au ventre blanc, sonnette brune et tablette aux six couleurs.

Le Chooser n’a pas d’icône propre pour un fichier `RDEV` : il montre celle du bundle. Un `ICN#` -4096 ajouté au fichier, à côté du bundle, n’y change rien (essai du 21 octobre 2026, Chooser 3.6 sous System 6.0.8). L’icône de l’extension n’est donc raccordée à aucune ressource ; elle reste dans le dépôt.

Statut : exécuté en émulation le 21 octobre 2026 (Snow, Macintosh Plus, System 6.0.8, vrai Finder, profil de production). Les deux ressources de `Mamba.bin` correspondent pixel pour pixel à la matrice. L’icône s’affiche dans la liste du Chooser et sur le bureau pour le partage « temoin » monté, observée sélectionnée. Non essayé sur SE/30, sous 7.0.1 ni sur matériel.

Ces assets et leur script sont couverts par la [licence](../LICENSE) du dépôt.
