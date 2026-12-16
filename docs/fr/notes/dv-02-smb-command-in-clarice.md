# DV-02 · Commande `smb` dans Clarice, version par `Status` 130

[English](../../en/notes/dv-02-smb-command-in-clarice.md)

Banc : Snow 85608d8 (snow-runner), Macintosh Plus, 4 Mo, System 6.0.8 sur l'image de 20 Mo du banc (`system608-20m-mamba.img`), sans pile réseau ; Clarice 0.9.1 (build 2026112112) ; Mamba en profil de production (`Mamba.bin`). Révision `033b39d` plus le message sans Mamba : les binaires de l'extension ont été construits depuis l'arbre de travail juste avant ce commit, d'où la version `0.7.1d14 (73c1977-dirty)` inscrite dans la `'vers'`. Statut : exécuté en émulation.

## Objet

Vérifier que la commande `smb` de la page [Commande `smb` pour Clarice](../how-it-works/clarice.md), construite comme module CLX, s'installe et s'exécute dans Clarice, qu'elle atteint le driver `.Mamba`, et que le nouveau code `Status` 130 (`kMambaCsVersion`) rend la version copiée au démarrage depuis la ressource `'vers'` 1. Le cas sans Mamba est vérifié aussi.

## Méthode

L'installeur officiel `Clarice-2112-Installer.bin` (SHA-256 `b18b76e7…d384`, conforme à `SHA256SUMS.txt` de la release v0.9.1), `Mamba.bin` et `smb.clx` sont copiés par hfsutils sur une copie de l'image : l'installeur, décodé, et `smb.clx`, en data fork seule, à la racine ; `Mamba` dans le System Folder. Sous snow-runner, avec le vrai Finder, un double-clic ouvre le disque, un autre lance « Install Clarice », un clic choisit « Install/Upgrade » avec les emplacements par défaut ; l'installation se termine et ouvre Clarice. L'image obtenue sert de départ aux essais suivants.

Chaque essai double-clique Clarice, puis tape les commandes avec `--keys`, sorties et statuts redirigés dans `/home` :

```sh
build/snow-runner/release/snow-runner --rom "$ROM" --hdd "0=step1.img" --work-dir run7 \
  --datetime "2026-12-16 12:00:00" --seconds 120 --cycles 1150000000 \
  --double-click 472,52,26000 --double-click 109,105,33000 \
  --keys '55000,clarice install /mnt/Sys*/smb.clx smb > i.txt 2>&1; echo $? >> i.txt{return}' \
  --keys '75000,smb > o1.txt; echo $? >> o1.txt{return}' \
  --keys '85000,smb --help > o2.txt; echo $? >> o2.txt{return}' \
  --keys '95000,smb status > o3.txt; echo $? >> o3.txt{return}' \
  --keys '105000,smb bogus > o4.txt 2>&1; echo $? >> o4.txt{return}' \
  --keys '112000,smb status{return}' --screenshot-at 124000 \
  --keys '126000,exit{return}'
```

Les fichiers sont ensuite lus sur la copie de travail par `hcopy -t`. Le dernier `exit` est nécessaire : sans lui, l'émulation s'arrête avant que le File Manager ait écrit le catalogue, et les fichiers de sortie manquent sur l'image ; seul `bin:smb`, pour lequel `clarice install` appelle `FlushVol`, y figurait au premier passage. En quittant, Clarice ferme son historique et appelle `FlushVol` sur le volume par défaut.

## Résultats

| Commande | Avec Mamba | Sans Mamba (fichier retiré du System Folder) |
| --- | --- | --- |
| `clarice install …/smb.clx smb` | `appinstall: complete`, statut 0 ; `bin:smb` de type `CLX1`, creator `CLRC`, 3 460 octets en data fork (3 040 au premier passage, avant le message sans Mamba) | idem |
| `smb` | `Mamba 0.7.1d14 (73c1977-dirty) is installed.` puis la page de manuel, statut 0 | `Mamba is not installed (.Mamba: -43).`, puis la présentation de Mamba et le lien `https://github.com/jpep-in/mamba/releases`, statut 1 (voir ci-dessous) |
| `smb --help` | page de manuel seule, statut 0 | non essayé |
| `smb status` | voir ci-dessous, statut 0 | `Mamba is not installed (.Mamba: -43).`, statut 1 |
| `smb bogus` | `Usage: smb [status \| --help]`, statut 2 ; le code l'écrit sur la sortie d'erreur, réunie ici à la sortie standard | non essayé |

Sortie de `smb status` avec Mamba, sans partage monté :

```
Mamba 0.7.1d14 (73c1977-dirty) is installed.
driver: .Mamba, refnum -13
volume: none mounted
session: none
requests: 0 File Manager, 0 SMB
received: 0 bytes, 0 from read-ahead
block: 0 of 114684 bytes at peak
```

Sortie de `smb` sans Mamba :

```
Mamba is not installed (.Mamba: -43).

Mamba is a System extension that mounts a shared
folder of an SMB server (macOS, Windows or Samba) as a volume
in the Finder. It requires MacTCP, or Open Transport starting
with System 7.5. smb needs it to work.

Download the Mamba floppy disk from a modern computer:
    https://github.com/jpep-in/mamba/releases
Drag the Mamba file onto the System Folder, or run the
Installer, then restart.
```

## Enseignements

- La chaîne de construction suffit : un module compilé par la toolchain Retro68 locale et emballé par le packer de Clarice passe `clarice install` et se charge sans erreur dans le Core de la 0.9.1.
- La copie de la `'vers'` au démarrage et le `Status` 130 fonctionnent : la version affichée est celle du fichier installé, hash et marque `-dirty` compris.
- Sans l'extension, `OpenDriver(".Mamba")` rend `fnfErr` (-43) sous System 6.0.8.
- La référence du driver, -13, est celle que [DV-01](dv-01-volume-icon-and-driver.md) relevait déjà sur le banc.

## Limites

- Non exécuté : `smb` face à un Mamba antérieur au code 130 (réponse `statusErr` attendue), `smb status` avec un partage SMB monté, SE/30, System 6.0.7 et 7.0.1, matériel réel.
- L'installation de Clarice s'est faite sans MultiFinder, sous le Finder seul.

## Révisions

| Date | Révision |
| --- | --- |
| 16 décembre 2026 | Rédaction. |
| 16 décembre 2026 | Sans Mamba, `smb` présente Mamba et donne le lien de téléchargement au lieu de la page de manuel ; les deux cas refaits avec ce module. |
