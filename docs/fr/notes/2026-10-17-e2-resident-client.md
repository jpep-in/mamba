# E2 : client SMB résident

[English](../../en/notes/2026-10-17-e2-resident-client.md)

Note du 17 octobre 2026. Expérience de la note [Où et quand faire tourner le client SMB](2026-10-17-smb-client-placement.md). Banc : Snow v1.5.0, Plus et SE/30, 4 Mo, System 6.0.8, Samba 4.19 témoin. Statut : exécuté en émulation.

libsmb2, tcp_stream, l'adaptateur et le bloc de libsmb2 liés dans MambaTrace. Mesurer la taille du code et du BSS, le `sysz` nécessaire, et le system heap restant sur un Plus de 4 Mo.

- **Résultat, 17 octobre 2026.** libsmb2, tcp_stream, l'adaptateur et le bloc de libsmb2 sont liés dans MambaTrace ([smb_volume](../../../src/extension/smb_volume)).
  - L'extension passe à 124 Ko de code, 34 Ko de données et 23 Ko de BSS. Le `sysz` est porté à 448 Ko : allocation blocks du volume (64 Ko), bloc de libsmb2 (128 Ko), pile privée (32 Ko). Sur le Plus de 4 Mo, il reste 38 Ko libres dans le system heap.
  - Le `Control` 129 du driver `.Mamba`, appelé par MambaTest, connecte l'extension au partage témoin (NTLMSSP) en 840 ticks, sur la pile privée ; le mot de passe est effacé de la structure.
  - **Piège constaté** : sur la pile privée, logée dans le system heap, le « stack sniffer » de la VBL (`VerticalRetraceMgr.a`) arrête le Mac sur « stack collision with heap » (`dsStknHeap`), car la pile est sous `ApplZone->bkLim`. Comme le SCSI Manager 4.3 d'Apple, on garde `StkLowPt` et on le met à zéro le temps du travail sur la pile privée.
