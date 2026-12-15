# NT-08 · Drivers DaynaPORT SCSI/Link 1.2.2f0 et 1.2.5f1

[English](../../en/notes/nt-08-daynaport-driver-versions.md)

Banc : hôte macOS, `m68k-apple-macos-objdump` de Retro68 (GNU Binutils 2.39), révision `bf42907`. Statut : constaté dans les fichiers, par lecture du code désassemblé ; aucun des deux drivers n'a été exécuté pour cette note.

## Objet

Un fil du forum 68kMLA de décembre 2026 rapporte une « address error » au démarrage d'un Macintosh Classic (68000, 4 Mo, System 6.0.8) muni d'un BlueSCSI, dès que le driver DaynaPORT est installé. Le dépôt [ecliptik/daynaport-68000-fix](https://github.com/ecliptik/daynaport-68000-fix) attribue ce plantage au driver SCSI/Link 1.2.5f1 et le corrige par une retouche binaire. L'installeur de Mamba livre la version 1.2.2f0. Cette note compare les deux versions, établit si celle de Mamba est touchée et en tire les conséquences pour l'installeur.

## Sources

| Driver | Origine | Ressource | Taille | SHA-1 du corps de la ressource |
| --- | --- | --- | --- | --- |
| 1.2.2f0 | DaynaPORT Installer 7.5.3 (`daynaport-installer-753.hqx`), fichier « Network Resources SCSI/Link » ; même corps dans `installer-kit/` et dans le System de l'image réseau du banc | `DRVR` 62 `.ENET0` | 11 882 octets | `1c269a189d3f0d51bedab58e15aff2f708f1c952` |
| 1.2.5f1 | DaynaPORT Installer 7.7.2, image de disquette de 800 Ko | `DRVR` `.ENET0` | 12 512 octets | `6e906f07f43ac9dff22f4dec77cb1455e883f6a6` |

L'installeur 7.5.3 ne contient, pour SCSI/Link, que la version 1.2.2f0 ; ses autres `.ENET0` (1.3.2f0, 4.3.2f0) servent à d'autres produits de Dayna. L'installeur 7.7.2 contient la 1.2.5f1, ainsi que des drivers 1.3.3f0 et 4.3.2f0 pour d'autres produits. Aucune des images de systèmes du banc ne contient la 1.2.5f1.

## Méthode

Le corps de chaque `DRVR` est extrait par lecture de la resource map : celle du fork de ressources du fichier MacBinary pour la 1.2.2f0, celle trouvée dans l'image brute pour la 1.2.5f1, sur une copie de l'image. La version est lue dans les quatre octets qui suivent le nom du driver, au format d'une ressource `vers`. L'extraction de la 1.2.5f1 est contrôlée par les deux sites que retouche ecliptik/daynaport-68000-fix : aux offsets `$060E` et `$19F8`, les octets d'origine qu'il attend sont présents.

Chaque corps est ensuite désassemblé :

```sh
m68k-apple-macos-objdump -D -b binary -m m68k:68000 enet0.bin
```

Les deux versions sont comparées par leurs chaînes, leurs appels de traps et le code qui entoure les différences.

## Résultats

| | 1.2.2f0 | 1.2.5f1 |
| --- | --- | --- |
| Chaîne de copyright | Apple Computer, Inc. 1991-1993 | Dayna Communications, Inc. 1991-1996 ; une chaîne interne porte encore « v1.2.5b2 » |
| Contrôle de pile | lit la variable système `CurStackBase` ($0908) elle-même | lit la valeur à l'adresse que contient `CurStackBase` |
| PowerBook | rien | si Gestalt `powr` annonce un Power Manager, installe une procédure de mise en veille (`SleepQInstall`) et la retire à la fermeture (`SleepQRemove`) |
| Power Macintosh | rien | si Gestalt `sysa` annonce un PowerPC, règle un paramètre interne selon Gestalt `cput` : une valeur pour le 601, une autre pour le 603 et le 604 |
| Code de débogage | aucun | deux appels à `DebugStr`, dans une routine que la procédure de mise en veille semble appeler |

**Contrôle de pile.** Avant leur travail, les routines de contrôle et de minuterie du driver vérifient la place libre sur la pile, par `_StackSpace` et par `CurStackBase`. La 1.2.2f0 lit la variable `CurStackBase`, à une adresse paire : la lecture ne peut pas fauter, même quand la variable n'a pas encore de valeur utile. La 1.2.5f1 lit la valeur pointée par `CurStackBase`. Au démarrage, avant le lancement de la première application, `CurStackBase` vaut `$FFFFFFFF` : la lecture d'un mot long à cette adresse impaire est une address error sur le 68000, qu'un 68020 ou un 68030 tolère. Le driver n'est ouvert au démarrage que si le tableau de bord Network désigne EtherTalk ; cette dernière condition vient d'ecliptik/daynaport-68000-fix et n'a pas été vérifiée ici.

**Ce qu'ajoute la 1.2.5f1.** Les ajouts visibles concernent les PowerBook, par la mise en veille, et les Power Macintosh, par un réglage propre au processeur PowerPC. Ce que règle ce paramètre n'est pas établi. Rien, parmi ces ajouts, ne concerne un Plus, une SE, un Classic ou une SE/30.

## Enseignements

- **Constaté dans les fichiers.** La 1.2.2f0 livrée par Mamba n'a pas le défaut de la 1.2.5f1. Le banc réseau démarre d'ailleurs un Plus avec la 1.2.2f0 et EtherTalk choisi, en émulation ([BN-04](bn-04-appleshare-comparison.md)).
- **Constaté dans les fichiers.** La 1.2.5f1 plante au démarrage d'un Macintosh à 68000 quand EtherTalk est choisi. Le DaynaPORT Installer 7.7.2, qui la pose, est donc à éviter sur un Plus, une SE ou un Classic ; l'installeur 7.5.3 pose la 1.2.2f0 et retire tout autre `.ENET0` ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)).
- **Constaté dans le kit.** L'installeur de Mamba ne remplace un composant que par une version plus récente ([NT-06](nt-06-installing-the-network-stack.md)). Il laisse donc en place une 1.2.5f1 déjà installée. Sur un 68000, le plantage peut survenir après l'installation de Mamba : il suffit que l'utilisateur choisisse EtherTalk, que l'installeur de Mamba vient de poser.
- **Proposé.** Ce cas reste étroit : un Macintosh qui a démarré avec la 1.2.5f1 et EtherTalk n'est pas un 68000. La correction de l'installeur est reportée au traitement du PowerPC, où se posera le choix du driver selon le processeur : 1.2.2f0 sur 68000, 1.2.5f1 probablement sur PowerPC. Le format des kits de MakeInstaller ne permet pas aujourd'hui de remplacer une version plus récente, et le test du processeur par `checkGestalt` porte sur la machine qui exécute l'Installer, non sur celle qui démarrera le disque cible.

## Limites

- **Rien n'a été exécuté.** L'address error de la 1.2.5f1 n'a pas été reproduite sous Snow ; elle est établie par la lecture du code, et constatée par ecliptik/daynaport-68000-fix sous Snow et sur un Plus réel.
- **Comparaison partielle.** Seules les différences visibles par les chaînes, les traps et le code qui les entoure ont été lues ; des corrections plus fines peuvent avoir échappé.
- **Non essayés :** la 1.2.5f1 sur SE/30 ; la 1.2.2f0 sur un Power Macintosh, que Snow n'émule pas.
- La version 7.7.2 de l'installeur est celle que donne le nom de son image ; son contenu n'a pas été comparé à d'autres exemplaires.

## Révisions

| Date | Révision |
| --- | --- |
| 15 décembre 2026 | Rédaction. |
