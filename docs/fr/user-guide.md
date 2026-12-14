# Guide d'utilisation

[English](../en/user-guide.md)

Ce guide décrit l'installation de Mamba sur un Macintosh classique, la connexion à un partage et l'utilisation du volume dans le Finder. Mamba est en développement : le volume est en lecture seule. Le guide décrit l'état actuel, sans anticiper les fonctions à venir ; celles-ci sont suivies dans la [roadmap](roadmap.md).

> La plupart des essais ont été menés en émulation, sous Snow. Les premiers essais sur un Macintosh réel, un Plus sous System 6.0.8 et une SE/30 sous System 6.0.7, avec un BlueSCSI en DaynaPORT Wi-Fi, sont décrits dans [CH-05](notes/ch-05-broadcast-discovery-and-dialog.md) : sur la SE/30, la recherche des serveurs, la connexion, le montage et la copie d'un gros fichier ont abouti.

## Configuration requise

| Élément | Configuration essayée |
| --- | --- |
| Macintosh | Macintosh Plus ou SE/30, 4 Mo de mémoire |
| Système | System 6.0.8 ; System 6.0.7 sur la SE/30 réelle ; System 7.0.1 et 7.5.3 sur la SE/30 ([NT-03](notes/nt-03-system-7-network.md)) |
| Réseau | MacTCP 2.0.6 (6.0.8 et 7.0.1) ou Open Transport (7.5.3), carte Ethernet SCSI DaynaPORT avec le driver SCSI/Link 1.2.2, AppleTalk sur EtherTalk : émulée par Snow et, sur matériel, par un BlueSCSI v2 en Wi-Fi. Cartes Ethernet natives non essayées |
| Serveur | Samba 4.19 : avec le module `vfs_fruit`, avec des flux nommés seuls, ou sans flux nommés (fichiers AppleDouble `._nom`) ; partage de fichiers de macOS, avec un compte coché dans « Options… », « Partage de fichiers Windows » ; dialecte SMB 2.1, authentification NTLMv2, signature acceptée |

MacTCP, ou le tableau de bord TCP/IP d'Open Transport, doit être configuré : adresse IP, masque et passerelle. Le serveur est désigné par son adresse IPv4 ou son nom `.local` ; Mamba ne résout pas les noms DNS classiques.

L'extension réserve au démarrage une part de la mémoire, prise sur celle des applications ; la page [Mémoire](how-it-works/memory.md) en donne la mesure sur un Plus de 4 Mo.

## Installation

Mamba se distribue de deux façons, produites par la construction ([construction](contributing/build.md)) et publiées sur la page [Releases](https://github.com/jpep-in/mamba/releases) du dépôt :

- **l'installeur complet**, le disque « Mamba Installer » pour un BlueSCSI : la façon la plus simple, qui pose aussi ce qu'il faut au réseau. Il contient les deux Network Software Installer d'Apple, tels quels, chacun dans son dossier : « NSI 1.4.5 for System 6 » et « NSI 1.5.1 for System 7 » ;
- **la disquette de 800 Ko `Mamba.dsk`**, qui contient le seul fichier « Mamba », réunissant l'extension et son entrée dans le Chooser ([CH-06](notes/ch-06-single-file.md)), et un document « Lisez-moi » qui reprend cette installation. Elle convient à un Macintosh dont le réseau fonctionne déjà.

### Avec l'installeur complet

1. Lancer Installer à la racine du disque « Mamba Installer », puis cliquer sur « Continue » sur l'écran d'accueil.

   ![Écran d'accueil de l'installeur : les deux installations, puis ce qu'il faut sous System 6 et sous System 7](../images/installer-splash.png)

2. L'installation standard propose l'ensemble « Mamba for BlueSCSI Wi-Fi » : Mamba, MacTCP, EtherTalk Phase 2, l'Ethernet Driver Shell, le driver DaynaPORT SCSI/Link et le desk accessory Wi-Fi DA. Choisir le disque par « Switch Disk », puis cliquer sur « Install ».

   ![Installation standard sur un disque muni d'Open Transport : MacTCP, EtherTalk et le shell ne sont pas posés](../images/installer-easy-install.png)

3. Redémarrer, puis régler MacTCP ([Réglage de MacTCP](#réglage-de-mactcp)).

Un élément n'est installé que s'il manque ou s'il est plus ancien ; avec Open Transport, MacTCP, EtherTalk et le shell ne sont pas posés. L'installation personnalisée propose « Mamba for other Ethernet cards » (Mamba, MacTCP et EtherTalk), pour une carte Ethernet dont le driver est déjà installé, ou chaque élément seul.

**Sous System 6, sans AppleTalk 58**, l'installeur affiche un message et grise « Install ». Ouvrir alors le dossier « NSI 1.4.5 for System 6 », lancer son Installer, cliquer sur « OK », choisir le disque par « Switch Disk », cliquer sur « Install » et redémarrer ; lancer ensuite à nouveau l'installeur de Mamba.

**Sous System 7.0 à 7.5.2, sans Open Transport**, l'Installer du dossier « NSI 1.5.1 for System 7 » met AppleTalk à jour en 58.1.5 : c'est conseillé, pas requis, avant ou après Mamba. Tout System 7 contient déjà un AppleTalk qui convient ([NT-07](notes/nt-07-appletalk-and-mactcp-versions.md)).

### Depuis la disquette

1. Sous System 6, glisser Mamba dans le System Folder. Sous System 7, le glisser sur l'icône du System Folder : le Finder propose de le ranger dans le dossier Extensions, cliquer sur « OK ».
2. Redémarrer.

L'installeur complet n'a été essayé qu'en émulation ([NT-06](notes/nt-06-installing-the-network-stack.md)).

L'extension ne montre rien au démarrage : aucun volume n'apparaît avant la connexion. Le profil de diagnostic, `MambaTrace.bin`, monte en plus un volume « Mamba » en mémoire ; il est destiné aux essais.

Pour désinstaller Mamba, retirer le fichier Mamba du System Folder, ou du dossier Extensions sous System 7, et redémarrer. La version installée s'affiche dans « Get Info » du Finder, et dans le coin inférieur droit des dialogues de Mamba.

## Préparer le réseau

Mamba n'emploie que MacTCP, ou Open Transport sous System 7.5.3, qui doit déjà fonctionner avec une interface Ethernet. Toute interface dont le driver est connu de MacTCP convient en principe : carte native (NuBus, PDS de la SE/30), carte Ethernet SCSI, ou carte SCSI émulée par un BlueSCSI. Seule la carte DaynaPORT SCSI a été essayée, émulée par Snow et, sur matériel, par un BlueSCSI v2 en Wi-Fi ; aucune carte native ne l'a été.

### Carte Ethernet native

Installer le driver fourni par le fabricant de la carte, selon sa documentation, puis régler MacTCP ([Réglage de MacTCP](#réglage-de-mactcp)). Rien n'est propre à Mamba.

### Carte DaynaPORT SCSI, réelle ou émulée

L'installeur complet de Mamba ([Installation](#installation)) pose le driver DaynaPORT, le shell Ethernet d'Apple, EtherTalk Phase 2 et MacTCP. Sous System 6, MacTCP n'atteint l'Ethernet qu'avec AppleTalk 58 et EtherTalk Phase 2 ([NT-04](notes/nt-04-mactcp-ethernet-on-system-6.md)) : AppleTalk 58 s'installe d'abord, avec Network Software Installer 1.4.5, fourni sur le disque de l'installeur de Mamba.

L'Installer de l'archive « DaynaPORT 7.5.3 » de Dayna convient aussi. Il cherche ses fichiers sur un volume nommé exactement « DaynaPORT Installer » : copier le contenu du dossier à la racine d'un disque ou d'une disquette de ce nom, lancer l'Installer, choisir « Customize » puis « DaynaPORT SCSI/Link ».

### BlueSCSI v2 en Wi-Fi

Un BlueSCSI v2 à Pico W présente une carte DaynaPORT SCSI reliée en Wi-Fi ([documentation de BlueSCSI](https://bluescsi.com/docs/WiFi-DaynaPORT)). Il demande, en plus du driver DaynaPORT ci-dessus :

- à la racine de sa carte SD, un fichier vide `NE4.hda`, qui crée la carte réseau à l'ID SCSI 4, lequel doit être libre ;
- dans `bluescsi.ini`, section `[SCSI]`, le réseau Wi-Fi : `WiFiSSID=` et `WiFiPassword=`. Le Pico W ne connaît que la bande de 2,4 GHz. Le réseau peut aussi se choisir dans le desk accessory Wi-Fi DA, mais la connexion s'est montrée moins régulière ainsi qu'avec le fichier `bluescsi.ini`.

### Réglage de MacTCP

MacTCP se place à la racine du System Folder sous System 6, dans Control Panels sous System 7. Dans son tableau de bord, sélectionner l'icône de l'interface Ethernet, qui doit apparaître en noir : « Ethernet Built-In » pour une carte DaynaPORT. Par « More… », choisir « Manually » et indiquer le masque et la passerelle ; taper ensuite l'adresse IP du Macintosh. Redémarrer : MacTCP ne prend ses réglages qu'au démarrage.

Avec le BlueSCSI, l'icône « Ethernet Built-In » n'apparaît pas toujours à l'ouverture du tableau de bord ; le fermer et le rouvrir la fait revenir. Le choix enregistré reste valable.

## Connexion à un partage

La connexion se fait dans le Chooser, par l'entrée Mamba.

1. Ouvrir le Chooser dans le menu Pomme et choisir l'icône « Mamba ». Mamba cherche alors les serveurs du réseau, pendant environ deux secondes : la liste affiche les serveurs déjà employés, puis ceux qu'il a trouvés. Sont trouvés les serveurs du même sous-réseau qui s'annoncent par Bonjour (Mac, NAS, Linux avec Avahi) ou par NetBIOS (Samba avec `nmbd`).
2. Choisir un serveur dans la liste et cliquer sur « Connect ». Pour un serveur absent de la liste, cliquer sur « Other… ».

   ![Le Chooser avec l'entrée Mamba et un serveur enregistré ; le volume « temoin » est monté sur le bureau](../images/chooser-servers.png)
3. Dans le dialogue, l'adresse d'un serveur trouvé est déjà remplie. Sinon, indiquer son adresse IPv4 ou son nom `.local` (`macbook-01.local`), suivi au besoin de `:port` (445 par défaut). Indiquer l'utilisateur et le mot de passe, puis cliquer sur « Connect ». Mamba présente la liste des partages du serveur : choisir le partage et cliquer sur « Connect ».

   ![Dialogue de connexion : serveur, utilisateur et mot de passe ; icône de Mamba en haut à gauche, version en bas à droite](../images/connection-registered.png)

   ![Choix du partage, avec la case « Speed over safety »](../images/share-choice.png)

**Speed over safety (trusted network).** Cette case du choix du partage accélère la lecture depuis un serveur qui exige la signature, comme un Mac, en ne vérifiant plus la signature de ses réponses. Une machine du même réseau capable de modifier le trafic pourrait alors altérer les fichiers lus sans que Mamba s'en aperçoive : ne la cocher que sur un réseau de confiance. Elle vaut pour ce montage seulement ([SM-13](notes/sm-13-unchecked-replies.md)).

Pour retirer un serveur de la liste du Chooser, le choisir, cliquer sur « Connect », puis sur « Forget ».

Le curseur montre une montre pendant la connexion, qui dure environ 30 secondes sur un Plus. L'icône du volume apparaît ensuite sur le bureau, et le serveur s'ajoute à la liste du Chooser. Le mot de passe n'est jamais enregistré : il est demandé à chaque connexion, et l'extension l'efface de sa mémoire dès la connexion établie.

![Message d'erreur d'un mot de passe refusé, avec la version de Mamba en bas à gauche](../images/error-login-refused.png)

En cas d'échec, un message en donne la raison : extension absente, nom ou mot de passe refusé, serveur injoignable avec l'erreur de MacTCP, MacTCP sans place dans le system heap, ou volume non monté. Le dialogue s'ouvre ensuite de nouveau avec le serveur et l'utilisateur : il suffit de retaper le mot de passe.

## Utilisation dans le Finder

Le volume porte le nom du partage et une icône de disque réseau. Il est verrouillé : la fenêtre affiche un cadenas, et aucun fichier ne peut être créé, modifié ou supprimé.

- **Fenêtres.** Les fenêtres du volume s'ouvrent en liste triée par nom. Le menu « View » permet de passer en icônes, mais ce choix n'est pas conservé : le volume est verrouillé.
- **Ouverture des documents.** Un double-clic ouvre un document avec son application. Le type et le creator viennent du serveur lorsqu'il les conserve ; sinon, Mamba les déduit de l'extension du nom (`.txt` → TeachText, `.sit` → StuffIt…). Une application prévient en général que le document est verrouillé, puis l'ouvre en lecture seule. Une application rangée sur le partage se lance aussi par un double-clic.
- **Resource forks.** Les applications et documents Macintosh copiés sur le partage depuis un Mac moderne conservent leur resource fork, si le serveur la garde.
- **Noms.** Tous les fichiers apparaissent. Un `:` du nom côté serveur s'affiche `/`. Un nom trop long, comportant des caractères absents de MacRoman ou identique à un autre à la casse près est raccourci et suivi de `#` et d'un numéro propre au fichier, par exemple `Un nom de fichier v#DF748D9.txt`.
- **Fichiers texte.** Mamba ne convertit pas les fins de ligne. Un fichier texte venu d'un système moderne s'affiche sur une seule ligne dans TeachText, qui se limite par ailleurs à 32 Ko de texte.
- **Grands dossiers.** Un dossier de plusieurs centaines de fichiers s'ouvre normalement ; Mamba relit au besoin ceux qu'il a oubliés pour faire de la place.
- **Capacité affichée.** La taille et la place libre du volume n'indiquent pas la capacité du serveur.
- **Débit.** Sur une SE/30 reliée par un BlueSCSI en Wi-Fi, une copie vers le disque local avance à quelques dizaines de kilo-octets par seconde : compter une demi-heure pour quelques dizaines de mégaoctets ([CH-05](notes/ch-05-broadcast-discovery-and-dialog.md)). Avec une carte Ethernet native, le débit n'est pas mesuré.

## Déconnexion

Glisser l'icône du volume vers la corbeille. Le volume disparaît du bureau, la session est fermée et la mémoire réservée au client SMB est rendue au system heap. Le démontage est refusé tant qu'un fichier du volume est ouvert.

Pour se reconnecter, choisir le serveur dans la liste du Chooser et cliquer sur « Connect ».

## Problèmes

| Symptôme | Cause probable | Remède |
| --- | --- | --- |
| « The server could not be reached » | Serveur arrêté, mauvaise adresse ou mauvais port, MacTCP mal configuré | Vérifier l'adresse et le port du serveur, puis la passerelle dans le tableau de bord MacTCP |
| « MacTCP has no room in the system heap » (MacTCP -108) | À sa première ouverture, MacTCP ne trouve pas assez de place dans le system heap ; constaté sur un Plus | Redémarrer et se connecter avant d'ouvrir d'autres applications ; ou ouvrir MacTCP dès le démarrage, par exemple avec MacTCP Ping |
| Liste du Chooser vide | Aucun serveur ne répond à la recherche : réseau non relié (interface Ethernet non sélectionnée dans MacTCP, câble débranché, Wi-Fi du BlueSCSI déconnecté), ou serveur qui ne s'annonce ni par Bonjour ni par NetBIOS | Vérifier MacTCP et la liaison ; sinon, « Other… » et l'adresse du serveur |
| MacTCP ne propose que LocalTalk | Driver de la carte absent, ou carte non trouvée au démarrage ; avec un BlueSCSI, `NE4.hda` absent ou ID SCSI déjà pris | Voir [Préparer le réseau](#préparer-le-réseau) |
| « The server refused the user name or the password » | Compte inconnu ou mot de passe faux ; sur un Mac serveur, compte non coché dans le partage de fichiers Windows | Vérifier le compte et le mot de passe |
| « The folder/disk … couldn't be opened (access privileges error) », ou, à la copie d'un fichier sous System 7, « Vous n'avez pas les autorisations nécessaires » | Le compte n'a pas le droit de lire ce dossier ou ce fichier sur le serveur : sur un Mac serveur, élément dont seul son propriétaire a la lecture (droits `600` ou `700`). L'accès donné au dossier partagé ne s'étend pas d'office aux éléments qu'il contient. L'alerte est celle du Finder | Sur le Mac serveur : « Lire les informations » du dossier partagé, compte en lecture seule, puis « Appliquer aux éléments inclus » ([SM-12](notes/sm-12-denied-folders.md)) |
| Erreur d'entrée-sortie à l'ouverture d'un fichier, alors que le volume reste affiché | Connexion perdue (serveur arrêté, câble débranché) | Glisser le volume vers la corbeille, puis se reconnecter |
| Attente de plusieurs secondes, puis erreur | Le serveur ne répond plus ; Mamba attend sa réponse pendant un délai borné avant de déclarer la connexion perdue | Même remède |
| Connexion refusée faute de mémoire | Le system heap n'a plus la place de réserver la mémoire du client SMB | Redémarrer |

## Limites actuelles

- Lecture seule.
- Un seul volume Mamba monté à la fois.
- Serveurs essayés : Samba et le partage de fichiers de macOS ; ni Windows ni NAS.
- Débit modeste ; la recherche par broadcast et le nouveau dialogue n'ont été essayés que sur la SE/30 réelle.
- Aucune reconnexion automatique après une perte du réseau.
- Pendant une requête au serveur, l'application qui l'a émise attend la réponse et ne réagit plus ; les autres volumes attendent également.
