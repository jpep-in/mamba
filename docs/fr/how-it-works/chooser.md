# Chooser

[English](../../en/how-it-works/chooser.md)

Le Chooser est le desk accessory par lequel l'utilisateur d'un Macintosh choisit une imprimante ou un serveur AppleShare. Mamba y ajoute une entrée pour choisir un serveur SMB et monter un partage, sans MambaTest ni fichier de réglage. Cette page décrit le contrat d'une entrée du Chooser et l'état de celle de Mamba, au stade de l'expérience.

## Notions du Macintosh

**Fichier de device.** Chaque entrée du Chooser est un fichier de ressources dans le System Folder, ou dans le dossier Extensions sous System 7. Un fichier de type `RDEV` désigne un device autre qu'une imprimante. Le Chooser affiche l'icône de son bundle, titre la liste avec la ressource `STR ` -4091 et nomme ses boutons avec `STR ` -4093 et -4092 (Inside Macintosh IV-216, V-430).

**Device package.** Le code de l'entrée est la ressource `PACK` -4096. Un en-tête de 16 octets le précède : un branchement vers l'offset `$10`, le numéro du device, `'PACK'`, `$F000`, une version et des flags. Les flags déclarent les messages que le package accepte et les boutons qu'il emploie (IV-217).

**Messages.** Le Chooser appelle le package comme une fonction Pascal, avec un message : `fillList` pour remplir la liste du List Manager, `getSel` pour y marquer les choix courants, `select` et `deselect` quand l'utilisateur choisit une ligne, `button` pour un clic sur un bouton, `terminate` quand il quitte l'entrée ou ferme le Chooser (IV-217 à IV-219).

**Données.** Le package n'a pas de variables globales. Il range ses données dans des colonnes de la liste ou dans une ressource de son propre fichier, qui est le fichier de ressources courant pendant l'appel ; Inside Macintosh y recommande l'enregistrement des choix de l'utilisateur (IV-221).

## Conception de Mamba

L'entrée « Mamba » est construite dans [chooser.c](../../../src/chooser/chooser.c) et [mamba_chooser.r](../../../src/chooser/mamba_chooser.r) : un fichier `RDEV` de creator `Mmbc`, avec l'icône du volume Mamba. Son package est une ressource de code plate de Retro68 ; l'en-tête est placé dans la section `.rsrcheader`, que le script de liens de Retro68 met au début de la ressource, devant le trampoline d'entrée.

Au stade actuel, le package place une ligne fixe dans la liste et active un bouton « Connect », sans effet autre qu'un bip. Il enregistre chaque message reçu dans la ressource `'MbLg'` -4080 de son fichier, pour vérifier l'enchaînement des appels après un essai.

## Choix

**Une entrée `RDEV` plutôt qu'une application de connexion.** C'est le mécanisme qu'emploient AppleShare et les imprimantes, connu des utilisateurs, et le même fichier fonctionne sous System 6.0.8 et 7.0.1 ([CH-01](../notes/ch-01-chooser-device-package.md)). À réexaminer si le dialogue de connexion ou la durée de la connexion se révèlent incompatibles avec le contexte d'appel du Chooser.

**Client SMB hors du package.** Le package ne contient pas libsmb2 : il transmettra la demande de connexion au driver `.Mamba`, dont le `Control` 129 connecte et monte déjà le volume. Le code du Chooser reste petit et n'est chargé que pendant son usage.

## Limites

- L'entrée n'est qu'une expérience : ni serveurs enregistrés, ni dialogue de connexion, ni appel au driver.
- Essayée en émulation sur Plus et SE/30 sous 6.0.8 et sur Plus sous 7.0.1 ; pas encore sous 6.0.7 ni sur matériel.
- La connexion dure environ 30 secondes sur un Plus ; le Chooser restera bloqué pendant ce temps tant qu'elle sera synchrone.

## Notes

- [CH-01 · Entrée du Chooser : contrat et expérience minimale](../notes/ch-01-chooser-device-package.md)
