# SM-06 · Déconnexion, libération du bloc de libsmb2 et perte réseau

[English](../../en/notes/sm-06-disconnection-and-network-loss.md)

Expérience de la note [Où et quand faire tourner le client SMB](sm-01-smb-client-placement.md). Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

Même jour, même banc.

- **Démontage = déconnexion** :
  - `UnmountVol` vide la table des nœuds, termine la session si elle vit encore (délai de 5 s) et détruit le contexte libsmb2, ce qui ferme la socket et rend le flux MacTCP.
  - **Le bloc de libsmb2 (128 Ko) et la pile privée (32 Ko) reviennent ensuite au system heap.** Le hook ne doit pas appeler le Memory Manager : la libération se fait donc dans l'`accRun` du driver `.Mamba`, que `SystemTask` appelle en contexte application tant que `dNeedTime` ($2000 de `dCtlFlags`) est posé, c'est-à-dire seulement quand une libération attend.
  - Le `Control` de connexion réserve de nouveau le bloc de libsmb2 et la pile, en contexte application.
  - Pour le code résident, `MambaMalloc` (depuis renommé `malloc_redirect.c`) est compilé avec `MAMBA_BLOCK_NO_LAZY` : sans bloc, `malloc` rend NULL et n'appelle jamais `NewPtr`.
- **Dans le vrai Finder** : on glisse le volume à la corbeille, et le volume disparaît ; relancer MambaTest (mode connexion) le fait revenir.
  - **Piège constaté** : le Finder ferme le Desktop, appelle **`Eject`**, puis démonte. Nous répondions `paramErr` à `Eject`, et le Finder s'arrêtait là. `Eject` et `Offline` réussissent désormais sans rien faire, puisqu'il n'y a rien à éjecter sur un volume réseau.
  - Le driver accepte aussi `Control` `ejectCode` (7), et le drive se déclare « disque en place, non éjectable » (octet d'état 8, IM II-128). Ni l'un ni l'autre n'a suffi seul ; ils restent par cohérence.
- **Perte réseau** :
  - une erreur de transport, ou une requête sans réponse dans son délai, déclare la connexion perdue ;
  - plus aucune requête ne part ; toute opération qui irait sur le réseau rend aussitôt `ioErr`, et les métadonnées déjà lues restent servies ;
  - le démontage reste possible ;
  - pas de reconnexion automatique, puisque le mot de passe est effacé après la connexion : on démonte, puis on se reconnecte.
- **Sûreté** : `smb2_destroy_context` appelle le rappel de chaque requête en attente (`SMB2_STATUS_SHUTDOWN`). Tous les contextes d'attente sont donc statiques, une seule requête du File Manager étant servie à la fois. Une requête n'est abandonnée qu'en déclarant la connexion perdue, de sorte qu'aucun rappel tardif ne vise une pile réutilisée.
- **Délai par requête** : ramené de 30 à 15 s (`kRequestTicks`), le temps pendant lequel un Mac attend une requête synchrone sans réponse.
- **Banc** : `scripts/tcp-relay.py` écoute un port de contrôle (port SMB + 1). « c » coupe les connexions en cours (RST, serveur tombé) ; « m » les rend muettes (câble arraché).
- **Résultats MambaTest** : 91 contrôles sur 91 sur Plus. Sur SE/30, tous les contrôles d'SM-06 passent, mais un échec passager différent est apparu à chacun des deux passages.
  - Après le démontage, session fermée et bloc rendu (« reserve 0 ») ; une nouvelle connexion le réserve de nouveau.

  | Perte simulée | Première ouverture | Suivante | Ensuite |
  | --- | --- | --- | --- |
  | Coupure (RST) | `ioErr` en 54 ticks (Plus), 15 (SE/30) | `ioErr` en 0–1 tick | catalogue servi, démontage, bloc rendu |
  | Muet | `ioErr` après 901 ticks, le délai de 15 s (1 801 à 30 s) | `ioErr` en 0 tick | idem |
- **Échec passager non expliqué** (deux fois sur SE/30, jamais sur Plus) : la connexion libsmb2 de MambaTest, ouverte juste après la NEGOTIATE faite à la main, échoue au bout d'environ 25 s (« Socket connect failed with 111 »), sans atteindre le relais. Une capture `--pcap` d'un passage réussi montre que MacTCP prend un nouveau port local à chaque connexion : l'hypothèse d'une réutilisation de port est écartée. Il reste un SYN sans réponse dans le NAT de Snow, non prouvé.
- **Journal de MambaTrace** :
  - il devient circulaire et garde les 400 entrées les plus récentes, celles qui expliquent la fin d'un essai ;
  - `scripts/trace-log.py` suit le nouvel en-tête (`smb_ready`) et l'ordre circulaire. Il ignorait `smb_ready` et décodait donc avec 2 octets de décalage.
- **Essai MambaTest corrigé** : un tampon de flux de 1 Ko pour l'ordre au relais rendait `invalidLength` (-23006) ; MacTCP en veut au moins 4 Ko.
- Le volume en mémoire « Mamba » refusait `Eject` de la même façon. C'est corrigé, et il se démonte aussi depuis le Finder ([détail](fn-02-eject-before-unmountvol.md)).
- **Instabilité récurrente** : le contrôle « remise en FSQueue » du CmdDone différé échouait par intermittence. Il est maintenant déterministe : branche « File Manager libre » au repos, branche « occupé » avec `FSBusy` simulé ([détail](as-02-deterministic-async-test.md)).

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code SM-06 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
