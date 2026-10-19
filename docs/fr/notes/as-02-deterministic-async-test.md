# AS-02 · Essai déterministe de la remise en FSQueue

[English](../../en/notes/as-02-deterministic-async-test.md)

Banc : Snow v1.5.0, Plus de 4 Mo et SE/30 de 8 Mo, System 6.0.8, 6.0.7 et 7.0.1. Suite de la note [Lecture asynchrone et CmdDone différé](as-01-asynchronous-read.md). Statut : exécuté en émulation.

Le contrôle « PB remis en tête ou en FSQueue » échouait par intermittence : environ une fois sur cinq, puis trois cases sur six de la matrice.
- **Cause** : sur ce banc, le driver SCSI de System 6 est synchrone et les lectures du cache se terminent pendant l'appel. Même avec deux lectures asynchrones locales toujours en file (1 840 en 30 ticks sur SE/30), le File Manager redevient libre entre deux appels. La branche prise au réveil dépend donc de l'instant.
- **Désormais**, les deux branches sont vérifiées séparément :
  - **File Manager libre** : attente au repos. Le parameter block est remis en tête : 1 CmdDone différé de plus, 1 bloc sorti de la file de plus, aucune remise en FSQueue.
  - **File Manager occupé, simulé** : MambaTest pose lui-même `FSBusy` ($360) entre 20 et 45 ticks, le réveil ayant lieu à 30. Le bloc doit être encore en file à 45 ticks. MambaTest relâche ensuite `FSBusy` et fait un `HGetVInfo` local : le File Manager dépile la FSQueue dans l'ordre, notre bloc d'abord. On vérifie : remise en FSQueue +1, completion routine appelée une fois, données justes.
  - Sous charge réelle, MambaTest ne vérifie plus que la fin de la lecture et ses données, et affiche la branche prise : libre dans 4 cases sur 6, occupé dans 2.
- **Matrice** (Plus et SE/30, sous 6.0.8, 6.0.7 et 7.0.1) : 53 contrôles sur 53 dans chaque case, plus quatre passages sur Plus 6.0.8 sans échec.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code AS-02 ; liens et noms de fichiers mis à jour. |
| 19 octobre 2026 | Mémoire du banc corrigée : la SE/30 émulée a 8 Mo. |
