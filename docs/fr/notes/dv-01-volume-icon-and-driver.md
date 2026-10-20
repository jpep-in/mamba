# DV-01 · Icône et informations du volume, driver `.Mamba`

[English](../../en/notes/dv-01-volume-icon-and-driver.md)

Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, image « 6.0.8 » (`SysEnvirons` : `$0607`). Vrai Finder. Statut : exécuté en émulation.

**Source** : Inside Macintosh V-470 (Disk Driver). Le Finder demande l'icône d'un volume au **driver de son drive** par `Control` : `csCode` 21 renvoie un pointeur sur l'icône et le masque du support suivis d'une chaîne Pascal affichée après « Where: », `csCode` 22 l'icône du drive. Sans driver, le Finder affiche une disquette ; c'était le cas du drive 9 tant que `dQRefNum` valait 0.

**Mise en œuvre** : MambaTrace contient un driver `.Mamba` non relogeable, dans son code résident. L'en-tête (`drvrFlags` `$4C00` : `dNeedLock`, `dStatEnable`, `dCtlEnable`) et les retours suivent IM III-76 à 78 : `Open` et `Close` par `rts` ; `Prime`, `Control` et `Status` par `IODone` (`JIODone`, `$8FC`, A1 = DCE) sauf appel immédiat (`noQueueBit`, bit 9 de `ioTrap`). L'INIT crée le DCE en system heap, l'inscrit dans la première case libre de la unit table à partir de 12, ouvre le driver par son nom ; le drive 9 et le VCB pointent sur lui (référence -13 sur le banc). `Control` 21 et 22 rendent une icône originale de disque réseau, générée alors par `scripts/volume-icon.py`, et la chaîne « Mamba ». `Prime` répond `readErr`, `Status` `statusErr`.

**Mémoire** : avec le driver, l'INIT atteint 13 Ko de code et 4,6 Ko de BSS. Sans demande, l'allocation du BSS a échoué : la relocation de Retro68 l'a alors placé à l'adresse 0, les globales ont écrasé la low memory et le Mac s'est arrêté sur « coprocessor not installed ». Le fichier de l'INIT porte désormais une ressource **`sysz`** (identifiant 0, un long : 32 Ko), que le chargeur d'extensions honore depuis janvier 1987 (`OS/StartMgr/Boot3.a` de SuperMario) ; `_start` refuse aussi de s'installer si le BSS n'est pas alloué.

**Constaté le 16 octobre 2026** (Snow, Plus, vrai Finder) : l'icône de disque réseau s'affiche sur le bureau ; Get Info montre « Kind: disk », « Size: 2,560 bytes used, 3K on disk, for 1 files », « Where: Mamba », dates du 16 octobre 2026 et case « Locked » cochée. Taille, nombre de fichiers et dates viennent du VCB (`vcbNmAlBlks`, `vcbFreeBks`, `vcbNmFls`, `vcbCrDate`, `vcbLsMod`). Les 15 contrôles de MambaTest passent.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code DV-01 ; liens et noms de fichiers mis à jour. |
| 21 octobre 2026 | `scripts/volume-icon.py` est remplacé par l'icône adoptée, [dessinée en pixels](../../../assets/icon/mamba-32.txt), mise en ressource par [scripts/make-icons.py](../../../scripts/make-icons.py). |
