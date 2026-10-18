---
paths:
  - "scripts/**"
  - "tools/**"
  - "tests/**"
  - "CMakeLists.txt"
  - "CMakePresets.json"
---

# Construction et essais

- Réutiliser la toolchain Retro68 locale ; presets partagés dans `CMakePresets.json`, chemins du poste dans `CMakeUserPresets.json`, non suivi.
- Distinguer ressource de code, application avec ressources et image `.dsk` ; vérifier forks, type, creator et ressources après empaquetage et transfert.
- Ne jamais modifier une image disque ouverte par un émulateur ; travailler sur des copies, vérifier les transferts par relecture. ROM et images système restent hors Git.
- Calculs purs testés sur l'hôte (`tests/host/run.sh`) ; traps, ABI, montage et callbacks sous System 6.0.8, et régulièrement 6.0.7 et 7.0.1, sur Plus et SE/30 (`scripts/snow-matrix.sh`). L'émulation ne remplace pas les mesures sur matériel.
- Le relais `scripts/tcp-relay.py` expose le Samba témoin sur le réseau local : il ne tourne que pendant un essai.
- Un essai significatif est consigné dans une note (skill `test-run`).
