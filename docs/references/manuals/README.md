# Manuels de référence pour Mamba

Sélection du **16 octobre 2026**, parmi les 15 PDF du dossier source :

```text
/Users/john/Documents/Mac 68K/programming books
```

**5 PDF copiés, 267,4 Mio au total.** Les fichiers gardent leurs noms d'origine et sont identiques aux sources, vérification SHA-256 effectuée après copie. Les empreintes sont conservées dans [SHA256SUMS](SHA256SUMS). Les PDF sont exclus du suivi Git par le `.gitignore` de ce dossier ; cet index et les empreintes peuvent être versionnés.

La sélection repose sur les sommaires, une recherche textuelle dans les neuf ouvrages hors son/QuickDraw, la lecture de passages pertinents et le contrôle visuel d'une page par ouvrage retenu. Il ne s'agit pas d'une lecture intégrale des livres. Les numéros **PDF** ci-dessous désignent la position dans le fichier, à partir de 1 ; les numéros **imprimés** figurent sur les pages du livre. Le texte OCR peut comporter des erreurs : vérifier les scans avant d'en tirer une structure ou une convention d'appel.

## Références prioritaires

| Manuel local | Pages du PDF | Intérêt et passages à ouvrir | Jalons et limites |
| --- | ---: | --- | --- |
| [Inside Macintosh IV](Inside_Macintosh_Volume_IV_1986.pdf) | 334 | File Manager HFS : structures VCB, FCB et Drive Queue, imprimé IV-176–182 / PDF 186–192. « Using an External File System » : IV-182 / PDF 192. Device Manager et Sélecteur : sommaire IV-213 / PDF 223, protocole de communication IV-217 / PDF 227. | **M0–M2, M7**. Référence centrale pour le Mac Plus. IV-182 renvoie toujours à un document Apple séparé pour le système de fichiers externe ; ce livre ne fournit pas à lui seul le contrat de montage. |
| [Inside Macintosh V](Inside_Macintosh_Volume_V_1986.pdf) | 624 | « File Manager Extensions in a Shared Environment » : imprimé V-375–400, sommaire PDF 380 et introduction PDF 381. Device Manager : sommaire V-421 / PDF 425 ; changements du Sélecteur V-428 / PDF 432. | **M2, M5–M7**. Partage, permissions, modes d'ouverture et environnement AppleShare. L'introduction V-376 conditionne les extensions décrites à la présence du logiciel AppleShare : vérifier les capacités réelles, sans supposer leur disponibilité générale sous System 6. |
| [Inside Macintosh III](Inside_Macintosh_Volume_III_1985.pdf) | 290 | Résumé File Manager : imprimé III-98–112 / PDF 105–119 ; anciennes structures VCB/FCB et Drive Queue : PDF 117–118 ; `ToExtFS` et variables globales : III-112 / PDF 119. Comprend aussi les résumés Device Manager, Memory Manager et Resource Manager. | **M0–M2**. Aide-mémoire et comparaison historique, pas remplacement des chapitres détaillés. Les structures du résumé ancien ne doivent pas être transposées au HFS sans confrontation au volume IV et à la cible. |

Ordre de lecture conseillé pour la preuve du volume : **IV → III pour les rappels → V pour les interactions de partage**. Consigner les conventions vérifiées dans les notes techniques de Mamba plutôt que recopier des structures de mémoire sans validation.

## Compléments pour l'application et l'interface

| Manuel local | Pages du PDF | Utilité | Limites |
| --- | ---: | --- | --- |
| [Using the Macintosh Toolbox with C, deuxième édition](Using_The_Macintosh_Toolbox_With_C_2nd_Edition_1986.pdf) | 567 | Exemples C pour événements, fenêtres, menus, mémoire, ressources et dialogues : **M0, M7**. Le chapitre 12 « The Macintosh File System » commence à la page PDF 385 ; son sommaire PDF 13 repère File Manager imprimé p. 374 et appels bas niveau p. 381. | Le nom de fichier indique 1986, mais la page de copyright de cette deuxième édition indique **1989**, avec première édition en 1986. Conserver le nom source ; adapter types, outils et exemples à Retro68. |
| [Macintosh C Programming Primer, volume I, deuxième édition](Macintosh_C_Programming_Primer_1992.pdf) | 649 | Complément pédagogique Toolbox, organisation d'une application et débogage : **M0, M7**, puis comparaison System 7 en **M8**. Le sommaire repère le chapitre 7 et le File Manager ; PDF 426–427 montre les dialogues de fichiers et `StandardFileReply`. | Exemples THINK C et interfaces plus récentes : la page imprimée 426 / PDF 427 utilise `FSSpec`. Ne pas reprendre ces appels comme base System 6 ; contrôler la disponibilité de chaque API. |

## Ouvrages laissés dans le dossier source

| Ouvrage ou groupe | Motif de non-copie |
| --- | --- |
| Les cinq PDF consacrés au Sound Manager, à l'introduction au son ou aux Sound Components | Aucun besoin audio dans le chemin critique Mamba. |
| `ImagingWithQuickDraw.pdf` | Imagerie avancée secondaire pour un diagnostic et une interface Toolbox minimale. |
| `Mastering_The_Macintosh_Tool_Box_1986.pdf` | Complément Toolbox général ; les deux ouvrages C retenus couvrent déjà le besoin immédiat. |
| `Think_C_Proramming_Fundamentals_For_The_Macintosh_1993.pdf` | Initiation au C et à THINK C, moins directement utile que les références File Manager et Toolbox sélectionnées. |
| `Nosy_manual.pdf` | Manuel de MacNosy pour le désassemblage. À reconsidérer seulement si une investigation précise nécessite cet outil. |
| `Guide_to_the_Macintosh_Underground_1993.pdf` | Le sommaire et les recherches ciblées n'ont pas fait apparaître une référence de premier plan pour le système de fichiers externe ou MacTCP. |

## Références encore à obtenir

Le dossier source ne contient pas de PDF intitulé **Inside Macintosh II**, **Inside Macintosh: Files**, **MacTCP Programmer's Guide**, **MacTCP Cookbook**, ni de document spécifiquement identifié comme le complément externe mentionné en IV-182. Les pistes Web déjà réunies restent dans [la planification](../../fr/notes/2026-10-16-initial-study.md#sources-analysées--apport-et-limites).

La copie locale du volume IV résout son indisponibilité précédente par l'outil Web. Sa page IV-182 a été lue intégralement et vérifiée visuellement ; elle confirme la nécessité de rechercher le complément Apple. La présence de ces manuels ne valide encore ni l'installation d'un hook, ni le montage d'un volume Mamba sous System 6.0.7.
