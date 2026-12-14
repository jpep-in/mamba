# FS-09 · Cas limites de `_Read` : compte, position, mode newline

[English](../../en/notes/fs-09-read-edge-cases.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8 (image réseau), Samba 4.19 témoin, profil de diagnostic (MambaTrace). Révision de base `364b8c9` plus ce changement. Statut : exécuté en émulation ; ni essayé sur matériel, ni sous 6.0.7 ou 7.0.1.

## Objet

Pour un fichier ouvert sur un volume externe, le File Manager transmet `_Read` à `ToExtFS` avant de positionner la requête. Les contrôles que fait HFS à ce moment reviennent donc à l'external file system. Avant ce changement, d'après son code, Mamba n'en faisait correctement aucun : un `ioReqCount` négatif donnait `noErr` avec 0 octet, une lecture au-delà de l'EOF laissait la marque au-delà de l'EOF, et le mode newline était ignoré. Cette note établit le comportement attendu d'après la ROM, le mesure sur un fichier HFS sous System 6.0.8, et vérifie les deux volumes de Mamba par rapport à cette référence.

## Sources

Lu dans le désassemblage commenté de la ROM du Plus ([jonathanschilling/mac_rom](https://github.com/jonathanschilling/mac_rom), `plus/os/file_mgr_io.s` : `Seek`, `FileRead`, `RFNCall` ; `plus/os/file_mgr.s` : `CkExtFS`), en lecture seule ; aucune ligne n'en est reprise. Constaté dans les sources :

- **Ordre.** `FileRead` attend son tour dans la FSQueue, puis appelle `RFNCall` par un vecteur en mémoire basse (`$790`). `RFNCall` valide le refnum, range le VCB du FCB dans `ReqstVol` et appelle `CkExtFS`, qui rend `extFSErr` pour un VCB dont `vcbFSID` n'est pas nul. `FileRead` part alors vers `CmdDone` sans appeler `Seek`, et `CmdDone` appelle `ToExtFS`.
- **`Seek`.** Met `ioActCount` à zéro ; un `ioReqCount` négatif donne `paramErr` avant tout calcul de position. La position suit les deux bits de poids faible de `ioPosMode` (à la marque, depuis le début, depuis l'EOF, relative à la marque). Une position négative donne `posErr`. Une position au-delà de l'EOF est remplacée par l'EOF et écrite dans la marque du FCB.
- **Fin de `FileRead`.** À chaque sortie après `RFNCall`, le registre qui porte la position est écrit dans la marque du FCB et dans `ioPosOffset`, erreurs de `Seek` comprises. Une position au-delà de l'EOF donne `eofErr`, même pour un compte nul.
- **Mode newline.** Le bit 7 de `ioPosMode` l'active, et l'octet de poids fort de `ioPosMode` porte le caractère (Inside Macintosh II-84). La boucle copie octet par octet et s'arrête après le caractère, que `ioActCount` compte. Elle rend alors `noErr`, même si moins d'octets que demandé ont été lus. Sans le caractère, la lecture s'arrête au compte (`noErr`) ou à l'EOF (`eofErr`). Un compte nul après la limitation à l'EOF sort avant la boucle.
- **`SetFPos` et `GetFPos`.** Dans la ROM, `SetFPos` met `ioReqCount` à zéro et rejoint `FileRead` : c'est une lecture de zéro octet. `GetFPos` met aussi à zéro l'octet de mode de `ioPosMode` avant de la rejoindre.

Le vecteur en `$790` permet au système de remplacer `RFNCall` : la ROM seule ne dit donc pas ce que fait System 6.0.8. La mesure sur HFS ci-dessous le tranche.

## Méthode

MambaTest ([read_semantics_tests.c](../../../src/test_app/read_semantics_tests.c)) déroule la même séquence sur un fichier ouvert dont le contenu est le motif témoin (`Mamba temoin 0123456789abcdef` suivi d'un saut de ligne, 30 octets, répété) :

| Portée | Fichier | Taille |
| --- | --- | --- |
| HFS | « Mamba read reference », écrit dans le dossier par défaut du disque de démarrage, puis supprimé | 2 000 octets |
| RAM témoin | « Lisez-moi » du volume en mémoire, contenu calculé d'après la position | 2 000 octets |
| RAM blocs | « Lignes », écrit dans les blocs d'allocation du volume en mémoire, puis supprimé | 2 000 octets |
| Volume SMB | `temoin-64k.txt` du Samba témoin | 65 536 octets |

Les contrôles : un compte de -1 (marque posée à 40 au préalable) ; un `Read` et un `SetFPos` à -10, puis `GetFPos` ; une lecture à EOF + 100, des lectures de 0 octet à EOF + 1 et à l'EOF, une lecture de 10 octets à l'EOF, un `SetFPos` à EOF + 100 ; en mode newline, un saut de ligne depuis 0, une espace à la marque, un caractère absent avec le compte atteint, un caractère absent jusqu'à l'EOF, le caractère sur le dernier octet, et le caractère dans l'octet de poids fort sans le bit 7. Sur le volume SMB, deux contrôles de plus portent sur une lecture newline de 40 000 octets, plus longue que le tampon de lecture anticipée de 32 Ko. Après chaque lecture, un octet sentinelle vérifie que rien n'a été écrit au-delà de `ioActCount`.

Commande, pour chaque machine (code de sortie 0 pour les deux) :

```bash
RETRO68_ROOT=../Retro68-build/toolchain scripts/network-bench.sh
RETRO68_ROOT=../Retro68-build/toolchain MAMBA_MACHINE=SE30 scripts/network-bench.sh
```

## Résultats

Référence HFS sous System 6.0.8, identique sur le Plus et le SE/30 :

| Requête | Résultat | `ioActCount` | Marque et `ioPosOffset` après |
| --- | --- | --- | --- |
| `Read`, compte -1, marque à 40 | `paramErr` | 0 | 0 au premier essai, 1 aux trois suivants |
| `Read` à -10 | `posErr` | 0 | -10 |
| `SetFPos` à -10 | `posErr` | | -10 |
| `GetFPos`, marque à -10 | `noErr` | | -10 |
| `Read` de 10 octets à EOF + 100 | `eofErr` | 0 | EOF |
| `Read` de 0 octet à EOF + 1 | `eofErr` | 0 | EOF |
| `Read` de 0 octet à l'EOF | `noErr` | 0 | EOF |
| `SetFPos` à EOF + 100 | `eofErr` | | EOF |
| Newline saut de ligne depuis 0, compte 100 | `noErr` | 30 | 30 |
| Newline sur le dernier octet, compte 100 | `noErr` | 1 | EOF |
| Newline absent depuis EOF - 5, compte 100 | `eofErr` | 5 | EOF |

Deux résultats s'écartent d'une lecture littérale de la ROM. Sur un compte négatif, la marque reçoit un registre que `Seek` n'a pas encore chargé : la valeur a changé d'un essai à l'autre. Et `GetFPos` sur une marque négative donne `noErr`, là où le chemin de la ROM par `Seek` donnerait `posErr` : System 6.0.8 ne traite pas `GetFPos` comme le listing de la ROM du Plus.

Mamba, après ce changement : 201 contrôles sur 201 sur le Plus et sur le SE/30, dont 15 pour chacune des portées HFS, RAM témoin et RAM blocs, et 17 pour le volume SMB. Le code d'avant ce changement n'a pas été exécuté au banc : ses défauts viennent de sa lecture. Le premier essai des nouveaux contrôles a montré un défaut de plus, déjà présent avant : `SetFPos` au-delà de l'EOF sur le volume SMB rendait `noErr`, parce que le code comparait la position demandée à `ioPosOffset` après l'avoir écrasé.

## Mise en œuvre

- [file_manager.c](../../../src/extension/file_manager.c) : `request_newline` lit le bit 7 et l'octet de poids fort de `ioPosMode` ; `newline_span` borne une copie au caractère. `set_file_position` et `get_file_position` servent `SetFPos` et `GetFPos` pour les deux volumes.
- [ram_files.c](../../../src/extension/ram_volume/ram_files.c) et [smb_files.c](../../../src/extension/smb_volume/smb_files.c) : d'abord `paramErr`, puis `posErr` avec la position négative écrite dans la marque, puis la limitation à l'EOF, puis la borne newline avant la copie.
- Volume en mémoire : `fork_newline_span` ([ram_forks.c](../../../src/extension/ram_volume/ram_forks.c)) cherche dans les blocs d'allocation avant la copie.
- Volume SMB : en mode newline, les octets passent par le tampon de lecture anticipée et y sont cherchés, si bien qu'aucun octet au-delà du caractère n'atteint le tampon de l'appelant. Ce n'est que si ce tampon n'a pas pu être alloué qu'un READ direct est examiné après coup. Dans ce cas, les octets au-delà du caractère peuvent être écrasés, dans la limite de `ioReqCount`.
- Le registre écrit dans la marque sur un compte négatif n'est pas reproduit : Mamba laisse la marque inchangée, aucun programme ne pouvant s'appuyer sur une valeur indéfinie.

## Limites

- Exécuté en émulation seulement, sous System 6.0.8 ; 6.0.7 et 7.0.1 n'ont pas été mesurés, et leur HFS peut différer, comme le montre `GetFPos`. Le HFS de Mac OS 8.1 en diffère sur la position négative : `posErr`, mais la marque précédente est gardée ; sur le disque de démarrage, MambaTest accepte les deux comportements ([BN-06](bn-06-lc475-mac-os-8-1.md)).
- Le bit 6 de `ioPosMode` (lecture avec vérification) reste ignoré : Mamba copie là où HFS compare.
- `_Write` passe par le même `Seek` dans la ROM ; son compte négatif rend encore `posErr` sur le volume en mémoire, et non `paramErr`.

## Révisions

| Date | Révision |
| --- | --- |
| 21 octobre 2026 | Rédaction. |
| 14 décembre 2026 | Position négative sous le HFS de Mac OS 8.1, renvoi vers BN-06. |
