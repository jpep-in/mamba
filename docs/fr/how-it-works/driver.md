# Driver `.Mamba`

[English](../../en/how-it-works/driver.md)

Le driver `.Mamba` est l'interface de commande de l'extension. Le Finder l'interroge pour obtenir l'icône du volume ; une application l'emploie pour connecter un partage, lire le trace log ou désinstaller Mamba ; le système l'appelle périodiquement lorsqu'une libération de mémoire est en attente.

## Notions du Macintosh

**Device Manager et drivers.** Un driver est un module de code que le Device Manager appelle par cinq routines : `Open`, `Prime` (lecture et écriture), `Control`, `Status` et `Close`. L'en-tête du driver contient ses flags, les offsets de ces routines et son nom, précédé d'un point (Inside Macintosh III-76 à 78).

**DCE et unit table.** Chaque driver installé est décrit par un DCE (Device Control Entry), alloué dans le system heap. La unit table, pointée par `UTableBase`, contient un handle sur le DCE de chaque driver ; le refnum d'un driver vaut −(numéro d'unité + 1). Une application ouvre un driver par son nom (`OpenDriver`) et l'appelle ensuite par son refnum.

**`Control` et `Status`.** Ces deux appels portent un code de commande, `csCode`, et une zone de paramètres, `csParam`. Leur signification est propre à chaque driver ; quelques codes sont conventionnels, comme `ejectCode` (7) ou les codes d'icône d'un driver de disque. Sauf appel immédiat, la routine termine par `IODone`, par l'intermédiaire du vecteur `JIODone` (`$8FC`).

**Icône d'un volume.** Le Finder demande l'icône d'un volume au driver de son drive : `Control` 21 rend l'icône et le masque du support, suivis de la chaîne affichée après « Where: » dans la fenêtre d'informations ; `Control` 22 rend l'icône du drive (Inside Macintosh V-470). Un drive sans driver est affiché comme une disquette.

**Temps périodique.** Un driver dont le flag `dNeedTime` est posé reçoit périodiquement un `Control` de code 65 (`accRun`), envoyé par `SystemTask`. Cet appel a lieu en contexte application, lorsque l'application en cours appelle `SystemTask` ; c'est l'un des rares moments où du code résident peut appeler le Memory Manager sans risque.

## Conception de Mamba

Le driver est écrit dans [driver.c](../../../src/extension/driver.c). Son code est non relogeable, logé dans le code résident de l'extension. L'installation crée le DCE dans le system heap, l'inscrit dans la première entrée libre de la unit table à partir de 12, puis ouvre le driver par son nom. Les drives et les VCB de Mamba désignent ce driver.

| Appel | Code | Effet |
| --- | --- | --- |
| `Control` | 7 (`ejectCode`) | Accepté sans effet : il n'y a rien à éjecter |
| `Control` | 21, 22 | Icône du volume Mamba ([source](../../../assets/icon/mamba-32.txt)) et chaîne « Mamba » |
| `Control` | 65 (`accRun`) | Libère le bloc de libsmb2 et la pile privée après une déconnexion |
| `Control` | 128 | Désinstallation (voir [Installation](installation.md)) |
| `Control` | 129 | Connexion à un partage, puis montage du volume SMB |
| `Control` | 130 | Session sur `IPC$` et liste des partages, session gardée pour le `Control` 129 suivant ([CH-03](../notes/ch-03-shares-and-discovery.md)) |
| `Control` | 131 | Fermeture de la session ouverte par le `Control` 130 |
| `Control` | 132 | Recherche des serveurs SMB du sous-réseau ([CH-04](../notes/ch-04-server-discovery.md)) |
| `Control` | 133 | Remise à zéro des compteurs du client SMB et du dernier transfert ; pics, état et configuration conservés ([DV-04](../notes/dv-04-session-info-and-last-transfer.md)) |
| `Control` | 134 | Vidage du trace log ([DV-04](../notes/dv-04-session-info-and-last-transfer.md)) |
| `Status` | 128 | Adresse du trace log |
| `Status` | 129 | Adresse des statistiques du client SMB |
| `Status` | 130 | Adresse de la version (`MambaVersion`), copiée au démarrage depuis la ressource `'vers'` 1 du fichier Mamba, celle que montre « Get Info » ; `statusErr` si le fichier n'en a pas |
| `Status` | 131 | Adresse de la session (`MambaSession`) : état, dialecte, serveur, partage, utilisateur, heure d'ouverture, et dernier fichier lu sur le volume SMB (`MambaTransfer`) |
| `Prime` | — | `readErr` : le driver ne lit aucun bloc |

Les codes et les structures qu'ils échangent sont déclarés dans [mamba_api.h](../../../src/extension/mamba_api.h), commun à l'extension et à MambaTest.

**Connexion.** Le `Control` 129 reçoit l'adresse d'une structure `MambaConnect` : serveur (adresse IPv4 et port), partage, utilisateur et mot de passe. Le driver réserve au besoin le bloc de libsmb2 et la pile privée, ouvre la session sur la pile privée, efface aussitôt le mot de passe de la structure, puis monte le volume par un `PBMountVol` sur son drive, que le hook sert. La structure reçoit le résultat de la connexion, celui du montage et la durée totale. L'appel rend `noErr`, `afpUserNotAuth` (-5023) quand le serveur refuse le nom ou le mot de passe (`STATUS_LOGON_FAILURE`), comme un serveur AppleShare, ou `ioErr` pour tout autre échec de la connexion ([SM-10](../notes/sm-10-intermittent-connection-refusal.md)).

**Temps périodique à la demande.** Le flag `dNeedTime` n'est posé que lorsqu'une libération de mémoire attend, après un démontage. Le premier `accRun` libère le bloc et la pile, puis efface le flag : en dehors de ces moments, le driver ne reçoit aucun appel périodique.

## Choix

**Un driver plutôt qu'une application ou un patch de trap comme interface.** Le Device Manager offre un point d'entrée stable, accessible par son nom depuis n'importe quelle application, et le Finder l'interroge déjà pour l'icône du volume. Le même driver porte donc l'icône, les commandes et le temps périodique. La connexion suit ainsi le modèle d'AppleShare, dont le Chooser commande le client.

**Libération de la mémoire dans `accRun`.** Le démontage a lieu dans le hook, où le Memory Manager est interdit. Le hook vide la table des nœuds, termine la session et demande du temps périodique ; la libération du bloc et de la pile est faite plus tard, par `accRun`, en contexte application ([SM-06](../notes/sm-06-disconnection-and-network-loss.md)).

**`Eject` accepté.** Le Finder appelle `Eject` avant `UnmountVol` quand le volume est glissé vers la corbeille. Répondre `paramErr` arrêtait le démontage ; Mamba accepte donc l'appel sans effet ([démontage](../notes/fn-02-eject-before-unmountvol.md)).

## Limites

- L'icône est la même pour tous les volumes Mamba, et la chaîne « Where: » ne nomme pas le serveur.
- Le driver n'a pas d'interface d'utilisateur : la connexion exige une application qui remplit `MambaConnect`, aujourd'hui MambaTest.
- Le mot de passe n'est pas conservé : après une perte de connexion, il faut démonter puis se reconnecter.


## Notes

- [DV-01 · Icône et informations du volume, driver `.Mamba`](../notes/dv-01-volume-icon-and-driver.md)
- [DV-02 · Commande `smb` dans Clarice, version par `Status` 130](../notes/dv-02-smb-command-in-clarice.md)
- [DV-03 · Commandes `smb` de Clarice contre le serveur Samba du banc](../notes/dv-03-smb-commands-against-samba.md)
- [DV-04 · Informations de session et dernier transfert ; marge de `sysz`](../notes/dv-04-session-info-and-last-transfer.md)
- [FN-02 · Démontage depuis le Finder : `Eject` avant `UnmountVol`](../notes/fn-02-eject-before-unmountvol.md)
- [SM-06 · Déconnexion, libération du bloc de libsmb2 et perte réseau](../notes/sm-06-disconnection-and-network-loss.md)
