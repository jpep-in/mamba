---
paths:
  - "CMakeLists.txt"
  - "scripts/make-version.py"
  - "scripts/make-disk.py"
  - "src/**/*.r"
  - "src/disk/**"
---

# Versions

- Une seule source : `set(MAMBA_VERSION x.y.zS)` dans `CMakeLists.txt`, seule sur sa ligne, où `S` est la lettre du stade. La ressource `'vers'` 1 des fichiers livrés, le « Lisez-moi » et la disquette en dérivent ([make-version.py](../../scripts/make-version.py)) ; aucun numéro écrit à la main ailleurs.
- `x.y.z`, contraint par le format `'vers'` (majeur 0 à 99, mineur et correctif 0 à 9) :
  - `x` reste 0 jusqu'à une version jugée utilisable par d'autres que l'auteur ;
  - `y` suit le dernier jalon livré de la roadmap (0.7 après M7) ;
  - `z` avance pour chaque correction distribuée sur disquette ; il revient à 0 quand `y` change.
- Stade : `d` (développement, `$20`) entre deux publications ; une version publiée est finale, sans lettre (`$80`) et sans numéro de préversion, ou, au besoin, alpha (`a`, `$40`) ou bêta (`b`, `$60`). Le message long d'une version finale garde le hash du commit : `0.7.0 (ec5a6a5)`.
- Le numéro de préversion compte les commits depuis le dernier changement de la ligne `MAMBA_VERSION`, ce commit compris : le commit de publication vaut 1 (`0.7.1b1`), les commits suivants 2, 3… Il s'écrit en BCD dans `'vers'`, comme les autres chiffres : 99 au plus.
- Code de pays de `'vers'` : 1, France.
- Le message long de `'vers'` 1, celui que montre « Get Info » : `0.7.0 (ec5a6a5), © 2026 Jonathan Pepin, GPL-3.0`. Hash court de git, suivi de `-dirty` si les sources livrées (`src`, `external`, `patches`, `CMakeLists.txt`, scripts de construction) diffèrent du commit.
- `MAMBA_VERSION` ne change que dans le commit de publication, écrit par [release.sh](../../scripts/release.sh) ([Publier une version](../../docs/fr/contributing/release.md)) ; juste après, un commit à part repasse la ligne au stade `d` : même `x.y.z` après une alpha ou une bêta, correctif suivant après une version finale (`0.7.0` puis `0.7.1d`).
- Une version distribuée se vérifie dans « Get Info » du Finder, sous System 6, avant d'être annoncée.
