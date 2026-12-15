# Volume SMB

[English](../../en/how-it-works/smb-volume.md)

Le volume SMB présente un partage de fichiers moderne avec les structures qu'attend le File Manager du System 6 : des numéros de dossier et de fichier sur 32 bits, des noms MacRoman de 31 octets au plus, un catalogue parcouru par index. Cette page décrit la session SMB, la table des nœuds qui tient lieu de catalogue, le listage des dossiers, la lecture et le comportement en cas de perte de connexion.

## Notions du Macintosh

**Catalogue HFS.** Sur un volume HFS, chaque fichier et chaque dossier porte un numéro unique, le CNID. Le dossier racine porte le numéro 2 et son parent le numéro 1. Un dossier est désigné par son dirID, qui est son CNID ; un fichier est désigné par son dossier parent et son nom. Les applications, le Finder et Standard File conservent des dirID d'un appel à l'autre : un numéro doit donc rester stable tant que le volume est monté.

**Valence.** La valence d'un dossier est le nombre d'éléments qu'il contient. Le File Manager la rend dans `GetCatInfo` (`ioDrNmFls`) et le Finder l'affiche ; HFS la tient à jour dans le catalogue sans parcourir le dossier.

**Noms.** Un nom HFS compte au plus 31 octets, en MacRoman. Le caractère `:` sépare les éléments d'un chemin et ne peut pas figurer dans un nom. Les comparaisons ignorent la casse mais respectent les accents.

**Limites de taille.** Les compteurs de blocs d'un VCB sont des entiers de 16 bits, et les tailles de fichier des entiers de 32 bits signés.

## Conception de Mamba

Les sources se trouvent dans [src/extension/smb_volume/](../../../src/extension/smb_volume).

### Session

La session est ouverte par le `Control` 129 du driver (voir [Driver `.Mamba`](driver.md)), en dialecte SMB 2.1, avec authentification NTLMSSP et signature possible mais non exigée. Toute la session, y compris le hachage NTLM, s'exécute sur la pile privée (voir [Mémoire](memory.md)). Chaque requête du File Manager attend sa réponse au plus 15 secondes : ce délai laisse passer une réponse de 16 Ko sur une liaison lente, MacIP sur LocalTalk par exemple.

Une ouverture TCP refusée et une authentification refusée rendent toutes deux `ECONNREFUSED` dans libsmb2. Mamba lit donc le statut NT de l'échec : `STATUS_LOGON_FAILURE` devient `afpUserNotAuth`, toute autre cause `ioErr` ([SM-10](../notes/sm-10-intermittent-connection-refusal.md)).

### Table des nœuds

Le catalogue est une table de 512 nœuds réservée dans le BSS de l'extension. Chaque nœud porte son numéro Macintosh, celui de son parent, son nom MacRoman, sa taille, sa date et, une fois lues, ses métadonnées Macintosh.

- **Numéros stables.** Un numéro est dérivé de l'identifiant de fichier de 64 bits que donne le serveur. Samba rend des identifiants nuls à un client qui négocie l'extension AAPL ; le numéro est alors un hachage FNV-1a de 32 bits du dirID parent et du nom côté serveur, stable d'un listage à l'autre tant que le fichier n'est pas renommé. Une collision est résolue par une numérotation de repli au-delà de `$40000000`, et comptée.
- **Index.** Une table de hachage de 256 chaînes retrouve un nœud par son numéro sans parcourir la table.
- **Noms.** Les noms UTF-8 du serveur sont convertis en MacRoman par [mac_names.c](../../../src/extension/mac_names.c) : les accents décomposés (NFD) sont recomposés, U+F022, forme sous laquelle un serveur transmet `:`, devient `/`, et un caractère absent de MacRoman devient `?`. Un nom qui a perdu des caractères, dépasse 31 octets ou égale celui d'un autre élément du dossier, casse ignorée, reçoit `#` et l'identifiant du fichier avant son extension : `Un nom de fichier v#DF748D9.txt`. Aucun fichier n'est masqué. Le nom UTF-8 est conservé, dans le bloc de libsmb2, quand il diffère du nom Macintosh, et sert aux requêtes vers le serveur.
- **Énumération.** Le Finder demande les éléments 1, 2, 3… d'un même dossier. Un curseur reprend après le dernier élément servi, ce qui rend l'énumération linéaire.

### Listage d'un dossier

Un dossier est listé à la demande, par l'API bas niveau de libsmb2 : une requête CREATE, puis des QUERY_DIRECTORY dont chaque réponse, d'au plus 16 Ko, est décodée directement dans la table, puis CLOSE. Une liste complète n'est jamais conservée en mémoire.

Le premier CREATE de la connexion propose au serveur l'extension AAPL `readdirattr`. Si le serveur l'accepte, chaque entrée de listage apporte aussi le Finder Info et la taille de la resource fork : un seul listage suffit, comme pour le catalogue HFS (voir [Fichiers Macintosh](macintosh-files.md)).

**Valences différées.** SMB ne donne pas le nombre d'éléments d'un dossier sans le lister. Un sous-dossier jamais lu rend donc une valence nulle dans l'énumération de son parent ; il n'est listé que lorsqu'il est désigné directement, par exemple quand le Finder ouvre sa fenêtre.

### Éviction

Quand la table est pleine, les fichiers du dossier listé le moins récemment sont oubliés ; ce dossier sera relu à la demande. Ne sont jamais évincés : les dossiers, dont les dirID peuvent figurer dans des WDCB, des fenêtres du Finder ou Standard File ; les fichiers ouverts ; le Desktop ; le dossier en cours de listage. À la relecture, les nœuds conservés sont reconnus et gardent leur numéro.

### Lecture

`Open` ouvre le fichier sur le serveur et remplit le FCB fourni par le File Manager ; huit fichiers au plus peuvent être ouverts en même temps. Un tampon de lecture anticipée de 32 Ko, pris dans le bloc de libsmb2 au premier usage, est partagé par les fichiers ouverts : une lecture plus courte le remplit depuis sa position. Une lecture plus longue va directement dans le tampon de l'appelant, en READ d'au plus 60 Ko, jusqu'à quatre envoyés ensemble.

### Perte de connexion et démontage

Une erreur de transport, ou une requête sans réponse dans son délai, déclare la connexion perdue. Aucune requête ne part ensuite : toute opération qui exigerait le réseau rend aussitôt `ioErr`, tandis que les informations déjà lues restent servies. Le volume peut toujours être démonté. Le démontage termine la session, détruit le contexte de libsmb2, ce qui ferme le flux MacTCP, et demande la libération du bloc et de la pile.

## Choix

**Table bornée avec éviction.** Une table fixe, réservée au démarrage, borne la mémoire du catalogue quelle que soit la taille du partage ; l'éviction permet de parcourir des dossiers plus grands qu'elle. Essai : 609 entrées pour 512 nœuds, un fichier ouvert reste lisible et les numéros restent stables ([SM-05](../notes/sm-05-node-eviction.md)). À réexaminer si des dossiers de plus de 512 fichiers doivent être affichés en entier.

**Listage par morceaux.** `smb2_opendir` demande des réponses de 64 Ko et garde tout le dossier en mémoire : le listage d'un dossier de 200 entrées occupait la quasi-totalité du bloc de libsmb2. Le listage par morceaux réduit nettement ce pic, dont la mesure figure dans la page [Mémoire](memory.md), et laisse la table des nœuds borner la taille d'un dossier ([SM-04](../notes/sm-04-chunked-listing-and-read-ahead.md)).

**AAPL `readdirattr`.** Sans cette extension, le Finder qui ouvre un dossier coûte deux requêtes par fichier. Avec elle, le nombre de requêtes d'une série d'essais passe de 40 à 18 et l'ouverture d'un dossier de 200 fichiers ne provoque plus aucun trafic ([FN-03](../notes/fn-03-folder-opening-performance.md)).

**Lecture anticipée de 32 Ko.** Les applications lisent souvent par blocs de 4 Ko. Une lecture anticipée de 16 Ko ramenait la lecture d'un fichier de 64 Ko de 4 180 à 1 483 ticks sur le Plus ([SM-04](../notes/sm-04-chunked-listing-and-read-ahead.md)) ; 32 Ko la ramènent encore de 955 à 682 ticks sur la SE/30 sous Snow. Une taille plus grande ne tiendrait pas dans le bloc de production ([SM-11](../notes/sm-11-read-throughput.md)).

**Dossier refusé signalé au dossier lui-même.** Le Finder prend une erreur pendant l'énumération d'un dossier pour la fin de sa liste. Un dossier que le serveur refuse de lister rend donc `afpAccessDenied` dès qu'on le désigne pour l'ouvrir, et le Finder affiche son alerte d'accès au lieu d'une fenêtre vide ([SM-12](../notes/sm-12-denied-folders.md)).

**SHA-256 en assembleur.** Avec un serveur qui exige la signature, comme le partage de fichiers de macOS, libsmb2 vérifie le HMAC-SHA256 de chaque réponse, données des READ comprises. En C, ce calcul plafonnait la lecture sur la SE/30 au débit mesuré sur matériel. La compression d'un bloc est écrite en assembleur 68000 et l'entrée se fait par blocs entiers ; la vérification est gardée ([SM-11](../notes/sm-11-read-throughput.md)).

**Vérification des réponses, désactivable par montage.** Par défaut, toute réponse signée est vérifiée. Le Chooser permet de ne plus vérifier les réponses d'un montage, à la demande explicite de l'utilisateur, pour lire plus vite sur un réseau de confiance ; le choix n'est jamais enregistré et prend fin avec la session ([SM-13](../notes/sm-13-unchecked-replies.md)).

**READ envoyés ensemble.** Sur la SE/30 réelle, Mamba lisait environ quatre fois moins vite que Fetch : chaque READ attendait la fin du précédent et payait sa propre latence. Une lecture longue, comme celles du Finder pendant une copie, part désormais en plusieurs READ envoyés ensemble. Le gain sur matériel reste à mesurer ([SM-11](../notes/sm-11-read-throughput.md)).

**Noms raccourcis plutôt que masqués.** Masquer un fichier dont le nom ne tient pas dans HFS le rendait inaccessible depuis le Macintosh. Le suffixe `#` suivi de l'identifiant reprend le format de Netatalk pour ses clients AFP 2 ; comme les identifiants de Mamba sont stables et uniques, le nom raccourci reste le même d'un listage à l'autre et ne se confond avec aucun autre ([SM-08](../notes/sm-08-mac-names.md)). À réexaminer avec l'écriture : un nom saisi sur le Macintosh devra être traduit dans l'autre sens.

**Pas de reconnexion automatique.** Le mot de passe est effacé après la connexion ; il n'est donc conservé nulle part en mémoire. Après une perte, l'utilisateur démonte et se reconnecte ([SM-06](../notes/sm-06-disconnection-and-network-loss.md)).

## Limites

- Lecture seule : toute modification rend `wPrErr`.
- Mamba n'impose pas la signature des messages. Pour l'imposer, il faudra appeler `smb2_set_sign()` : annoncer `SIGNING_REQUIRED` par `smb2_set_security_mode` ne fait pas signer ([sonde de libsmb2](../notes/st-02-libsmb2-probe.md)). Quand le serveur l'exige, comme celui de macOS, libsmb2 signe chaque requête ([SM-09](../notes/sm-09-macos-file-sharing.md)).
- Serveurs essayés : Samba avec `vfs_fruit`, avec des flux nommés seuls et sans flux nommés, et le partage de fichiers de macOS. Ce dernier n'accepte NTLMv2 que pour un compte Standard coché pour le partage Windows ([SM-09](../notes/sm-09-macos-file-sharing.md)). Un NAS reste à essayer.
- L'authentification NTLMv2 reprend l'horodatage du challenge du serveur (libsmb2 depuis la révision `42ae6b4`, qui a repris le patch 0003 de Mamba), car l'horloge d'un Macintosh est à l'heure locale ou fausse. Un serveur qui n'envoie pas cet horodatage recevrait celui de l'horloge du Macintosh.
- Le Macintosh n'a pas de générateur aléatoire. Le challenge client de NTLMv2 et le GUID du client viennent de [random_source.c](../../../src/smb2port/random_source.c) : le SHA-256 d'une réserve alimentée par Ticks, Time, la position de la souris, les compteurs des timers du VIA et l'instant de chaque réception. C'est un générateur au mieux, non cryptographique ; la clé de signature n'en dépend pas, Mamba ne négociant pas l'échange de clé de session de NTLMSSP ([SM-14](../notes/sm-14-libsmb2-7.md)).
- Depuis libsmb2 7, quand le serveur exige la signature, la SESSION_SETUP annonce aussi `SIGNING_REQUIRED`. Une session invitée sur un tel serveur n'a pas été essayée ([CH-07](../notes/ch-07-guest-login.md)).
- Seuls les accents combinants qui donnent une lettre de MacRoman sont recomposés. Pour deux noms en collision, celui qui reçoit le suffixe dépend de l'ordre du listage.
- La capacité du volume (32 Mo, aucune place libre) est fixe et ne reflète pas le serveur ; une taille de fichier supérieure à 2 Go est ramenée à `$7FFFFFFF`.
- Une requête bloque le File Manager pendant sa durée (voir [Appels asynchrones](asynchronous-calls.md)).


## Notes

- [SM-01 · Où et quand faire tourner le client SMB](../notes/sm-01-smb-client-placement.md)
- [SM-02 · Client SMB résident](../notes/sm-02-resident-client.md)
- [SM-03 · Volume SMB](../notes/sm-03-smb-volume.md)
- [SM-04 · Listage par morceaux et lecture anticipée](../notes/sm-04-chunked-listing-and-read-ahead.md)
- [SM-05 · Éviction dans la table des nœuds](../notes/sm-05-node-eviction.md)
- [SM-06 · Déconnexion, libération du bloc de libsmb2 et perte réseau](../notes/sm-06-disconnection-and-network-loss.md)
- [SM-07 · Découverte des serveurs par NBNS](../notes/sm-07-nbns-discovery-proposal.md)
- [SM-08 · Noms Macintosh des fichiers du serveur](../notes/sm-08-mac-names.md)
- [SM-09 · Partage de fichiers de macOS](../notes/sm-09-macos-file-sharing.md)
- [SM-10 · Refus de connexion intermittent sur le Plus](../notes/sm-10-intermittent-connection-refusal.md)
- [SM-11 · Débit de lecture](../notes/sm-11-read-throughput.md)
- [SM-12 · Dossiers refusés par le serveur](../notes/sm-12-denied-folders.md)
- [SM-13 · Réponses non vérifiées, au choix de l'utilisateur](../notes/sm-13-unchecked-replies.md)
- [SM-14 · Passage à libsmb2 7](../notes/sm-14-libsmb2-7.md)
- [NT-02 · libsmb2 sur MacTCP : première session SMB](../notes/nt-02-libsmb2-on-mactcp.md)
- [MF-01 · Sous-dossiers et métadonnées Macintosh](../notes/mf-01-subfolders-and-metadata.md)
