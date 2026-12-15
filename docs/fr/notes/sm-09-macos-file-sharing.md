# SM-09 · Partage de fichiers de macOS

[English](../../en/notes/sm-09-macos-file-sharing.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, vrai Finder ; serveur : partage de fichiers de macOS sur le Mac du banc, dossier « Mac Classic » de l'utilisateur. Révision de base `58a4744` plus ce changement. Statut : exécuté en émulation.

## Objet

Essayer un serveur SMB autre que Samba : le partage de fichiers intégré à macOS, sur un dossier réel de fichiers pour Macintosh 68K (archives, images disque, images PICT, journaux texte).

## Accès au partage

- **Négociation.** Le serveur répond en SMB 2.1 au dialecte de Mamba et exige la signature (`security_mode` 3). libsmb2 signe alors chaque requête sans réglage particulier.
- **Mode d'authentification.** Le serveur accepte NTLMv2, l'accès invité s'il est autorisé, et Kerberos (realm local du Mac). Mamba n'emploie que NTLMv2. L'accès invité est désactivé sur ce Mac (`STATUS_LOGON_FAILURE` sans compte) ; Kerberos demanderait un client complet sur le 68000.
- **Hachage NT.** NTLMv2 n'aboutit que si macOS conserve un hachage `SMB-NT` du mot de passe, ce qu'il fait pour un compte coché dans Réglages Système, Partage de fichiers, « Options… », « Partage de fichiers Windows ». Un compte « Partage uniquement » n'apparaît pas dans cette liste, et `pwpolicy -sethashtypes SMB-NT on` ne lui ajoute pas ce hachage. Le banc emploie donc un compte Standard `mamba`, en lecture seule sur le dossier, coché pour le partage Windows ; son mot de passe de test est dans `build/macos-share/test.env`, hors Git.
- **Horodatage NTLMv2.** Avec ce compte, Mamba était refusé (`STATUS_LOGON_FAILURE`, `-111` dans MambaTest) tant que l'horloge du Macintosh émulé était à l'heure locale, alors que libsmb2 sur l'hôte était accepté. Le `time()` de Retro68 rend l'heure du Macintosh comme une heure UTC : l'horodatage de la réponse NTLMv2 était décalé de deux heures, ce que le serveur de macOS refuse et que Samba 4.19 ne vérifie pas. Le challenge du serveur porte son propre horodatage (paire AV 7, `MsvAvTimestamp`) ; MS-NLMP 3.1.5.1.2 recommande au client de l'employer. Le patch [0003](https://github.com/jpep-in/mamba/blob/bf42907/patches/libsmb2/0003-ntlmv2-server-timestamp.patch) le fait. Avec lui, Mamba est accepté avec une horloge décalée de plus de deux jours.
- **Droits.** Le serveur applique les permissions POSIX du dossier : le compte `mamba` ne peut pas ouvrir les fichiers en mode 600 de l'utilisateur (`STATUS_ACCESS_DENIED`). Mamba rendait alors `ioErr`, comme pour une panne réseau ; il rend désormais `afpAccessDenied` (-5000), l'erreur d'un volume AppleShare dans ce cas.
- **Caractères interdits par Windows.** Le serveur transmet `" * : < > ? \ |` dans la zone d'usage privé, de U+F020 à U+F027 (convention SFM). Mamba ne traduisait que U+F022 ; `1*4uU….webp` apparaissait en `1?4uU…`. [mac_names.c](../../../src/extension/mac_names.c) traduit désormais toute la plage.

## Méthode

Préparation, une fois, par l'utilisateur : compte `mamba` comme ci-dessus, puis mot de passe du fichier appliqué au compte :

```bash
sudo dscl . -passwd /Users/mamba "$(sed -n 's/^MAMBA_SMB_PASSWORD=//p' build/macos-share/test.env)"
```

Sonde libsmb2 sur l'hôte ([ST-02](st-02-libsmb2-probe.md), à reconstruire depuis la révision `4673f40`), qui rapporte désormais l'erreur transmise par le callback plutôt que celle de la lecture qui la suit :

```bash
MAMBA_SMB_PASSWORD="$(. build/macos-share/test.env && printf '%s' "$MAMBA_SMB_PASSWORD")" build/libsmb2/session-probe -v 2.10 -m "smb://mamba@127.0.0.1/Mac Classic/3000.pict"
```

Essais sous Snow, MambaTest en mode connexion sur le partage « Mac Classic » du port 445 de l'hôte (`MAMBA_NO_SAMBA=1 MAMBA_SMB_PORT=445 MAMBA_SMB_ACCOUNT=build/macos-share/test.env MAMBA_SHARE="Mac Classic" MAMBA_FINDER=1`). TeachText 1.2 est lancé depuis le disque de démarrage, son dialogue d'ouverture passe au volume « Mac Classic » par deux clics sur « Drive », puis ouvre `LOGS`, `PLUS` et `Shuffle Perf Log 1` :

```bash
MAMBA_APPLICATIONS=build/snow/applications/TeachText-1.2.bin MAMBA_SECONDS=260 scripts/network-bench.sh --double-click 472,52,26000 --double-click 112,105,32000 --double-click 236,105,100000 --keys "115000,{cmd-W}" --keys "118000,{cmd-O}" --click 386,201,128000 --click 386,201,140000 --keys "165000,LOGS" --double-click 140,227,172000 --double-click 140,195,195000 --double-click 160,163,215000 --click 149,219,235000 --screenshot-at 255000
```

Les variables d'environnement ci-dessus précèdent la commande. Avant le patch 0003, il fallait ajouter `MAMBA_DATETIME` à l'heure UTC.

## Résultats

| Essai | Plus | SE/30 |
| --- | --- | --- |
| Sonde libsmb2 sur l'hôte, SMB 2.1 : 106 entrées à la racine, `3000.pict` lu (1 018 octets, cksum identique à celui du fichier), Finder Info `PICT`/`GKON` | — | — |
| Connexion de Mamba, horloge à l'heure locale, avant le patch 0003 | refusée (`-111`) | non essayé |
| Connexion de Mamba, horloge à l'heure UTC, avant le patch 0003 | 2 027 ticks | non essayé |
| Connexion de Mamba, horloge décalée de plus de deux jours, avec le patch 0003 | 1 896 ticks | non essayé |
| Volume « Mac Classic » sur le bureau, 102 éléments dans la fenêtre | constaté | constaté |
| Dialogue d'ouverture de TeachText sur le volume : dossiers et fichiers `TEXT` seulement | constaté | constaté |
| `LOGS:PLUS:Shuffle Perf Log 1` (`TEXT`/`SPCK`, fins de ligne CR) ouvert et affiché par TeachText | constaté | constaté (connexion en 1 337 ticks) |
| `FixFindFile_1.1.sea_.bin` (mode 600) : TeachText affiche « cannot open this document » | constaté | non essayé |

Le pic du bloc de libsmb2 après la connexion atteint 72 004 octets sur 131 068. Le code rendu par Mamba pour le fichier en mode 600 n'a pas été vu dans le journal de MambaTrace, plein avant l'ouverture : `afpAccessDenied` est compilé, non observé.

## Essais de non-régression

| Essai | Résultat |
| --- | --- |
| Tests sur l'hôte (allocateur, extensions, noms, AppleDouble) | réussis |
| Banc réseau, Samba témoin, diagnostic, SE/30 | 111 contrôles sur 111 |
| Banc réseau, Samba témoin, diagnostic, Plus | 103 réussis, 1 échec : connexion à `temoin-ad` refusée (`-111`) |
| Banc réseau, Samba témoin, production, Plus et SE/30 | 58 contrôles sur 58 |
| Matrice des systèmes, volume en mémoire | 53 contrôles sur 53 dans les six cases |

Le refus de connexion intermittent sur le Plus est apparu deux fois dans la journée, avant et après le patch 0003, à chaque fois après environ 1 508 ticks, et jamais sur la SE/30 ([FN-04](fn-04-document-types-and-applications.md)). Il est expliqué dans [SM-10](sm-10-intermittent-connection-refusal.md) : MacTCP réutilisait un port local que le NAT de Snow gardait encore, et la connexion TCP n'aboutissait pas ; l'authentification n'était pas en cause.

## Limites

- Un seul serveur macOS, sur le Mac du banc lui-même ; un NAS reste à essayer.
- Le compte doit être un compte Standard coché pour le partage Windows : macOS conserve alors un hachage NT du mot de passe, moins robuste que ses hachages habituels.
- Les fichiers que le compte ne peut pas lire restent affichés ; leur ouverture échoue.

## Révisions

| Date | Révision |
| --- | --- |
| 18 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Refus de connexion intermittent expliqué par SM-10. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 3 novembre 2026 | La sonde libsmb2, retirée du dépôt, est citée par ST-02. |
| 15 décembre 2026 | Patch repris par libsmb2 en amont et retiré du dépôt : lien vers sa dernière version dans l'historique ([SM-14](sm-14-libsmb2-7.md)). |
