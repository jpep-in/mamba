# CH-01 · Entrée du Chooser : contrat et expérience minimale

[English](../../en/notes/ch-01-chooser-device-package.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8 (Chooser 3.6) et 7.0.1 (Chooser 7.1), vrai Finder. Révision de base `2db22e5` plus ce changement. Statut : exécuté en émulation.

## Objet

M7 doit permettre de monter un partage sans MambaTest ni fichier de réglage, avant les essais sur matériel. Cette note établit, d'après Inside Macintosh, comment une entrée du Chooser est construite et appelée, puis vérifie sous System 6.0.8 et 7.0.1 qu'une entrée « Mamba » construite avec Retro68 apparaît, remplit sa liste et reçoit les messages attendus.

## Ce que disent les sources

Inside Macintosh IV-216 à IV-222 et V-428 à V-430 ; constantes vérifiées dans `Devices.h` et `SysEqu.a` des sources de référence.

- **Fichier.** Une entrée du Chooser est un fichier de type `RDEV` dans le System Folder (dans le dossier Extensions sous System 7). Son icône vient de son bundle (`BNDL`, `FREF`, `ICN#`). Le Chooser lit le titre de la liste dans `STR ` -4091 et les titres des boutons dans `STR ` -4093 (gauche) et -4092 (droite).
- **Device package.** Le code est la ressource `PACK` -4096. Ses 16 premiers octets forment un en-tête : `BRA.S` vers l'offset `$10`, numéro du device, `'PACK'`, `$F000`, version, puis un mot long de flags. Les flags déclarent un device AppleTalk ou non, les boutons employés et les messages acceptés.
- **Appel.** Le Chooser appelle le package comme la fonction Pascal `Device(message, caller: INTEGER; objName, zoneName: StringPtr; p1, p2: LONGINT): OSErr`. Messages : `newSel` (12), `fillList` (13), `getSel` (14), `select` (15), `deselect` (16), `terminate` (17), `button` (19). Le package ignore les autres messages de 0 à 127 et rend `noErr`.
- **Liste.** `p1` est le handle de la liste du List Manager, que le package remplit à `fillList` (colonne 0, noms sans octet de longueur). `select` et `deselect` ne doivent pas appeler le List Manager.
- **Données.** Le package n'a pas de données propres. Il peut ranger les siennes dans des colonnes de la liste, à partir de la colonne 1, ou dans une ressource de son fichier, qui est le fichier de ressources courant pendant l'appel. Inside Macintosh recommande d'y enregistrer les choix de l'utilisateur, avec des numéros de ressource de -4080 à -4065 pour un type standard. Le Chooser appelle `UpdateResFile` sur ce fichier quand il est désactivé.

## Construction avec Retro68

[chooser.c](../../../src/chooser/chooser.c) et [mamba_chooser.r](../../../src/chooser/mamba_chooser.r) donnent `build/retro68/MambaChooser.bin`, fichier `RDEV`/`Mmbc`.

- Le package est une ressource de code plate (`--mac-flat`). Le script de liens de Retro68 place la section `.rsrcheader` au début de la ressource, avant son trampoline d'entrée : l'en-tête de 16 octets y est déclaré comme une structure constante, et le `BRA.S` saute sur le trampoline, à l'offset `$10`.
- Retro68 donne à une fonction `pascal` un symbole en majuscules : l'entrée est `-eMAMBA_CHOOSER`.
- Le List Manager n'est déclaré que dans `Multiverse.h` ; le package l'inclut directement.
- L'expérience accepte `fillList`, `getSel`, `select`, `deselect` et `terminate`, et un bouton gauche « Connect ». Elle place une ligne fixe, « Mamba experiment », dans la liste, et ajoute le numéro de chaque message reçu à la ressource `'MbLg'` -4080 de son fichier.

## Méthode

L'entrée est copiée dans le System Folder par `MAMBA_EXTENSIONS`. Le Chooser est ouvert depuis le menu Pomme, puis l'entrée Mamba, sa ligne et le bouton sont cliqués ; le Chooser est fermé par sa case de fermeture :

```bash
MAMBA_EXTENSIONS=build/retro68/MambaChooser.bin MAMBA_SECONDS=60 scripts/snow-bench.sh --finder --drag 20,9,40,123,26000 --click 98,250,38000 --click 300,86,44000 --screenshot-at 47000 --click 295,178,48000 --click 66,47,53000
```

La ressource `'MbLg'` est relue dans une copie du disque de l'essai : `hcopy -m ":System Folder:MambaChooser"`, puis lecture de la resource fork. Sous 7.0.1, la commande ajoute `MAMBA_SYSTEM=build/snow/systemes/system7.0.1.hda`, un clic sur l'alerte de QuickTime affichée au démarrage du Plus, et des instants plus tardifs : le Chooser met environ 50 secondes à afficher ses icônes.

## Résultats

| Machine, système | Entrée dans le Chooser | Liste et bouton | Messages reçus |
| --- | --- | --- | --- |
| Plus, 6.0.8 | « MambaChoo… » avec l'icône de Mamba | « Select an SMB server: », « Mamba experiment », « Connect » grisé, puis actif après la sélection | `fillList`, `getSel`, `select`, `button`, `terminate` |
| SE/30, 6.0.8 | idem | idem | 5 messages, dans le même ordre (relu : 5 octets) |
| Plus, 7.0.1 | « MambaChooser », trouvé dans le dossier Extensions | idem | non relu |

L'ordre des messages correspond à la description d'Inside Macintosh : `fillList` à la sélection de l'icône, `getSel` pour marquer la sélection, `select` au clic sur la ligne, `button` au clic sur « Connect », `terminate` à la fermeture.

## Conséquences pour la suite

- Une entrée `RDEV` convient sous System 6 et 7 sans code propre à chaque version. Elle est retenue pour M7.
- Les serveurs enregistrés seront rangés dans une ressource du fichier de l'entrée, sans mot de passe. La liste du Chooser les présentera.
- Le bouton « Connect » ouvrira un dialogue (partage, utilisateur, mot de passe), puis transmettra la demande au driver `.Mamba` par son `Control` 129. Le mot de passe ne sera jamais écrit sur disque.
- Points encore à vérifier : le Dialog Manager appelé depuis le package, la durée de la connexion (environ 30 secondes sur le Plus) pendant laquelle le Chooser est bloqué, et le comportement sous 6.0.7.

## Révisions

| Date | Révision |
| --- | --- |
| 19 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
