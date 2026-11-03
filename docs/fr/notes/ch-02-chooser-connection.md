# CH-02 · Connexion depuis le Chooser

[English](../../en/notes/ch-02-chooser-connection.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8 (Chooser 3.6) et 7.0.1 (Chooser 7.1), vrai Finder, Samba 4.19 témoin et partage de fichiers de macOS. Révision de base `4e12190` plus ce changement. Statut : exécuté en émulation.

## Objet

L'entrée « Mamba » du Chooser ([CH-01](ch-01-chooser-device-package.md)) devient un moyen de connexion complet : liste des serveurs enregistrés, dialogue de connexion, appel au driver `.Mamba`, messages d'erreur. Cette note décrit sa conception, les essais, et un défaut de mémoire de MacTCP révélé sur la SE/30.

## Conception

- **Serveurs enregistrés.** La ressource `'MbSv'` -4080 du fichier de l'entrée contient un compteur puis, pour chaque serveur, trois chaînes de 32 octets : serveur (adresse IPv4, suivie au besoin de `:port`), partage, utilisateur. Aucun mot de passe n'y est écrit. La liste du Chooser présente chaque serveur sous la forme `serveur/partage`. Une connexion réussie est enregistrée, par `ChangedResource` puis `WriteResource` ; 32 serveurs au plus.
- **Boutons.** « Connect » ouvre le dialogue sur le serveur choisi, avec le curseur dans le champ du mot de passe. « New… » l'ouvre vide, l'utilisateur pré-rempli avec le nom du Chooser (`STR ` -16096 du System). Les deux boutons sont déclarés par les bits 27 et 26 des flags du package.
- **Dialogue.** `DLOG` et `DITL` -4080 : serveur, partage, utilisateur, mot de passe. Un filtre de `ModalDialog` garde chaque caractère du mot de passe dans une structure locale et affiche une puce (`$A5`) ; la touche d'effacement vide le champ, les touches de commande y sont ignorées. Retour et Entrée valident.
- **Connexion.** Le package ouvre `.Mamba` et lui passe une structure `MambaConnect` par son `Control` 129, avec le port 445 par défaut. Il efface sa copie du mot de passe après l'appel ; le driver efface la sienne. Le curseur montre une montre pendant l'attente.
- **Erreurs.** `ALRT` -4079 affiche le message, le code rendu et, quand la connexion a échoué, la dernière erreur de MacTCP. Le driver la relève désormais (`tcp_last_error`) et la publie dans un nouveau champ `net_error` de ses statistiques (`Status` 129). Messages : extension absente, nom ou mot de passe refusé (`afpUserNotAuth`), serveur injoignable, volume non monté.
- **Données.** Le package n'a pas de variables globales : l'état du dialogue est atteint par le `refCon` de sa fenêtre. La ressource `PACK` est marquée `locked`, car le code relogé par Retro68 ne doit plus bouger.

## Défaut de mémoire de MacTCP sur la SE/30

Sur la SE/30, la connexion depuis le Chooser échouait toujours avec l'erreur -5 (`EIO`), sans aucun paquet émis, alors que MambaTest se connectait sur la même machine. L'erreur MacTCP affichée était -108 (`memFullErr`). Un essai provisoire a montré qu'elle venait de `OpenDriver(".IPP")`, c'est-à-dire de la première ouverture de MacTCP.

MambaTest mesure désormais le system heap avant le réseau et après l'ouverture de MacTCP :

| Machine, profil de diagnostic | System heap libre avant | Après l'ouverture de MacTCP | Pris par MacTCP |
| --- | ---: | ---: | ---: |
| Plus | 18 968 octets | 16 844 octets | 2 124 octets |
| SE/30 | 27 068 octets | 9 000 octets | 18 068 octets |

Sur la SE/30, MacTCP prend environ 18 Ko de system heap à sa première ouverture. Quand le Chooser demande la connexion, le Finder et le Chooser ont déjà employé une partie de cette place. Deux changements corrigent le défaut :

- **Place gardée pour MacTCP.** L'extension réserve 24 Ko dans le system heap au démarrage et les rend juste avant la première ouverture de MacTCP. Cette ouverture se fait dans le `Control` 129, en contexte d'application, où le Memory Manager peut être appelé. La ressource `sysz` passe de 360 à 384 Ko en production et de 512 à 536 Ko en diagnostic.
- **Zone courante.** `tcp_open_driver` rend le system heap courant pendant `OpenDriver(".IPP")` : MacTCP n'alloue alors rien dans le heap de l'application qui l'ouvre, que celle-ci quitte ensuite ou non.

## Méthode

Le banc réseau installe l'entrée et l'extension sans MambaTest (`MAMBA_CHOOSER=1`). snow-runner sait désormais taper la ponctuation obtenue avec la touche majuscule, dont `:`. Connexion au Samba témoin, sur le Plus :

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=130 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --click 385,178,44000 --keys "48000,ADRESSE:1446{tab}temoin{tab}mamba{tab}MOT_DE_PASSE" --keys "58000,{return}" --screenshot-at 125000
```

`ADRESSE` est l'adresse de l'hôte vue par Snow, `MOT_DE_PASSE` celui de `build/samba/test.env`, lu par le shell sans être affiché. Pour la SE/30, `MAMBA_MACHINE=SE30` ; pour le partage de macOS, `MAMBA_NO_SAMBA=1`, l'adresse sans port, le partage `Mac Classic` et le compte de `build/macos-share/test.env`.

## Résultats

| Essai | Plus, 6.0.8 | SE/30, 6.0.8 |
| --- | --- | --- |
| Dialogue « New… », saisie, puces dans le champ du mot de passe | constaté | constaté |
| Connexion au Samba témoin : volume « temoin » sur le bureau, serveur enregistré dans la liste | constaté | constaté après correction ; avant : erreur -5 (MacTCP -108) |
| Connexion au partage de macOS : « Mac Classic » monté, fenêtre ouverte | non essayé | constaté après correction |
| Mot de passe faux : alerte « The server refused the user name or the password. Error -5023. » | constaté | non essayé |
| Volume éjecté, puis « Connect » sur le serveur enregistré : dialogue rempli, curseur dans le mot de passe, volume remonté | constaté | non essayé |

Sous 7.0.1, sur le Plus, sans MacTCP installé dans l'image : le dialogue s'ouvre et se remplit de la même façon, puis l'alerte affiche « Error -5 (MacTCP -43) ».

Aucun journal du banc ne contient le mot de passe de test.

## Essais de non-régression

| Essai | Résultat |
| --- | --- |
| Banc réseau, diagnostic, Plus et SE/30 | 118 contrôles sur 118 |
| Banc réseau, production, Plus et SE/30 | 61 contrôles sur 61 |
| Matrice des systèmes, volume en mémoire | 57 contrôles sur 57 dans les six cases |

## Mémoire

Mesures du banc réseau, Plus de 4 Mo, image réseau :

| Profil | Libre pour les applications | System heap libre au démarrage | Après l'ouverture de MacTCP |
| --- | ---: | ---: | ---: |
| Production (`Mamba`), Plus | 3 080 192 octets | 11 348 octets | 9 224 octets |
| Diagnostic (`MambaTrace`), Plus | 2 935 976 octets | 18 968 octets | 16 844 octets |
| Production (`Mamba`), SE/30 | — | 20 880 octets | 2 820 octets |

Rapportés à la machine sans Mamba (3 477 506 octets libres, [MM-02](mm-02-memory-on-4mb-plus.md)), les coûts pour les applications deviennent environ 388 Ko en production et 529 Ko en diagnostic, contre 361 et 500 Ko dans [MF-03](mf-03-streams-without-aapl-and-appledouble.md). Les 24 Ko gardés pour MacTCP en expliquent l'essentiel ; le reste vient des changements de code intervenus depuis MF-03, non mesurés séparément.

## Limites

- Exécuté en émulation seulement ; le dialogue sous 7.0.1 n'a pas été essayé avec MacTCP.
- La connexion reste synchrone : le Chooser est bloqué pendant environ 30 secondes sur le Plus.
- Sur la SE/30, en production, il ne reste qu'environ 2,8 Ko de libre dans le system heap après l'ouverture de MacTCP.
- Le mot de passe n'est pas enregistré : il est demandé à chaque connexion.
- Un serveur se désigne par son adresse IPv4 ; la résolution de noms et la découverte restent à faire.
- La liste ne permet pas encore de supprimer un serveur enregistré.

## Révisions

| Date | Révision |
| --- | --- |
| 19 octobre 2026 | Rédaction. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
