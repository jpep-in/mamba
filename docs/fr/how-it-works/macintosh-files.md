# Fichiers Macintosh

[English](../../en/how-it-works/macintosh-files.md)

Un fichier Macintosh n'est pas une simple suite d'octets. Il possède deux forks et des informations destinées au Finder, que les systèmes de fichiers modernes ne connaissent pas. Cette page décrit comment Mamba retrouve ces informations sur un serveur SMB, et ce qu'il présente lorsque le serveur n'en a pas.

## Notions du Macintosh

**Deux forks.** Un fichier Macintosh se compose d'un data fork, qui contient les données au sens courant, et d'un resource fork, qui contient des ressources structurées : code, icônes, menus, chaînes. Chaque fork a sa propre longueur ; on ouvre le premier par `Open`, le second par `OpenRF`. Une application peut n'avoir qu'un resource fork, un document texte n'avoir qu'un data fork.

**Resource fork.** Le resource fork commence par un en-tête de 16 octets qui donne la position et la longueur des données et de la carte des ressources. La carte énumère les types de ressources, puis, pour chaque type, les ressources par identifiant, nom et position (Inside Macintosh I-128). Le Resource Manager lit cette carte à l'ouverture du fichier (`OpenRFPerm`) ; une carte incohérente rend le fichier inutilisable.

**Type et creator.** Le Finder Info d'un fichier contient deux codes de quatre caractères. Le type dit ce que contient le fichier (`TEXT`, `APPL`, `PICT`…) ; le creator désigne l'application qui l'a créé (`ttxt` pour TeachText). Le Finder s'en sert pour choisir l'icône du document et l'application à lancer par un double-clic. Il n'existe pas d'extension de nom de fichier sur le Macintosh classique.

## Où un serveur range ces informations

Un serveur SMB ne connaît qu'un flux de données par fichier, mais il peut porter des flux nommés supplémentaires. Le client SMB de macOS, et Samba avec le module `vfs_fruit`, y rangent les informations Macintosh :

| Flux | Contenu |
| --- | --- |
| `AFP_AfpInfo` | 60 octets : la signature « AFP\0 », la version `$00000100`, puis le Finder Info à l'offset 16 |
| `AFP_Resource` | Le resource fork entier |

Un serveur qui ne garde pas ces flux peut stocker les mêmes informations dans un fichier AppleDouble à côté du fichier, ou ne rien conserver.

## Conception de Mamba

Le code se trouve dans [smb_metadata.c](../../../src/extension/smb_volume/smb_metadata.c), [smb_listing.c](../../../src/extension/smb_volume/smb_listing.c) et [file_types.c](../../../src/extension/file_types.c).

**Avec l'extension AAPL.** Si le serveur accepte `readdirattr` à la connexion, chaque entrée de listage porte, à la place du nom court, la taille du resource fork et un Finder Info compressé de 16 octets : type, creator, flags. Les métadonnées de tout un dossier arrivent donc avec son listage.

**Sans l'extension AAPL.** Les métadonnées d'un fichier sont lues la première fois qu'elles sont demandées, par deux requêtes composées : CREATE, READ et CLOSE du flux `AFP_AfpInfo` ; CREATE et CLOSE du flux `AFP_Resource`, dont la taille vient de la réponse au CREATE. Le Finder qui ouvre un dossier interrogeant chaque fichier, Mamba lit les métadonnées par lots de huit fichiers du même dossier, toutes les requêtes du lot étant envoyées ensemble.

**Fichiers AppleDouble.** Sur un serveur sans flux nommés, un fichier `._nom` placé à côté de `nom` contient son Finder Info et sa resource fork, à la suite d'un en-tête qui en donne la position ([apple_double.c](../../../src/extension/apple_double.c)). Mamba ne présente pas les fichiers `._nom` au Macintosh ; il marque leur fichier principal au listage, lit l'en-tête et le Finder Info par une seule requête composée sur `._nom`, et sert ensuite `OpenRF` en lisant `._nom` à partir de la position de la resource fork.

**Resource fork.** `OpenRF` ouvre le flux `AFP_Resource` sur le serveur ; la lecture passe ensuite par le même chemin que le data fork. Le Resource Manager lit ainsi les ressources d'un fichier du partage comme celles d'un fichier local.

**Type d'après l'extension.** Un fichier venu d'un système moderne n'a souvent pas de Finder Info. Mamba applique alors la règle de Basilisk II sur un hôte macOS :

1. le Finder Info du serveur, si le type et le creator sont tous deux non nuls ;
2. sinon, la table extension → type et creator ;
3. sinon, `????`.

La table reprend les 57 entrées de Basilisk II dans le même ordre, en ignorant la casse ASCII, puis ajoute 38 entrées propres à Mamba : formats texte courants (`.md`, `.json`, `.csv`…), ouverts par TeachText, et formats Macintosh d'époque (`.cpt`, `.image`, `.mac`).

**Flags conservés.** Du Finder Info lu sur le serveur, Mamba ne garde que les flags d'invisibilité, de bundle et de nom verrouillé ; la position et le bit `fInited` viennent d'un autre Finder et sont remplacés (voir [Finder](finder.md)).

## Choix

**Flux nommés d'abord, AppleDouble en repli.** Les flux `AFP_AfpInfo` et `AFP_Resource` sont la représentation du client SMB de macOS, la plus répandue sur les serveurs qui gardent des métadonnées Macintosh ([MF-01](../notes/mf-01-subfolders-and-metadata.md)). Un fichier `._nom` n'est lu que s'il a été vu au listage : un serveur à flux nommés ne paie aucune requête de plus. Vérifié sur un partage à flux nommés sans AAPL et sur un partage sans flux nommés ([MF-03](../notes/mf-03-streams-without-aapl-and-appledouble.md)). À réexaminer si un serveur garde à la fois des flux et des fichiers `._nom` divergents.

**Lots de huit requêtes.** Une requête par fichier, attendue l'une après l'autre, coûterait un aller-retour réseau par fichier affiché. Les lots envoient toutes les requêtes ensemble ; leur taille est bornée par la mémoire du bloc de libsmb2. Pour tenir huit fichiers en vol, le nombre de vecteurs d'E/S par requête de libsmb2 a été ramené de 256 à 32, d'abord par un patch de Mamba, aujourd'hui par la valeur par défaut de libsmb2, et l'adaptateur de sockets a reçu un second tampon d'envoi ([MF-01](../notes/mf-01-subfolders-and-metadata.md)).

**Table d'extensions de Basilisk II.** Elle est éprouvée depuis des années par les utilisateurs de Basilisk II et couvre les formats que l'on trouve sur un partage. Reprendre sa règle et son ordre donne le même résultat qu'un émulateur courant ([MF-02](../notes/mf-02-extension-table.md)).

## Limites

- Lecture seule : ni le Finder Info ni les forks ne sont encore écrits sur le serveur. L'aller-retour complet relève du jalon M6.
- Le Finder Info d'un dossier, rangé dans `._dossier`, n'est pas lu ; seuls les 512 premiers octets d'un fichier `._nom` sont lus.
- Les fins de ligne ne sont pas converties : un fichier texte en LF s'affiche sur une seule ligne dans TeachText.
- Un lot dont le délai expire est abandonné ; ses fichiers gardent le type déduit de leur extension.


## Notes

- [MF-01 · Sous-dossiers et métadonnées Macintosh](../notes/mf-01-subfolders-and-metadata.md)
- [MF-02 · Table d'extensions](../notes/mf-02-extension-table.md)
- [MF-03 · Flux sans AAPL et repli AppleDouble](../notes/mf-03-streams-without-aapl-and-appledouble.md)
