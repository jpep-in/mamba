---
paths:
  - "src/net/**"
  - "src/smb2port/**"
  - "src/memory/**"
  - "src/extension/smb_volume/**"
---

# Transport, SMB et fichiers Macintosh

- Couches séparées : File Manager, modèle de fichiers, client SMB, transport MacTCP, interface utilisateur.
- MacTCP passe par le Device Manager : ni `socket()`, ni `poll()`, ni `readv()`/`writev()` natifs. Les routines de fin de MacTCP s'exécutent au niveau d'interruption et n'enregistrent qu'un état minimal.
- Attentes toujours bornées, annulation définie ; aucune attente active sans limite, aucun réveil périodique à vide.
- SMB2/3 seulement. Mesurer authentification, signature et chiffrement selon la politique réelle du serveur, sans l'affaiblir par défaut. Aucun mot de passe, secret de session ou hachage dans un journal.
- Préserver data fork, resource fork, Finder Info, type, creator et dates. Règles MacRoman/Unicode, limites de noms, collisions et fichiers trop grands explicites : jamais de troncature silencieuse.
- Les comportements de Samba `vfs_fruit` ne valent pas pour tout serveur : comparer AppleDouble et flux nommés sur les serveurs réellement essayés.
- Plafonds de mémoire, de requêtes et de cache fixés avant d'étendre ; entiers 64 bits conservés, jamais tronqués ; pas de flottant.
- Instrumentation désactivée par défaut ; mesures en RAM, exportées dans un contexte sûr ; builds comparés à instrumentation et réseau identiques.
- MacIP peut fournir le transport IP sur LocalTalk ; TashTalk, TashRouter ou une passerelle MacIP servent au banc. Une traduction AFP ↔ SMB changerait la mission de Mamba et reste exclue.
