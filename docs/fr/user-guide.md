# Guide d'utilisation

[English](../en/user-guide.md)

Ce guide décrit l'installation de Mamba sur un Macintosh classique, la connexion à un partage et l'utilisation du volume dans le Finder. Mamba est en développement : le volume est en lecture seule. Le guide décrit l'état actuel, sans anticiper les fonctions à venir ; celles-ci sont suivies dans la [roadmap](roadmap.md).

> Tous les essais ont été menés en émulation, sous Snow. Aucun n'a encore été mené sur un Macintosh réel.

## Configuration requise

| Élément | Configuration essayée |
| --- | --- |
| Macintosh | Macintosh Plus ou SE/30, 4 Mo de mémoire |
| Système | System 6.0.8 |
| Réseau | MacTCP 2.0.6, carte Ethernet SCSI DaynaPORT avec le driver SCSI/Link 1.2.2, AppleTalk sur EtherTalk |
| Serveur | Samba 4.19 : avec le module `vfs_fruit`, avec des flux nommés seuls, ou sans flux nommés (fichiers AppleDouble `._nom`) ; partage de fichiers de macOS, avec un compte coché dans « Options… », « Partage de fichiers Windows » ; dialecte SMB 2.1, authentification NTLMv2, signature acceptée |

MacTCP doit être configuré dans son tableau de bord : adresse IP, masque et passerelle. Le serveur doit être joignable par son adresse IPv4 ; Mamba ne résout pas les noms.

L'extension réserve au démarrage une part de la mémoire, prise sur celle des applications ; la page [Mémoire](how-it-works/memory.md) en donne la mesure sur un Plus de 4 Mo.

## Installation

1. Décoder le fichier `Mamba.bin` (MacBinary) produit par la construction, de sorte à obtenir l'extension « Mamba », de type `INIT`.
2. Placer l'extension dans le System Folder.
3. Redémarrer.

L'extension ne montre rien au démarrage : aucun volume n'apparaît avant la connexion. Le profil de diagnostic, `MambaTrace.bin`, monte en plus un volume « Mamba » en mémoire ; il est destiné aux essais.

Pour désinstaller Mamba, retirer l'extension du System Folder et redémarrer.

## Connexion à un partage

La connexion se fait dans le Chooser. Le fichier `MambaChooser.bin` doit être placé dans le System Folder, avec l'extension, avant le redémarrage.

1. Ouvrir le Chooser dans le menu Pomme et choisir l'icône « MambaChooser ». Mamba cherche alors les serveurs du réseau, pendant environ deux secondes : la liste affiche les serveurs déjà employés, puis ceux qu'il a trouvés.
2. Choisir un serveur dans la liste et cliquer sur « Connect ». Pour un serveur absent de la liste, cliquer sur « New… ».
3. Dans le dialogue, l'adresse d'un serveur trouvé est déjà remplie. Sinon, indiquer son adresse IPv4 ou son nom `.local` (`john-mbpro.local`), suivi au besoin de `:port` (445 par défaut). Indiquer l'utilisateur et le mot de passe. Pour choisir le partage dans la liste de ceux du serveur, cliquer sur « Shares… », puis choisir le partage et cliquer sur « Connect ». Si le nom du partage est connu, le taper et cliquer directement sur « Connect ».

Pour retirer un serveur de la liste du Chooser, le choisir, cliquer sur « Connect », puis sur « Forget ».

Le curseur montre une montre pendant la connexion, qui dure environ 30 secondes sur un Plus. L'icône du volume apparaît ensuite sur le bureau, et le serveur s'ajoute à la liste du Chooser. Le mot de passe n'est jamais enregistré : il est demandé à chaque connexion, et l'extension l'efface de sa mémoire dès la connexion établie.

En cas d'échec, une alerte en donne la raison : extension absente, nom ou mot de passe refusé, serveur injoignable avec l'erreur de MacTCP, ou volume non monté.

## Utilisation dans le Finder

Le volume porte le nom du partage et une icône de disque réseau. Il est verrouillé : la fenêtre affiche un cadenas, et aucun fichier ne peut être créé, modifié ou supprimé.

- **Fenêtres.** Les fenêtres du volume s'ouvrent en liste triée par nom. Le menu « View » permet de passer en icônes, mais ce choix n'est pas conservé : le volume est verrouillé.
- **Ouverture des documents.** Un double-clic ouvre un document avec son application. Le type et le creator viennent du serveur lorsqu'il les conserve ; sinon, Mamba les déduit de l'extension du nom (`.txt` → TeachText, `.sit` → StuffIt…). Une application prévient en général que le document est verrouillé, puis l'ouvre en lecture seule. Une application rangée sur le partage se lance aussi par un double-clic.
- **Resource forks.** Les applications et documents Macintosh copiés sur le partage depuis un Mac moderne conservent leur resource fork, si le serveur la garde.
- **Noms.** Tous les fichiers apparaissent. Un `:` du nom côté serveur s'affiche `/`. Un nom trop long, comportant des caractères absents de MacRoman ou identique à un autre à la casse près est raccourci et suivi de `#` et d'un numéro propre au fichier, par exemple `Un nom de fichier v#DF748D9.txt`.
- **Fichiers texte.** Mamba ne convertit pas les fins de ligne. Un fichier texte venu d'un système moderne s'affiche sur une seule ligne dans TeachText, qui se limite par ailleurs à 32 Ko de texte.
- **Grands dossiers.** Un dossier de plusieurs centaines de fichiers s'ouvre normalement ; Mamba relit au besoin ceux qu'il a oubliés pour faire de la place.
- **Capacité affichée.** La taille et la place libre du volume n'indiquent pas la capacité du serveur.

## Déconnexion

Glisser l'icône du volume vers la corbeille. Le volume disparaît du bureau, la session est fermée et la mémoire réservée au client SMB est rendue au system heap. Le démontage est refusé tant qu'un fichier du volume est ouvert.

Pour se reconnecter, choisir le serveur dans la liste du Chooser et cliquer sur « Connect ».

## Problèmes

| Symptôme | Cause probable | Remède |
| --- | --- | --- |
| « The server could not be reached » | Serveur arrêté, mauvaise adresse ou mauvais port, MacTCP mal configuré | Vérifier l'adresse et le port du serveur, puis la passerelle dans le tableau de bord MacTCP |
| « The server refused the user name or the password » | Compte inconnu ou mot de passe faux ; sur un Mac serveur, compte non coché dans le partage de fichiers Windows | Vérifier le compte et le mot de passe |
| Erreur d'entrée-sortie à l'ouverture d'un fichier, alors que le volume reste affiché | Connexion perdue (serveur arrêté, câble débranché) | Glisser le volume vers la corbeille, puis se reconnecter |
| Attente de plusieurs secondes, puis erreur | Le serveur ne répond plus ; Mamba attend sa réponse pendant un délai borné avant de déclarer la connexion perdue | Même remède |
| Connexion refusée faute de mémoire | Le system heap n'a plus la place de réserver la mémoire du client SMB | Redémarrer |

## Limites actuelles

- Lecture seule.
- Un seul partage, nommé `temoin`, et une connexion par l'application de test.
- Seul un serveur Samba a été essayé.
- Aucune reconnexion automatique après une perte du réseau.
- Pendant une requête au serveur, l'application qui l'a émise attend la réponse et ne réagit plus ; les autres volumes attendent également.
