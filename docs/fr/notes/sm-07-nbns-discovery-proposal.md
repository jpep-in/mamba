# SM-07 · Découverte des serveurs par NBNS

[English](../../en/notes/sm-07-nbns-discovery-proposal.md)

Étude préparatoire au jalon M7. Statut : proposé, non essayé.

Balayage du sous-réseau sans multicast, à la manière de `nbtscan` : une requête *node status* en unicast UDP 137 vers chaque adresse, soit 254 paquets au plus, avec des délais bornés et une annulation possible. Retenir les machines qui annoncent le suffixe `<20>` (service de partage de fichiers), puis lister leurs partages par `srvsvc`. NBNS ne dépend pas de SMB1, contrairement au browser NetBIOS abandonné avec lui ; WS-Discovery et SSDP/UPnP exigent multicast, XML et n'annoncent pas directement SMB. À vérifier : réponse NBNS par défaut de Windows, de macOS (`netbiosd`) et du Samba témoin ; portée limitée au sous-réseau, rien au-delà d'une passerelle MacIP.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code SM-07 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Banc : NBNS répond en unicast avec Samba et `nmbd` ; le Mac répond en mDNS unicast, pas en NBNS : voir [CH-03](ch-03-shares-and-discovery.md). |
