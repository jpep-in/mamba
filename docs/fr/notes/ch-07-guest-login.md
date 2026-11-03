# CH-07 · Connexion en invité

[English](../../en/notes/ch-07-guest-login.md)

Banc : Snow v1.5.0, Plus de 4 Mo, System 6.0.8, image réseau de [NT-01](nt-01-mactcp-under-snow.md), profil de diagnostic (`MambaTrace.bin` et `MambaChooser.bin`) ; Samba 4.19.9 du serveur de comparaison ([BN-04](bn-04-appleshare-comparison.md)), partage `banc` ouvert aux invités. Révision de base `44407ac` plus ce changement. Statut : exécuté en émulation ; option de compilation désactivée par défaut.

## Objet

Le dialogue de connexion d'AppleShare propose « Invité » ou « Utilisateur référencé ». SMB connaît aussi l'invité : le serveur accepte un utilisateur qu'il ne connaît pas, avec un mot de passe vide, et lui donne son compte invité. Samba le fait avec `map to guest = Bad User` et `guest ok = yes` sur le partage ; macOS avec l'accès invité du partage de fichiers. Windows 10 et 11 refusent ces connexions par défaut. Cette note ajoute ce choix au dialogue de Mamba et en vérifie le fonctionnement.

## Dialogue

Deux boutons radio, « Guest » et « Registered User », suivent le serveur dans le dialogue de connexion (DITL -4080, items 13 et 14). « Guest » masque l'utilisateur et le mot de passe, et la connexion part avec un nom vide. Un serveur enregistré sans utilisateur rouvre le dialogue sur « Guest » ; un nouveau serveur l'ouvre sur « Registered User », comme AppleShare. Le choix survit à un échec de connexion.

## Driver

Un nom vide dans `MambaConnect` demande une connexion invitée : la session NTLMSSP part avec l'utilisateur `guest` et le mot de passe vide ([smb_session.c](../../../src/extension/smb_volume/smb_session.c)).

**Signature.** Une session invitée n'a pas de clé de signature : le client ne doit pas la signer, même si le serveur exige la signature (MS-SMB2, 3.2.5.3.1). libsmb2 ignorait les indicateurs `IS_GUEST` et `IS_NULL` de la réponse SESSION_SETUP. Constaté sur l'hôte avec la session de la sonde de [ST-02](st-02-libsmb2-probe.md) en SMB 3.1.1 : session acceptée, puis `STATUS_ACCESS_DENIED` au TREE_CONNECT, et dans le journal de Samba « Bad SMB2 signature for message ». En SMB 2.1, le dialecte de Mamba, la même session lit `Banc-1Mo` en entier, cksum `2100622641 1048576`, Samba n'exigeant pas la signature. Le patch [0006](../../../patches/libsmb2/0006-guest-session-unsigned.patch) cesse de signer une session marquée invitée ou anonyme, pour le cas d'un serveur qui exige la signature.

## Essai

Commande, le relais du banc exposant le Samba de comparaison sur le port 2446 de l'hôte (`scripts/netatalk/run.sh relay`) :

```bash
MAMBA_CHOOSER=1 MAMBA_SECONDS=180 scripts/network-bench.sh --drag 20,9,40,123,26000 --click 98,250,38000 --click 385,178,44000 --keys "52000,ADRESSE:2446" --click 142,113,56000 --keys "62000,{return}" --keys "104000,{return}" --screenshot-at 150000
```

**Constaté** (code de sortie 0) : « Guest » coché, les champs de l'utilisateur et du mot de passe masqués ; la liste des partages présente `banc` ; le volume « banc » apparaît sur le bureau ; le Chooser enregistre `ADRESSE:2446/banc` sans utilisateur. Le même dialogue, en « Registered User » avec le compte de test, monte toujours `temoin` du Samba témoin. Banc réseau (`scripts/network-bench.sh`, Plus et SE/30) : 201 contrôles sur 201 chacun.

## Option de compilation

Le choix invité n'est construit qu'avec l'option CMake `MAMBA_GUEST_LOGIN` (`-DMAMBA_GUEST_LOGIN=ON`), désactivée par défaut. Sans elle, le dialogue reprend sa disposition sans boutons radio et le driver transmet le nom tel qu'il est saisi : la disquette livrée ne propose pas l'invité. Contrôle : la chaîne « Registered User » et l'utilisateur `guest` sont absents de `Mamba.bin` et de `MambaInit.flt` par défaut, présents avec l'option. Le patch 0006 reste appliqué dans les deux cas.

![Dialogue de connexion en invité, construit avec l'option : l'utilisateur et le mot de passe sont masqués](../../images/connection-guest.png)

## Partage de fichiers de macOS

Sur la SE/30 réelle, la connexion invitée à un Mac sous macOS 15.7.4 n'a rien donné. Reproduit depuis l'hôte avec la session de la sonde de [ST-02](st-02-libsmb2-probe.md), en SMB 2.1, contre le partage « Mac Classic » ouvert aux invités (`sharing -l` : `guest access: 1`) :

| Réglages du Mac | Résultat |
| --- | --- |
| Invités non autorisés dans Utilisateurs et groupes | `guest` ou `Guest` sans mot de passe : `STATUS_ACCOUNT_RESTRICTION` ; session anonyme : `STATUS_LOGON_FAILURE` |
| « Autoriser les invités à se connecter aux dossiers partagés » activé (`AllowGuestAccess` = 1) | Session acceptée mais réponse non signée, refusée par libsmb2 sans patch ; acceptée avec le patch 0006, puis `STATUS_BAD_NETWORK_NAME` au TREE_CONNECT |
| Partage de fichiers relancé, « Tout le monde » en lecture seule sur le dossier | Même résultat ; `smbutil view -g //127.0.0.1` ne liste que `IPC$` |

`sysadminctl` confirme l'accès invité SMB et le compte invité activés. Hypothèse non vérifiée : le dossier partagé se trouve dans le dossier personnel, en `750`, que l'invité ne peut pas traverser ; macOS cacherait alors le partage aux invités. Un dossier partagé hors du dossier personnel, dans `/Users/Shared`, trancherait.

## Limites

- Fonctionne contre Samba ; pas encore contre macOS (section précédente), ni contre un NAS.
- En SMB 3.1.1, libsmb2 signe toujours le TREE_CONNECT ; une session invitée y échouerait encore. Mamba négocie SMB 2.1 et n'est pas concerné.
- Seuls le montage et la liste des partages sont vérifiés en invité ; la lecture d'un fichier par le volume monté ne l'est pas sous Snow.
- Le patch 0006 n'a pas été exercé contre un serveur qui exige la signature.

## Révisions

| Date | Révision |
| --- | --- |
| 21 octobre 2026 | Rédaction. |
| 25 octobre 2026 | Option de compilation `MAMBA_GUEST_LOGIN`, désactivée par défaut ; essais contre le partage de fichiers de macOS. |
| 3 novembre 2026 | Chemins du banc mis à jour : `scripts/samba.sh`, `scripts/samba/`, `scripts/netatalk/` ; la sonde libsmb2 est citée par ST-02. |
