# NT-05 · Versions d'AppleTalk, d'EtherTalk Phase 2 et de Network livrées avec System 7

[English](../../en/notes/nt-05-network-component-versions.md)

Sources : CD « Systèmes 1.0->7.6.1 » en français, CD « International 7.1 » et « International 7.1.1 », disquettes de System 7.1.1 Pro et de la mise à jour 3.0, CD du LC 630 (System 7.1.2), disque de System 7.6.1 installé, images du banc `system7.0.1-mamba.img` et `system7.5.3-mamba.img` ([NT-03](nt-03-system-7-network.md)), Network Software Installer 1.4.5, DaynaPORT Installer 7.5.3. Statut : constaté dans les fichiers ; rien n'a été installé ni exécuté en émulation ou sur matériel pour cette note.

## Objet

Le kit d'installation pour le BlueSCSI en DaynaPORT Wi-Fi pose AppleTalk, EtherTalk Phase 2 et le tableau de bord Network ([NT-04](nt-04-mactcp-ethernet-on-system-6.md)). Il ne doit jamais remplacer un composant plus récent que le sien. Cette note relève les versions de ces trois composants livrées avec chaque System 7, et celles de Network Software Installer 1.4.5, la dernière version de cet installeur qui fonctionne sous System 6.

## Méthode

Tout est lu hors de l'émulateur, sur des copies ou des clones APFS en lecture seule des images. Les images HFS sont lues avec les hfsutils de Retro68. Les images HFS+ sont montées en lecture seule par `hdiutil`. Les images Disk Copy 4.2 contenues dans les CD sont extraites en retirant leur en-tête de 84 octets.

- **EtherTalk Phase 2** (`adev`/`et20`) et **Network** (`cdev`/`atdv`, « Réseau » en français) : ressource `vers` 1 du fichier.
- **AppleTalk** : version du driver `.MPP` (`DRVR` 9). Ses quatre octets au format de la ressource `vers` suivent le nom du driver, à l'offset `$18`. Sur AppleTalk 58.1.4, ils valent `3A 14 80 00`, comme la ressource `vers` du fichier « AppleTalk ». Chaque lecture est confirmée par la chaîne de version que le driver porte juste après.
- **Ressources compressées.** Dans les System 7.0 à 7.5.5, le driver `.MPP` est compressé (en-tête `A89F6572`).
  - System 7.0 à 7.1 emploient `dcmp` 2, décodé par un script écrit pour cette note, avec la table de mots par défaut prise dans la ressource `dcmp` 2 du System 7.1.
  - System 7.5 à 7.5.5 emploient `dcmp` 3. Ce décompresseur est exécuté tel quel, sans système, sur un 68040 émulé par `qemu-system-m68k`, à partir de la ressource `dcmp` 3 du System 7.5.
  - Le décodage est validé par le nom `.MPP` à sa place dans l'en-tête du driver et par la chaîne de version qui suit.

Les scripts de lecture sont restés hors du dépôt. Aucune ligne du code d'Apple n'y est reprise.

## Versions relevées

| System | AppleTalk | EtherTalk Phase 2 | Network (« Réseau ») | Source |
| --- | --- | --- | --- | --- |
| 7.0 (800 Ko et 1,44 Mo) | 56.0.0 | 2.2.1 | 2.3.0 | installeur |
| 7.0.1 | 56.0.0 | 2.2.1 | 2.3.1 | installeur, et image du banc |
| 7.1 | 57.0.4 | 2.3.1 | 2.3.3 | installeur, et CD international |
| 7.1.1 Pro | 58.1.0 | 2.5.2 | 3.0.1 | disquettes « Installation 2 » et « Installation 3 » |
| 7.1.2 (LC 630) | 58.1.3 | absent | absent | System installé du CD |
| 7.5 | 58.1.3 | dans un tome, non lu | dans un tome, non lu | installeur |
| 7.5.3 (mise à jour 2.0) | 58.1.5 | 2.5.7 | absent ; tableau de bord AppleTalk 1.1 d'Open Transport | installeur pour AppleTalk, image du banc pour le reste |
| 7.5.5 (mise à jour 3.0) | 58.1.6 | non lu | non lu | mise à jour |
| 7.6 et 7.6.1 | 58.1.7 | absent | absent ; tableau de bord AppleTalk 1.1 d'Open Transport | installeur pour AppleTalk, System 7.6.1 installé pour le reste |

Autres sources :

| Source | AppleTalk | EtherTalk Phase 2 | Network |
| --- | --- | --- | --- |
| Network Software Installer 1.4.5 | 58.1.4 | 2.5.6 | 3.0.2 |
| DaynaPORT Installer 7.5.3 (Network Software Installer 1.3) | 58.0.0 | 2.5 | 3.0 |
| Apple Remote Access Client 2.1, livré avec 7.6.1 | 58.1.5 | 2.5.7 | 3.0.3 |
| System Enabler 201 (PowerBook Duo 210 et 230) | 57.0.5 | — | — |

Les versions de la ligne DaynaPORT ont été lues par l'utilisateur dans ResEdit ; celles des autres lignes l'ont été par les scripts.

## Enseignements

- **Constaté dans les fichiers.** AppleTalk 58.1.4 et EtherTalk Phase 2 2.5.6 de Network Software Installer 1.4.5 sont plus récents que ceux de System 7.0 à 7.5. AppleTalk est plus ancien à partir de 7.5.3.
- **Constaté dans les fichiers.** Les mises à jour changent les versions : 7.1.1 Pro passe à AppleTalk 58.1.0, 7.5.3 à 58.1.5 et 7.5.5 à 58.1.6. Le System Enabler 201 contient son propre `.MPP`.
- **Constaté dans les fichiers.** Sur les System 7.5.3 et 7.6.1 installés avec Open Transport, le tableau de bord AppleTalk 1.1 remplace Network.
- **Proposé.** Les règles du script d'installation du kit comparent la ressource `vers` du composant déjà installé à celle du kit, plutôt que la version du System. Le kit ne remplace pas AppleTalk à partir de 7.5.3, et ne pose pas Network quand Open Transport est installé.

## Limites

- Les System 7.5, 7.5.1, 7.5.5 et 7.6 livrent EtherTalk Phase 2 et Network dans les tomes de l'Installer 4, des archives de type `idcp` et de créateur `kakc`. L'index d'un tome se lit : il compte une entrée de 128 octets par fichier, avec son nom, son type, son créateur et les tailles de ses forks. Les données y sont compressées par un autre algorithme que `dcmp` 3 et n'ont pas été décodées. L'entrée EtherTalk Phase 2 de 7.5 annonce un fork de ressources de 15 250 octets.
- La mise à jour 1.0 de 7.5 (7.5.1) n'est livrée qu'en tomes ; ses composants ne sont pas relevés.
- La mise à jour 3.0 de 7.1 ne mentionne ni AppleTalk, ni EtherTalk, ni Network dans son « Ouvrez-moi » ni dans ses fichiers ; ses archives n'ont pas été ouvertes.
- « Absent » signifie absent du System installé lu, pas de tous les paquets de son installeur.
- L'historique de l'image `system7.5.3-mamba.img` du banc n'est pas connu : un autre installeur a pu y passer après celui de System 7.5.3.
- Seules les éditions françaises et la 7.1 internationale ont été lues.
- Pour 7.1.1 Pro et 7.1.2, l'article Apple 10151 donne AppleTalk 58.1.1, et non les versions lues ici ([NT-07](nt-07-appletalk-and-mactcp-versions.md)).

## Révisions

| Date | Révision |
| --- | --- |
| 30 octobre 2026 | Rédaction. |
| 2 novembre 2026 | Écart avec l'article Apple 10151 signalé ; renvoi à NT-07. |
