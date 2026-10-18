# FN-02 · Démontage depuis le Finder : `Eject` avant `UnmountVol`

[English](../../en/notes/fn-02-eject-before-unmountvol.md)

Banc : Snow v1.5.0, Macintosh Plus, 4 Mo, System 6.0.8, vrai Finder. Statut : exécuté en émulation.

Constaté sous Snow, le 17 octobre 2026 (Plus, System 6.0.8). Quand on glisse le volume à la corbeille, le Finder :
1. ferme le Desktop ;
2. appelle **`Eject`** (A017) ;
3. démonte (`UnmountVol`), seulement si `Eject` a réussi.

Les deux volumes de Mamba rendaient `paramErr` à `Eject` : le Finder rouvrait le Desktop et gardait le volume. `Eject` et `Offline` réussissent maintenant sans rien changer. Il n'y a rien à éjecter, et le volume reste monté et en ligne jusqu'à `UnmountVol`.

Commande : `MAMBA_REMOVE=AppleShare MAMBA_EXTENSIONS=build/retro68/MambaTrace.bin MAMBA_SECONDS=40 scripts/snow-bench.sh --finder --drag 470,100,470,305,26000 --dump-deref 3F2,-4,41D0`. Le journal montre `Eject` 0 puis `UnmountVol` 0, et « Mamba » disparaît du bureau. MambaTest contrôle que `Eject` réussit et laisse le volume monté.

Pour lire le journal décodé avec `grep`, poser `LC_ALL=C` : les noms MacRoman ne sont pas de l'UTF-8.

## Révisions

| Date | Révision |
| --- | --- |
| 17 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code FN-02 ; liens et noms de fichiers mis à jour. |
