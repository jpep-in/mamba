---
paths:
  - "src/extension/**"
---

# File Manager et volumes

- `ToExtFS`, routage, drive queue, VCB, FCB, WDCB, références et démontage forment un tout : un hook appelé n'est pas un montage. Le livrable est un volume que le Finder affiche et qu'une application tierce lit.
- Les accès aux structures système passent par une petite couche documentée (`mac_lowmem.h`, `file_manager.h`). Chaque offset ou convention historique cite sa source et a été vérifié sur la cible.
- Le hook ne rappelle pas le File Manager (hors appels « raw » prévus, comme `SetupWDCB`) et n'appelle pas le Memory Manager. Il ne modifie que D1, D2, A0 et A1, et transmet une requête étrangère par un saut, pile et registres intacts.
- Préserver les gestionnaires déjà installés, AppleShare en tête : chaînage, requêtes étrangères et ordre d'installation et de désinstallation sont des critères d'essai.
- Tout code encore référencé reste résident. Refuser proprement un démontage occupé ; ne rien libérer qu'une requête en cours utilise.
- Ne pas supposer les interfaces postérieures à System 6 (`FSSpec`, FSM 1.2) ; vérifier la version minimale de chaque appel employé.
- Toute modification de comportement se reflète dans la page de fonctionnement concernée (`docs/{fr,en}/how-it-works/`) et, si elle repose sur une mesure, dans une note (skill `doc-note`).
