---
paths:
  - "CMakeLists.txt"
  - "scripts/make-version.py"
  - "scripts/make-disk.py"
  - "src/**/*.r"
  - "src/disk/**"
---

# Versions

- Une seule source : `set(MAMBA_VERSION x.y.z)` dans `CMakeLists.txt`, seule sur sa ligne. La ressource `'vers'` 1 des fichiers livrés, le « Lisez-moi » et la disquette en dérivent ([make-version.py](../../scripts/make-version.py)) ; aucun numéro écrit à la main ailleurs.
- `x.y.z`, contraint par le format `'vers'` (majeur 0 à 99, mineur et correctif 0 à 9) :
  - `x` reste 0 jusqu'à une version jugée utilisable par d'autres que l'auteur ;
  - `y` suit le dernier jalon livré de la roadmap (0.7 après M7) ;
  - `z` avance pour chaque correction distribuée sur disquette ; il revient à 0 quand `y` change.
- Stade « d » (développement) tant que `x` vaut 0. Le numéro de préversion de `'vers'` compte les commits depuis le dernier changement de la ligne `MAMBA_VERSION`, plafonné à 255 : `0.7.1d3`.
- Le message long de `'vers'` 1, celui que montre « Get Info » : `0.7.1d3 (ec5a6a5), © 2026 Jonathan Pepin, GPL-3.0`. Hash court de git, suivi de `-dirty` si les sources livrées (`src`, `external`, `patches`, `CMakeLists.txt`, scripts de construction) diffèrent du commit.
- Changer `MAMBA_VERSION` dans un commit à part, au moment où une disquette est donnée à essayer : le message de commit dit pourquoi (`y` ou `z`).
- Une version distribuée se vérifie dans « Get Info » du Finder, sous System 6, avant d'être annoncée.
