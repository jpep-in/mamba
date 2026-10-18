# Mamba — consignes pour les agents

@/Users/john/.codex/RTK.md

Mamba est un client SMB2/3 natif pour le Macintosh classique : une extension System 6, en C avec Retro68 et CMake, qui monte un partage comme un véritable volume du Finder. Cibles : Macintosh Plus (68000, 8 MHz) et SE/30 sous System 6.0.8 ; 6.0.7 et 7.0.1 servent de contrôle.

## Priorités

Intégrité des données et du système, puis compatibilité System 6, puis réactivité et mémoire, puis fonctionnalités, puis style moderne. Le livrable est un volume que le Finder affiche et qu'une application tierce lit : un hook appelé ou une fenêtre de diagnostic ne le prouvent pas.

## Établir un résultat

- Tout résultat porte son degré de certitude : constaté dans les sources, proposé, compilé, exécuté en émulation, validé sur matériel. Ce qui n'a pas été exécuté est dit.
- Une décision d'architecture expose d'abord le problème, les sources, les hypothèses et l'expérience qui tranchera.
- Une case de la roadmap n'est cochée qu'avec un lien vers sa preuve.
- Le code et sa documentation changent ensemble.

## Interdits

- Aucun push, aucune publication, aucun ajout de remote sans instruction explicite ; commits locaux ciblés seulement quand la demande le prévoit.
- Ne jamais modifier une image disque ouverte par un émulateur. ROM et images système restent hors Git.
- Aucun mot de passe, secret de session ou hachage d'authentification dans le dépôt ou un journal.
- Aucune ligne reprise des sources ROM ou des en-têtes d'Apple. Demander avant de cloner une source d'étude dans `reference/`.
- Préserver les changements de l'utilisateur, le brief et la licence ; inspecter l'état Git avant de modifier.

## Langues

Code, identifiants, commentaires, scripts et messages des programmes en anglais. Documentation en français et en anglais. Termes techniques d'Apple tels qu'Inside Macintosh les emploie, sans traduction maison ni terme étranger à ce vocabulaire.

## Où trouver le reste

- État, prochaines étapes, décisions en attente : [roadmap](docs/fr/roadmap.md). Documentation : [index](docs/fr/README.md).
- Règles par domaine, à lire avant de travailler dans les fichiers concernés : `.claude/rules/` (C et ABI 68000, File Manager, transport et SMB, composants tiers, construction et essais, documentation).
- Procédures : `.claude/skills/` (`doc-note` pour une note, `doc-page` pour une page, `test-run` pour un essai sous Snow).
- Contrôle de la documentation : `python3 -I scripts/check-docs.py`, lancé par les hooks de `.claude/settings.json` après chaque écriture, en fin de tour et avant chaque commit.
- Les commandes shell sont préfixées par `rtk`, selon la consigne importée en tête.
