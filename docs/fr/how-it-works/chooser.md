# Chooser

[English](../../en/how-it-works/chooser.md)

Le Chooser est le desk accessory par lequel l'utilisateur d'un Macintosh choisit une imprimante ou un serveur AppleShare. Mamba y ajoute une entrée pour choisir un serveur SMB et monter un partage, sans MambaTest ni fichier de réglage. Cette page décrit le contrat d'une entrée du Chooser et la conception de celle de Mamba.

## Notions du Macintosh

**Fichier de device.** Chaque entrée du Chooser est un fichier de ressources dans le System Folder, ou dans le dossier Extensions sous System 7. Un fichier de type `RDEV` désigne un device autre qu'une imprimante. Le Chooser affiche l'icône de son bundle, titre la liste avec la ressource `STR ` -4091 et nomme ses boutons avec `STR ` -4093 et -4092 (Inside Macintosh IV-216, V-430).

**Device package.** Le code de l'entrée est la ressource `PACK` -4096. Un en-tête de 16 octets le précède : un branchement vers l'offset `$10`, le numéro du device, `'PACK'`, `$F000`, une version et des flags. Les flags déclarent les messages que le package accepte et les boutons qu'il emploie (IV-217).

**Messages.** Le Chooser appelle le package comme une fonction Pascal, avec un message : `fillList` pour remplir la liste du List Manager, `getSel` pour y marquer les choix courants, `select` et `deselect` quand l'utilisateur choisit une ligne, `button` pour un clic sur un bouton, `terminate` quand il quitte l'entrée ou ferme le Chooser (IV-217 à IV-219).

**Données.** Le package n'a pas de variables globales. Il range ses données dans des colonnes de la liste ou dans une ressource de son propre fichier, qui est le fichier de ressources courant pendant l'appel ; Inside Macintosh y recommande l'enregistrement des choix de l'utilisateur (IV-221).

## Conception de Mamba

L'entrée « Mamba » est construite dans [chooser.c](../../../src/chooser/chooser.c) et [mamba_chooser.r](../../../src/chooser/mamba_chooser.r) : un fichier `RDEV` de creator `Mmbc`, avec l'icône du volume Mamba, que le Chooser et le Finder montrent par son bundle ([source](../../../assets/icon/mamba-32.txt)) : le Chooser n'a pas d'icône propre pour un fichier `RDEV`. Son package est une ressource de code plate de Retro68 ; l'en-tête est placé dans la section `.rsrcheader`, que le script de liens de Retro68 met au début de la ressource, devant le trampoline d'entrée.

**Serveurs enregistrés.** La ressource `'MbSv'` -4080 du fichier de l'entrée garde, pour chaque serveur, l'adresse (suivie au besoin de `:port`), le partage et l'utilisateur, jamais le mot de passe. `fillList` les place dans la liste sous la forme `serveur/partage`. Une connexion réussie est enregistrée par `ChangedResource` et `WriteResource`.

**Dialogue.** « Connect » ouvre le dialogue de connexion sur le serveur choisi, « Other… » sur un serveur vide : serveur, utilisateur et mot de passe, sans champ de partage. Après un échec, le dialogue s'ouvre de nouveau avec le serveur et l'utilisateur, le mot de passe vide ([CH-05](../notes/ch-05-broadcast-discovery-and-dialog.md)). Un filtre de `ModalDialog` garde le mot de passe hors du champ de saisie, qui n'affiche que des puces. L'état du dialogue est atteint par le `refCon` de sa fenêtre, le package n'ayant pas de globales. « Forget », présent pour un serveur enregistré, le retire de `'MbSv'` et de la liste. Construit avec l'option `MAMBA_GUEST_LOGIN`, désactivée par défaut, le dialogue offre comme AppleShare le choix « Guest » ou « Registered User » : un invité n'a ni nom ni mot de passe ([CH-07](../notes/ch-07-guest-login.md)).

**Présentation des dialogues.** Comme ceux d'AppleShare, les dialogues de connexion et de choix du partage portent l'icône de Mamba en haut à gauche (en couleur sous System 7, par `PlotIconID` et la famille d'icônes du fichier ; l'`ICN#` sous System 6 ; le dialogue s'ouvre dans un graphics port couleur grâce à une `'dctb'` vide de son numéro ; couleur vue sur le LC émulé, [FN-07](../notes/fn-07-volume-colour-icon.md)) et la version (`'vers'` 1 du fichier, en Geneva 9) dans le coin inférieur droit . Le message d'erreur est lui aussi un dialogue (DLOG -4079), avec l'icône Stop du système et la version dans le coin inférieur gauche, son bouton occupant le coin droit : une alerte ne permettrait pas de dessiner la version dans une petite police. Une copie d'écran dit ainsi quelle version l'utilisateur emploie. Le Dialog Manager n'entoure le bouton par défaut que dans une alerte : dans ces trois dialogues, des user items dessinent le double cadre arrondi autour de « Connect » ou de « OK », que Return et Enter déclenchent (Inside Macintosh I-407).

**Découverte des serveurs.** Au message `fillList`, le package demande au driver une recherche (`Control` 132) : une question mDNS et une question NetBIOS à l'adresse de broadcast du sous-réseau, en deux tours ; les serveurs répondent en unicast ([CH-05](../notes/ch-05-broadcast-discovery-and-dialog.md)). Si MacTCP ne s'ouvre pas, une alerte le signale. Les serveurs trouvés qui ne sont pas enregistrés suivent les serveurs enregistrés dans la liste. Ils sont gardés dans un handle accroché au `refCon` de la liste, libéré au message `terminate`, et servent aussi à remplacer un nom `.local` tapé dans le dialogue par son adresse ([CH-04](../notes/ch-04-server-discovery.md)).

**Liste des partages.** Le « Connect » du dialogue demande au driver la liste des partages du serveur (`Control` 130), qui ouvre pour cela une session sur `IPC$` et la garde ouverte. Un second dialogue présente les partages, celui enregistré pour ce serveur sélectionné d'avance, même s'il n'y en a qu'un : il porte la case « Speed over safety (trusted network) », qui coupe la vérification des réponses pour ce montage seulement ([SM-13](../notes/sm-13-unchecked-replies.md)). Le partage choisi est connecté dans la même session, sans second login, par le `Control` 129. Sans choix, le `Control` 131 ferme la session ([CH-03](../notes/ch-03-shares-and-discovery.md)).

**Connexion.** Le package ouvre le driver `.Mamba` et lui passe la demande par son `Control` 129, qui connecte et monte le volume ([Driver `.Mamba`](driver.md)). Il efface ensuite sa copie du mot de passe. En cas d'échec, une alerte affiche le message, le code rendu et, s'il y en a une, la dernière erreur de MacTCP, que le driver publie dans ses statistiques ([CH-02](../notes/ch-02-chooser-connection.md)).

```mermaid
sequenceDiagram
    participant U as Utilisateur
    participant C as Chooser
    participant P as Package Mamba
    participant D as Driver .Mamba
    U->>C: clic sur Connect
    C->>P: message button
    P->>U: dialogue de connexion
    U->>P: serveur, utilisateur, mot de passe
    P->>D: Control 130 (liste des partages)
    D-->>P: partages, session gardée
    U->>P: partage choisi
    P->>D: Control 129 (MambaConnect)
    D-->>P: résultat, volume monté
    P->>P: serveur enregistré dans 'MbSv'
```

## Choix

**Une entrée `RDEV` plutôt qu'une application de connexion.** C'est le mécanisme qu'emploient AppleShare et les imprimantes, connu des utilisateurs, et le même fichier fonctionne sous System 6.0.8 et 7.0.1 ([CH-01](../notes/ch-01-chooser-device-package.md)). À réexaminer si le dialogue de connexion ou la durée de la connexion se révèlent incompatibles avec le contexte d'appel du Chooser.

**Client SMB hors du package.** Le package ne contient pas libsmb2 : il transmet la demande de connexion au driver `.Mamba`, dont le `Control` 129 connecte et monte le volume. Le code du Chooser reste petit et n'est chargé que pendant son usage.

**Mot de passe jamais enregistré.** Seuls le serveur, le partage et l'utilisateur sont gardés dans le fichier de l'entrée. Le mot de passe est demandé à chaque connexion et effacé après l'appel au driver. À réexaminer si un trousseau chiffré devenait disponible sur la cible.

## Limites

- Essayée en émulation : connexion sur Plus et SE/30 sous 6.0.8 ; sous 7.0.1, dialogue et alerte seulement. Sur matériel, connexion réussie sur une SE/30 sous 6.0.8, avant les corrections de [CH-05](../notes/ch-05-broadcast-discovery-and-dialog.md) ; sur un Plus, échec de l'ouverture de MacTCP (-108).
- La connexion est synchrone : le Chooser reste bloqué pendant environ 30 secondes sur un Plus.
- La recherche des serveurs bloque le Chooser pendant environ deux secondes ; la recherche par broadcast n'a pas encore été essayée sur matériel ([CH-05](../notes/ch-05-broadcast-discovery-and-dialog.md)).

## Notes

- [CH-01 · Entrée du Chooser : contrat et expérience minimale](../notes/ch-01-chooser-device-package.md)
- [CH-02 · Connexion depuis le Chooser](../notes/ch-02-chooser-connection.md)
- [CH-03 · Partages d'un serveur et découverte des serveurs](../notes/ch-03-shares-and-discovery.md)
- [CH-04 · Découverte des serveurs](../notes/ch-04-server-discovery.md)
- [CH-05 · Premier essai sur matériel, découverte par broadcast et dialogue simplifié](../notes/ch-05-broadcast-discovery-and-dialog.md)
- [CH-06 · Extension et entrée du Chooser dans un seul fichier](../notes/ch-06-single-file.md)
- [CH-07 · Connexion en invité](../notes/ch-07-guest-login.md)
