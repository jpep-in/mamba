---
paths:
  - "docs/**"
  - "README.md"
  - "README.fr.md"
---

# Documentation

- Deux arborescences parallèles, `docs/fr/` et `docs/en/`, aux mêmes chemins. Une page modifiée l'est dans les deux langues dans le même changement ; sa troisième ligne renvoie à sa traduction.
- Style d'un manuel technique : ton neutre et précis, phrases complètes, intitulés qui nomment leur sujet ; pas de formules lapidaires ni d'intitulés de remplissage. Termes Apple tels qu'Inside Macintosh les emploie, sans traduction maison.
- Une information n'est rédigée qu'à un endroit. Un chiffre mesuré appartient à sa note et à la page de fonctionnement qui l'emploie ; les autres pages en parlent qualitativement et y renvoient.
- Pour une note : skill `doc-note`. Pour une page de fonctionnement, de guide ou de contribution : skill `doc-page`.
- Une case de la roadmap n'est cochée, dans les deux langues, qu'avec un lien vers sa preuve.
- `scripts/check-docs.py` doit passer avant de terminer ; les hooks de `.claude/settings.json` le lancent.
- Un changement uniquement documentaire se vérifie par relecture, contrôle du diff et `scripts/check-docs.py` ; il n'annonce aucun build applicatif.
