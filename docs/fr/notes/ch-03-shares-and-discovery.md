# CH-03 · Liste des partages, serveurs oubliés, noms et découverte

[English](../../en/notes/ch-03-shares-and-discovery.md)

Banc : Snow v1.5.0, Plus et SE/30, 4 Mo, System 6.0.8, vrai Finder, Samba 4.19 témoin et partage de fichiers de macOS. Révision de base `36ac019` plus ce changement. Statut : exécuté en émulation, sauf la partie sur les noms et la découverte, qui reste une étude.

## Objet

Compléter la connexion par le Chooser ([CH-02](ch-02-chooser-connection.md)) : choisir un partage dans la liste de ceux du serveur, oublier un serveur enregistré, puis établir ce que la résolution de noms et la découverte des serveurs demanderaient sous MacTCP.

## Liste des partages

**libsmb2.** La révision épinglée contient un client srvsvc autonome, `smb2_share_enum_async` ([smb2-share-enum.c](../../../external/libsmb2/lib/smb2-share-enum.c)) : ouverture du pipe `srvsvc` sur `IPC$`, `NetrShareEnum` par `FSCTL_PIPE_TRANSCEIVE`, sans libdcerpc. Il n'alloue son tampon de lecture de 64 Ko que si la réponse dépasse la sortie de l'IOCTL, elle-même de 64 Ko : ce cas ne se présente pas pour quelques dizaines de partages, et aucun patch n'est nécessaire.

**Un seul login.** Une connexion libsmb2 vise un seul partage. Pour ne pas refaire la négociation et le login, environ 20 secondes sur le Plus, après le choix d'un partage, Mamba envoie dans la même session un `TREE_CONNECT` brut (`smb2_cmd_tree_connect_async`) sur `\\serveur\partage`. libsmb2 fait du nouvel arbre celui des requêtes suivantes.

**Driver.** Deux codes de `Control` s'ajoutent ([mamba_api.h](../../../src/extension/mamba_api.h)) :

| Code | Effet |
| --- | --- |
| 130 (`kMambaCsListShares`) | Session sur `IPC$`, liste des partages de disque (type `STYPE_DISKTREE`, sans les partages cachés ni ceux dont le nom finit par `$`), 24 au plus ; la session reste ouverte |
| 131 (`kMambaCsCloseSession`) | Ferme la session laissée ouverte sans choix de partage |

Un `Control` 129 qui suit, pour le même serveur et le même utilisateur, ne fait que le `TREE_CONNECT`, puis monte le volume. Il l'indique par le champ `same_session` de `MambaConnect`. Pour un autre serveur, la session de liste est fermée, puis une connexion complète a lieu.

**Chooser.** Le dialogue gagne un bouton « Shares… » : il demande la liste au driver, la présente dans un second dialogue (liste du List Manager dans un user item, double-clic ou « Connect »), puis connecte le partage choisi. Un bouton « Forget », présent pour un serveur enregistré, le retire de la ressource `'MbSv'` et de la liste.

## Essais

MambaTest vérifie les nouveaux appels sur le Samba témoin : la liste des trois partages sans `IPC$`, la connexion de `temoin-ad` dans la même session (`same_session`), puis le démontage, et enfin une liste suivie d'une fermeture sans choix.

| Essai | Résultat (code de sortie 0) |
| --- | --- |
| Banc réseau, diagnostic, Plus et SE/30 | 123 contrôles sur 123 |
| Banc réseau, production, Plus et SE/30 | 66 contrôles sur 66 |
| Matrice des systèmes, volume en mémoire | 57 contrôles sur 57 dans les six cases |

| Mesure, Plus | Valeur |
| --- | ---: |
| Liste des partages (login compris) | 1 351 ticks |
| Connexion du partage choisi, dans la même session, montage compris | 1 095 ticks, 4 requêtes SMB |
| Pic du bloc de libsmb2 après la liste et la connexion | 72 888 octets |

Les durées sont celles de Snow et ne valent que pour comparer.

Dans le Chooser :

| Essai | Résultat |
| --- | --- |
| Plus, Samba témoin : « Shares… », liste « temoin », « temoin-flux », « temoin-ad », « Connect » | « temoin » monté ; le relais n'a vu qu'une connexion TCP |
| SE/30, partage de macOS : « Shares… » | cinq partages : les trois dossiers publics, « Mac Classic » et le dossier personnel « mamba » |
| SE/30, partage de macOS : double-clic sur « Mac Classic » | volume monté, fenêtre ouverte dans le Finder |
| Plus : « Connect » sur un serveur enregistré, puis « Forget » | serveur retiré de la liste |

Un essai de débit de MambaTest a échoué une fois sur la SE/30 avec l'erreur MacTCP -23016 (`duplicateSocket`) ; il ne s'est pas reproduit au passage suivant.

## Noms des serveurs : étude

Un serveur se désigne encore par son adresse IPv4. Trois voies de résolution sont possibles :

- **DNS par le resolver de MacTCP.** Le resolver est le code `dnrp` du fichier MacTCP, ouvert par un sélecteur `OPENRESOLVER` puis appelé avec `STRTOADDR`. Deux versions de son interface ont été lues, sans en reprendre de lignes : `DNR.c` d'Apple (1988), qui passe le sélecteur en entier long, et la copie de Cloud 7 0.5.4 de l'image MacPack, qui le déclare `short`. Le format exact de l'appel est à établir par une expérience. Pour cela, `STRTOADDR` sur une adresse en chiffres, résolue sans réseau, suffit. Une vraie résolution suppose un serveur de noms configuré dans MacTCP et des noms locaux connus de ce serveur, ce que le banc ne fournit pas.
- **NetBIOS (NBNS).** Une requête de nom part en broadcast UDP vers le port 137. Le NAT de Snow ne transmet pas les broadcasts : il ne transmet que l'UDP unicast dont le port source dépasse 1023. Le Mac hôte n'a répondu à aucune requête NBNS, ni de nom ni de *node status*, pas même pour son propre nom NetBIOS (`MAC-036C2F`). Le Samba témoin a NetBIOS désactivé.
- **mDNS (`.local`).** Il exige le multicast, que MacTCP n'offre pas.

## Découverte : étude

- **Balayage NBNS unicast** ([SM-07](sm-07-nbns-discovery-proposal.md)). Il passe le NAT de Snow et ne demande pas de broadcast. Il ne trouve toutefois que des serveurs qui répondent à NBNS : Windows et Samba avec `nmbd`. Le partage de fichiers de macOS n'y a pas répondu. Pour l'essayer, il faudrait un répondeur NBNS joignable par l'hôte sur le port 137, déjà occupé sur ce Mac.
- **DNS-SD (`_smb._tcp`).** Il repose sur mDNS, donc sur le multicast : impossible avec MacTCP, possible avec Open Transport, hors des cibles System 6.
- **Conclusion.** Le critère d'acceptation de M7 laisse la découverte facultative tant que la saisie manuelle est fiable. Avec la liste des partages et les serveurs enregistrés, la saisie se réduit à l'adresse du serveur et au compte. La découverte et la résolution de noms sont reportées. Elles seront reprises avec un banc capable de les vérifier : réseau local réel avec un serveur Windows ou Samba muni de `nmbd`, serveur de noms configuré dans MacTCP.

## Limites

- Exécuté en émulation seulement.
- Les noms tapés dans le dialogue sont transmis tels quels : un nom de partage non ASCII doit être choisi dans la liste, où il garde son codage UTF-8.
- La session de liste reste ouverte si le Chooser est fermé autrement que par « Cancel » ; elle est fermée par la connexion suivante.
- 24 partages au plus sont présentés ; le nombre total est indiqué au driver.

## Révisions

| Date | Révision |
| --- | --- |
| 19 octobre 2026 | Rédaction. |
