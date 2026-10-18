---
paths:
  - "external/**"
  - "patches/**"
  - "reference/**"
  - "experiments/**"
  - "CMakeLists.txt"
---

# Composants tiers et sources d'étude

- Vérifier provenance, révision et licence de tout composant repris ; conserver les notices, documenter les modifications. Aucune importation automatique de sources tierces.
- Un composant compilé devient un sous-module de `external/`, épinglé sur un tag ou un SHA, jamais `master`/`main`. Ses modifications sont des patches minimaux et documentés dans `patches/<composant>/` ; les sources du sous-module ne sont pas modifiées.
- Les sources d'étude sont clonées à la demande dans `reference/` par `scripts/fetch-reference.sh`, après accord de l'utilisateur. Elles restent en lecture seule : ni compilation, ni modification, ni reprise de code sans licence compatible.
- Les sources ROM d'Apple (SuperMario) et les en-têtes d'Apple se lisent pour comprendre ; aucune ligne n'en est reprise.
- Références en lecture seule : Shufflepuck Cyber (`../shufflepuck-cybercafe`) pour Retro68, Rez et le transfert des forks, sans reprendre sa logique ni ses ressources ; Basilisk II ExtFS comme référence conceptuelle, qui exige FSM 1.2 et ne vaut pas pilote System 6.
- La note `../mac68k-rpi-circle/archive-fr/research_notes/appletalk_smb_gateway_projects.md` oriente le banc et l'étude des métadonnées ; confirmer tout fait externe auprès du projet amont avant de l'adopter.
