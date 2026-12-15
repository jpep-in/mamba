# NT-07 · Historique des versions d'AppleTalk et de MacTCP

[English](../../en/notes/nt-07-appletalk-and-mactcp-versions.md)

Sources : documents d'Apple cités ci-dessous, Read Me de Network Software Installer 1.5.1, « DaynaPORT ReadMe File » et « DaynaPORT Script » de DaynaPORT Installer 7.5.3, documentation de BlueSCSI, System 6.0.8 anglais d'avant tout installeur réseau (`build/snow/reseau/System-avant.bin`, [NT-04](nt-04-mactcp-ethernet-on-system-6.md)). Statut : constaté dans les sources et dans les fichiers ; rien n'a été installé ni exécuté pour cette note. Date : 2 novembre 2026.

## Objet

Sous System 6, l'installeur de Mamba exige le fichier « AppleTalk » en version 58 ou plus récente ([NT-06](nt-06-installing-the-network-stack.md)). Seul AppleTalk 58 a été essayé ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)). Cette note relève l'historique des versions d'AppleTalk et de MacTCP dans les documents d'Apple, pour savoir quelles versions plus anciennes pourraient convenir et ce qu'un System 6 contient avant tout installeur réseau.

Une recherche documentaire de l'utilisateur a servi de point de départ. Chaque fait retenu dans les tableaux est relu dans la source primaire citée ; ce qui n'a pu l'être est rangé à part.

## Sources

| Repère | Document | Date |
| --- | --- | --- |
| NW13 | Technote NW13, *AppleTalk: The Rest of the Story*, section « AppleTalk Version Information » ([copie](https://leopard-adc.pepas.com/technotes/nw/nw_13.html)) | 1er février 1994 |
| KB 10151 | Article Apple 10151, *System 7.x.x: AppleTalk and ADSP Versions* ([copie](https://savagetaylor.com/til/KB010151.html)) | 1992, révisé le 17 octobre 1995 |
| KB 16524 | Article Apple 16524, *AppleTalk 1.1 and TCP/IP 2.0.4 Connection for Macintosh* ([copie](https://savagetaylor.com/til/KB016524.html)) | 1994 |
| NSI 1.5.1 | Read Me de Network Software Installer 1.5.1 | — |
| MacTCP 1988 | Fiche produit *MacTCP* d'Apple, M6045 ([copie](https://retro.kab00m.ru/Abandonware%20Archives/fsck.technology/documentation/Apple/Product%20Data%20%28Information%20Exchange%29%20-%201990/connectivity/mactcp-8808.pdf)) | août 1988 |
| mactcp.net | Page des correctifs de Glenn Anderson ([mactcp.net](https://www.mactcp.net/mactcp.html)) | révisée en 2023 |
| Apple, téléchargements | Dossier Network_Software_Installer du site de téléchargement d'Apple, toujours en ligne mais sans liste : fiches texte de [NSI 1.4.4](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/NSI_1.4.4.txt), [ZM-1.4.5](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/NSI_ZM-1.4.5.txt), [ZM-1.5](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/NSI_ZM-1.5.txt) et [ZM-1.5.1](https://download.info.apple.com/Apple_Support_Area/Apple_Software_Updates/English-North_American/Macintosh/Networking-Communications/Network_Software_Installer/ZM-NSI_1.5.1.txt) | fichiers du 22 février 2002 |
| 68kMLA | Fil [Looking for Apple Network Software Installers prior to 1.4.4](https://68kmla.org/bb/threads/looking-for-apple-network-software-installers-prior-to-1-4-4.24250/) du forum 68k Macintosh Liberation Army | novembre et décembre 2011 |
| Inside AppleTalk | *Inside AppleTalk*, 2e édition, avec le supplément et la spécification de la phase 2, transcrits en Markdown par le projet [Inside-AppleTalk](https://github.com/ObsoleteMadness/Inside-AppleTalk) ([site](https://obsoletemadness.github.io/Inside-AppleTalk/)) ; EtherTalk au chapitre 3 de la 2e édition. Le dépôt ne donne pas de licence | 1990 |

## AppleTalk : phase 1 et phase 2

NW13 sépare deux générations de drivers :

- **Phase 1, versions 19 à 52.** Pas de LAP Manager : NW13 précise qu'appeler `LAPAddATQ` sous la version 52 ou plus ancienne fait planter le système. Les drivers en RAM 49 à 52 s'installaient en faisant glisser un fichier.
- **Phase 2, versions 53 à 58.** Le LAP Manager apparaît avec la version 53 ; c'est lui qui charge les `adev` comme EtherTalk Phase 2. Ces drivers ne s'installent que par un script de l'Installer, qui copie des fichiers et des ressources du System.

**Versions d'AppleTalk et produits qui les emploient, d'après NW13.** Les versions de `.MPP` et `.ATP` suivent celle d'AppleTalk à partir de la 51 ; avant, `.ATP` peut être plus ancien.

| AppleTalk | Phase | Produits |
| --- | --- | --- |
| 19 | 1 | ROM du Macintosh Plus |
| 48 | 1 | ROM des Macintosh SE et Classic |
| 48.1 | 1 | AppleShare File Server 1.0 |
| 49 | 1 | ROM des Macintosh II, IIcx et SE/30 |
| 50 | 1 | AppleShare File Server 1.1 |
| 51 | 1 | AppleShare Print Server 2.0 |
| 52 | 1 | AppleShare File Server 2.0 ; ROM des IIx, IIci, Portable et PowerBook 100 |
| 53 | 2 | premiers produits de phase 2 ; AppleTalk Internet Router 2.0 ; cartes EtherTalk NB et TokenTalk NB 2.0 |
| 54 | 2 | IIfx ; LC, LC II et IIsi |
| 55 | 2 | carte Apple Ethernet LC (pour le LC) |
| 56 | 2 | System 7.0 et 7.0.1 ; Classic II ; PowerBook 100, 140 et 170 ; Quadra 700, 900 et 950 |
| 57.0.1 | 2 | AppleTalk Remote Access ; cartes Token Ring 4/16 NB et Ethernet NB |
| 57.0.3 | 2 | carte Apple Ethernet LC (pour le LC II) |
| 57.0.4 | 2 | System 7.1 ; MacTCP 1.1.1 ; MacTCP Token Ring Extension 1.0 ; Duo 210 et 230, IIvi, IIvx, Color Classic, LC II, PowerBook 145 à 180c, Quadra 800, Centris 610 et 650 |
| 58 | 2 | Apple Internet Router 3.0 ; Mac SNMP |
| 58.0.2 | 2 | AppleShare File Server 4.0 |
| 58.0.3 | 2 | Quadra 840AV, Centris 660AV |
| 58.1 | 2 | PowerTalk |
| 58.1.1 | 2 | Ethernet NB Twisted Pair |

**Versions suivantes, d'après KB 10151, KB 16524 et NSI 1.5.1.**

| AppleTalk | Livrée par | Changements notés par Apple |
| --- | --- | --- |
| 58.1.1 | Network Software Installer 1.4.1 ; System 7 Pro et 7.1.2 selon KB 10151 | erreur de bus du comptage SNMP de LocalTalk ; réveil des PowerBook Duo ; le LAP Manager n'intercepte plus que les SAP `$AA` et `$00` |
| 58.1.3 | System 7.5 | — |
| 58.1.4 | Network Software Installer 1.4.5 ; AppleTalk Connection 1.1 (KB 16524) | paquets TEST et XID corrompus par le LAP Manager sous forte charge |
| 58.1.5 | Network Software Installer 1.5.1 | correspondance d'adresses lente sur EtherTalk et TokenTalk ; longueur corrompue transmise aux clients multinœuds ; blocages sous mémoire virtuelle ; deux défauts de LocalTalk sur Power Macintosh |
| 58.1.6 | PowerBook 190 et 5300 | infrarouge intégré (IRTalk) |

**Changements des versions 57, d'après KB 10151.**
- 57.0.1 : plusieurs adresses DDP sur un même ordinateur ; minuteries de NBP et d'ATP adaptées aux liaisons lentes ; fiabilité et performances de LocalTalk améliorées sur Macintosh Plus.
- 57.0.3 : occupation du system heap réduite ; ADSP et ASP prennent en charge AppleTalk Remote Access ; défaut d'ATP qui pouvait bloquer un client ou un serveur AppleShare.
- 57.0.4 : défaut d'ATP qui perdait les GetRequest portant un checksum DDP ; meilleures performances sous mémoire virtuelle et d'AppleShare sur LocalTalk.
- 58 : instrumentation SNMP.

ADSP fait partie de la pile à partir de la version 56 (KB 10151).

## AppleTalk sous System 6

- **System 6.0.5 et après.** NW13 : AppleTalk 56 et plus récent est compatible avec System 6.0.5, sauf mention contraire des notes de version ; la version 57 aussi, et elle est livrée avec EtherTalk Phase 2 2.3 par Network Software Installer 1.1.
- **`adev`.** NW13 : un `adev` de version 3 est obligatoire avec AppleTalk 57 ou plus récent.
- **Dernier installeur pour System 6.** Le Read Me de NSI 1.5.1 réserve cet installeur à System 7 et désigne la version 1.4.5 comme la dernière à prendre en charge System 6. AppleTalk 58.1.4 est donc la dernière version d'Apple installable sous System 6.
- **System 6.0.8 avant tout installeur réseau.** Son System ne contient ni `DRVR` 9 `.MPP`, ni `atlk`, ni `ltlk`, ni `INIT` 18, seulement `DRVR` 40 `.XPP`, constaté dans `System-avant.bin`. AppleTalk y est donc celui de la ROM : 19 sur le Plus, 49 sur la SE/30, tous deux de phase 1.

## Versions de Network Software Installer

Les dates sont celles de création du fichier « Network Resources » de chaque installeur, relevées par un membre du forum 68kMLA ; ce n'est pas une date de publication. Le fichier « Network Resources » de DaynaPORT Installer 7.5.3 est daté du 23 novembre 1992 sur l'image lue pour [NT-04](nt-04-mactcp-ethernet-on-system-6.md), ce qui concorde avec la ligne 1.3 au fuseau horaire près.

| NSI | Date de « Network Resources » (68kMLA) | AppleTalk | Source de la version d'AppleTalk |
| --- | --- | --- | --- |
| 1.1 | — | 57 | NW13 |
| 1.2 | 17 mars 1992 | non relevée | — |
| 1.3 | 22 novembre 1992 | 58.0.0 | DaynaPORT Installer 7.5.3 ([NT-05](nt-05-network-component-versions.md)) |
| 1.3.2 | 3 juin 1993 | non relevée | — |
| 1.3.3 | 22 juin 1993 | non relevée | — |
| 1.4 | 23 août 1993 | non relevée | — |
| 1.4.1 | 30 septembre 1993 | 58.1.1 | KB 10151 |
| 1.4.2 | 24 janvier 1994 | non relevée | — |
| 1.4.3 | 22 février 1994 | une nouvelle version, que l'historique de KB 10151 ne nomme pas | KB 10151 |
| 1.4.4 | 24 mars 1994 | 58.1.3 | fiche d'Apple : System 6.0.5 et après, ou System 7 ; Installer 3.4.4 |
| ZM-1.4.5 | — | 58.1.4 | fiche d'Apple ; [NT-06](nt-06-installing-the-network-stack.md). L'image employée par Mamba est désormais celle de l'archive d'Apple, édition ZM (`vers` 2 du script « NSI ZM-1.4.5 »). L'image d'une disquette employée auparavant, et pour les essais de NT-06, contenait les mêmes fichiers, aux deux forks ; seuls l'agencement du volume et sa date de modification différaient |
| ZM-1.5 | — | 58.1.5 | fiche d'Apple : System 7 seulement ; Installer 4.0.3 |
| ZM-1.5.1 | — | 58.1.5 | NSI 1.5.1 ; fiche d'Apple, publiée le 16 mai 1995. L'image employée par Mamba est cette édition ZM : elle est identique, octet pour octet, à l'image de l'archive d'Apple |

Autres indications du fil 68kMLA, non vérifiées ici :
- Apple ne proposait plus en téléchargement que les versions 1.4.4 et suivantes.
- Les copies de NSI incluses dans des installeurs d'AppleShare sont incomplètes : des ressources de drivers en ont été retirées. Elles portent des noms en « ZM », comme « Network Software Installer ZM-1.4 », « ZM » désignant d'après les Read Me d'Apple une édition multipays.
- Plusieurs copies en ligne de ces installeurs ont perdu leur fork de ressources, ce qui les rend inutilisables.

**Copies disponibles, relevées le 2 novembre 2026.** Seules les fiches texte d'Apple et les archives ZM-1.4.5 et ZM-1.5.1 ont été téléchargées. Les images Disk Copy 4.2 qu'elles contiennent, extraites par `unar`, ont été comparées à celles qu'emploie Mamba, sans leur en-tête de 84 octets.
- **Apple** sert encore, dans le dossier cité, NSI 1.4.4, ZM-1.4.5, ZM-1.5 et ZM-1.5.1, chacun en archive autoextractible d'une image Disk Copy de 1 440 Ko. D'après l'index de la Wayback Machine, ce dossier n'a jamais contenu de version plus ancienne que 1.4.4.
- **L'archive de l'université du Nebraska** citée dans le fil 68kMLA (`software.unl.edu`) ne répond plus : son nom ne se résout pas. Sa copie de juillet 2010 dans la Wayback Machine liste les dossiers 1.4, 1.4.2, 1.4.3, 1.4.5 et 1.5.1, plus PCI Network Installer 1.0. Le dossier 1.4 contient une image « Network Software Installer.img » et deux scripts Disk Copy. D'après le fil, les versions 1.4 et 1.4.2 de cette archive sont des éditions ZM incomplètes.

Aucune de ces copies ne porte AppleTalk 57 : toutes datent d'après NSI 1.3, qui pose déjà la 58.0. NSI 1.1 et 1.2, qui la porteraient, n'ont pas été trouvés.

## Ce que demandent DaynaPORT et BlueSCSI

**DaynaPORT Installer 7.5.3.** Son « DaynaPORT ReadMe File » ne donne aucune version minimale d'AppleTalk, ni de System. Son « DaynaPORT Script » a été lu hors de l'émulateur, sur une copie de l'image ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)) ; les champs des règles sont interprétés, pas documentés :
- **Paquets.** Il offre « AppleTalk v58.0 for System 6 » et « AppleTalk v58.0 for System 7 ». Ce sont des mises à jour vers sa propre version 58.0, pas des conditions.
- **Sous System 6.** La fonction `CHKA` du script, nommée « CheckATalkVersion6 », cherche le fichier « AppleTalk » dans le System Folder. Elle propose la mise à jour si le fichier manque ou si sa ressource `vers` 1 est plus ancienne que celle du paquet. C'est le même repère que l'exigence de l'installeur de Mamba.
- **Sous System 7.** La fonction `CHKD` lit la version du `DRVR` 9 `.MPP` dans le System et la compare à 58.0.

Le script ne refuse donc aucune version d'AppleTalk : il remplace par la 58.0 ce qui est plus ancien.

**BlueSCSI.** La page [WiFi DaynaPORT](https://bluescsi.com/docs/WiFi-DaynaPORT) de BlueSCSI ne donne pas non plus de minimum. Elle demande les drivers DaynaPORT 7.5.3 et MacTCP 2.1 sous System 6. Si l'installation standard échoue sur une erreur d'écrasement, elle conseille l'installation personnalisée du seul « DaynaPORT SCSI/Link ». Ce paquet ne contient pas AppleTalk 58 ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)) : sous un System 6 neuf, cette voie laisse la cible sans AppleTalk de phase 2.

## MacTCP

| Version | Source | Fait relevé |
| --- | --- | --- |
| première version | MacTCP 1988 | vendue sous licence de site aux développeurs ; pour Macintosh 512K Enhanced, Plus, SE et II ; Ethernet et LocalTalk ; fonctionne en même temps qu'AppleTalk ; sur LocalTalk, il faut un routeur AppleTalk et TCP/IP comme le FastPath de Kinetics |
| 1.1.1 | NW13 | figure parmi les produits d'AppleTalk 57.0.4 |
| 2.0.6 | [NT-01](nt-01-mactcp-under-snow.md), [NT-04](nt-04-mactcp-ethernet-on-system-6.md) | version essayée par Mamba |
| 2.0.7, 2.0.8, 2.0.9, 2.1 | mactcp.net | correctifs non officiels de Glenn Anderson ; 2.1 permet un masque de sous-réseau sans classe |

## Affirmations non confirmées

La recherche de départ avançait aussi les faits suivants. Aucune source primaire lue pour cette note ne les établit :
- les années de sortie d'AppleTalk 53 (1989), 56 (1991) et 58 (1993) ;
- AppleTalk 60.1 avec Open Transport 1.1, 60.3 avec Open Transport 1.3, 61 sous Mac OS 9.2.2 ;
- les dates de MacTCP 1.0 à 2.0.6, et l'existence de versions internes 2.0.3 et 2.0.5 ;
- d'après le guide MacTCP d'Eric Behr, une surcharge du Macintosh Plus avec AppleTalk 56 ou plus récent et MacTCP 1.1.

## Écart avec NT-05

KB 10151 attribue AppleTalk 58.1.1 à System 7 Pro et à System 7.1.2. [NT-05](nt-05-network-component-versions.md) a lu 58.1.0 sur les disquettes françaises de 7.1.1 Pro, et 58.1.3 sur le System 7.1.2 installé du CD français du LC 630. L'écart peut tenir à l'édition ou à la machine ; il n'est pas expliqué.

## Enseignements

- **Constaté dans les fichiers.** Un System 6.0.8 neuf n'a pas d'AppleTalk de phase 2 : ni fichier « AppleTalk », ni LAP Manager. « Sans AppleTalk 58 » y signifie « sans AppleTalk de phase 2 ».
- **Constaté dans les sources.** EtherTalk Phase 2 demande le LAP Manager, donc AppleTalk 53 au moins. Apple déclare AppleTalk 56 et 57 compatibles avec System 6.0.5 et après.
- **Constaté dans les sources.** Ni Dayna ni BlueSCSI ne fixent de version minimale d'AppleTalk. L'installeur DaynaPORT met à jour vers 58.0 tout AppleTalk plus ancien, et repère celui de System 6 par le fichier « AppleTalk », comme l'installeur de Mamba.
- **Déduit.** La borne ne vient pas de MacTCP, qui fonctionne aussi avec l'AppleTalk de phase 1 de la ROM, sur LocalTalk. Elle vient d'EtherTalk Phase 2, par lequel MacTCP atteint l'Ethernet ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)) : il faut un AppleTalk de phase 2 qui accepte EtherTalk 2.5.6.
- **Constaté en émulation, sous System 7.** EtherTalk 2.5.6 et MacTCP fonctionnent avec l'AppleTalk 56 de System 7.0.1 ([NT-06](nt-06-installing-the-network-stack.md)).
- **Proposé.** Sous System 6, AppleTalk 56 ou 57 suffirait peut-être à MacTCP et à EtherTalk 2.5.6. L'exigence de l'installeur de Mamba pourrait alors descendre, à deux conditions : qu'un essai le montre, et que ces versions posent elles aussi un fichier « AppleTalk » dont la ressource `vers` 1 porte leur version, puisque c'est ce que l'exigence lit.

## Limites

- Aucun installeur d'AppleTalk 53 à 57 pour System 6 n'est à disposition ; rien n'a été essayé avec ces versions. Network Software Installer 1.1 ou 1.2 en serait un, mais aucune copie n'en a été trouvée (section « Versions de Network Software Installer »).
- On ne sait pas si Network Software Installer 1.1 à 1.4.1 posent un fichier « AppleTalk » dans le System Folder. Network Software Installer 1.3, celui du DaynaPORT Installer 7.5.3, en pose un en 58.0 ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)).
- La version 3 d'un `adev` n'a pas été lue dans EtherTalk Phase 2 2.5.6.
- Les copies des documents d'Apple sont des miroirs ; leur texte n'a pas été comparé à un original.

## Révisions

| Date | Révision |
| --- | --- |
| 2 novembre 2026 | Rédaction. |
| 2 novembre 2026 | Ce que demandent DaynaPORT Installer 7.5.3 et BlueSCSI. |
| 2 novembre 2026 | Versions de Network Software Installer, d'après le forum 68kMLA. |
| 2 novembre 2026 | Fiches d'Apple de NSI 1.4.4 à ZM-1.5.1 ; copies disponibles. |
| 2 novembre 2026 | Images 1.4.5 et 1.5.1 employées par Mamba comparées aux archives d'Apple. |
| 3 novembre 2026 | Liens directs vers les fiches texte d'Apple : le dossier ne se liste pas. |
| 15 décembre 2026 | Source ajoutée : transcription d'*Inside AppleTalk* par le projet Inside-AppleTalk. |
