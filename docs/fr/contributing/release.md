# Publier une version

[English](../../en/contributing/release.md)

Une version de Mamba se publie sur GitHub par [release.sh](../../../scripts/release.sh). Le script construit depuis `main`, joue les essais de publication, prépare deux archives et les notes de version, puis pose le tag, pousse et crée la release. Les binaires ne sont jamais versés dans Git : ils ne sont joints qu'à la release.

## Numéro de version

Le numéro suit la règle des versions ([versioning.md](../../../.claude/rules/versioning.md)) : une seule source, la ligne `set(MAMBA_VERSION x.y.zS)` de `CMakeLists.txt`, dont dérivent la ressource `'vers'` 1, que montre « Get Info », et le « Lisez-moi » de la disquette. `S` est la lettre du stade : `d` pour le développement, `a` pour une alpha, `b` pour une bêta, rien pour une version finale. Le format `'vers'` borne le numéro : majeur de 0 à 99, mineur et correctif de 0 à 9 ; le numéro de préversion, en BCD, va jusqu'à 99. Le code de pays est celui de la France.

Entre deux publications, la ligne porte le stade `d`. Le commit de publication la change, avec les notes de version. `scripts/release.sh 0.7.0` publie la version finale `0.7.0`, sous le tag `v0.7.0` ; son message long garde le hash du commit, `0.7.0 (ec5a6a5)`. Avec un stade, le numéro de préversion, qui compte les commits depuis ce changement, ce commit compris, vaut 1 : `scripts/release.sh 0.7.1b` publie `0.7.1b1`, marquée « pre-release » sur GitHub. Après la publication, un commit à part repasse la ligne au stade `d` : correctif suivant après une version finale (`0.7.1d`), même numéro après une alpha ou une bêta.

## Prérequis

- La toolchain Retro68 et l'installeur complet configurés ([Construction](build.md)) : `MAKEINSTALLER_TOOLS` et le dossier `installer-kit/`.
- Les images, ROM et PRAM du banc ([Banc d'essai](test-bench.md)), et Podman pour le Samba témoin.
- Le CLI GitHub, `gh`, auquel le mainteneur s'est connecté lui-même par `gh auth login`.
- Une section `## Prochaine version` en tête des notes de version, en français et en anglais ([Notes de version](../release-notes.md)), qui décrit les changements depuis la version précédente.

## Vérification sans publication

```bash
scripts/release.sh --check
```

Le script construit `HEAD`, joue les essais, prépare les archives et les notes dans `build/release/VERSION/`, et ne publie rien. Il exige un arbre de travail propre, sur `main`, et aucun émulateur en cours.

## Publication

```bash
scripts/release.sh 0.7.0
```

Dans l'ordre :

1. **Conditions** : branche `main`, arbre propre, `main` identique à `origin/main`, `gh` connecté, tag libre, ligne `MAMBA_VERSION` différente de la version demandée, sections « Prochaine version » présentes.
2. **Commit de publication** `release: 0.7.0` : la ligne `MAMBA_VERSION`, et les sections « Prochaine version » renommées par le numéro et la date. `scripts/check-docs.py` doit passer.
3. **Construction** de toutes les cibles, installeur complet compris. Le script s'arrête si l'installeur n'a pas été reconstruit, si la version porte `-dirty` ou si elle diffère de celle attendue.
4. **Essais**, dont chacun doit passer sans échec ; les journaux restent dans `build/release/VERSION/tests/`.
5. **Archives et notes**.
6. **Tag** annoté `v0.7.0`, **poussée** de `main` et du tag, **release** créée par `gh release create` avec les deux archives.

Si une étape échoue après le commit de publication, rien n'a été poussé : le script rappelle la commande qui annule ce commit local.

## Essais de publication

| Essai | Commande | Attendu |
| --- | --- | --- |
| Tests sur l'hôte | `tests/host/run.sh` | code de sortie 0 |
| Matrice des systèmes | `scripts/snow-matrix.sh` | six cases sans échec |
| Banc réseau, Plus, 6.0.8, profil de diagnostic | `scripts/network-bench.sh` | aucun échec |
| Banc réseau, Plus, 6.0.8, profil de production | `MAMBA_INIT=build/retro68/Mamba.bin scripts/network-bench.sh` | aucun échec |
| Banc réseau, SE/30, 7.0.1 | `MAMBA_MACHINE=SE30` avec l'image et la PRAM de 7.0.1 | aucun échec |

Ces essais sont exécutés en émulation. Ils ne couvrent ni l'installeur complet, dont l'installation se vérifie à la main ([NT-06](../notes/nt-06-installing-the-network-stack.md)), ni le rendu en couleur sur le LC ([FN-07](../notes/fn-07-volume-colour-icon.md)), ni le matériel. Avant d'annoncer une version, la règle des versions demande de vérifier « Get Info » sous System 6.

## Archives

| Archive | Contenu |
| --- | --- |
| `mamba-VERSION-floppy.zip` | `Mamba.dsk`, la disquette de distribution de 800 Ko : le fichier « Mamba » et le « Lisez-moi » |
| `mamba-VERSION-installer-and-binaries.zip` | `MambaInstaller.hda`, l'installeur complet ; `Mamba.bin` ; l'extension de diagnostic `MambaTrace.bin` et l'entrée du Chooser seule `MambaChooser.bin` ; MambaTest en `.bin` et `.dsk` ; la licence et un `README.txt` |

L'installeur complet contient des logiciels de tiers : l'Installer, MacTCP, AppleTalk et EtherTalk d'Apple, le driver DaynaPORT de Dayna, et Wi-Fi DA sous licence ISC. Ils restent la propriété de leurs auteurs ; leur présence dans la release relève de la décision du mainteneur.

Les notes de la release reprennent la section de la version dans les deux langues, puis la liste des archives avec leur empreinte SHA-256.
