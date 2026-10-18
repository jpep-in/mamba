# BN-01 · Banc Snow et diagnostic MambaTest

[English](../../en/notes/bn-01-snow-bench-and-diagnostic.md)

Choix du banc d'émulation et premier lancement de l'application de diagnostic. Statut : exécuté en émulation.

**Banc retenu : Snow v1.5.0**, piloté sans fenêtre par [snow-runner](../../../tools/snow-runner/README.md), un exécutant fondé sur `snow_core`. Raisons : Plus, SE et SE/30 émulés au niveau matériel, erreurs d'adresse du 68000 émulées (absentes, d'après ses sources, de Mini vMac), carte DaynaPORT en NAT avec capture pcap, port série lisible par l'hôte, historique des traps, breakpoints et sauvegardes d'état. Constaté le 16 octobre 2026 : ROM Plus v3 et System 6.0.8 démarrent jusqu'au Finder sans intervention, environ 9 fois plus vite qu'un Plus réel. Restent à établir : System 6.0.7, SE/30, RAM émulée, sortie de l'application de test par le port série, MacTCP sur DaynaPORT et transfert vers le matériel. Mini vMac reste un secours sans réseau ; QEMU `q800` est réservé aux essais System 7.

**Diagnostic MambaTest, constaté le 16 octobre 2026 sous Snow.** Le squelette CMake (`CMakeLists.txt`, presets partagés, preset local non suivi) produit `MambaTest` ; [scripts/snow-bench.sh](../../../scripts/snow-bench.sh) l'installe comme Finder d'une copie de l'image de base, démarre le Mac sans fenêtre et lit son rapport sur le port modem. Un essai complet prend environ 1,2 s. Sur Plus et SE avec `boot608.hda` : `SysEnvirons` annonce le système `$0607` bien que le volume se nomme « System 6.0.8 » ; RAM de 4 Mo ; `BufPtr` abaissé à `$3F7E82`, soit environ 33 Ko réservés en haut de mémoire au démarrage ; **`ToExtFS` déjà non nul (`$3F8482`), dans cette zone réservée**, avec `.AFPTranslator` parmi les drivers, ce qui désigne AppleShare sans le prouver ; system heap libre de 16 à 19 Ko seulement ; `FSFCBLen` = 94. Conséquences : Mamba devra se chaîner à un `ToExtFS` existant, et son code résident ne tiendra pas dans le system heap sans l'agrandir ; la réservation en haut de mémoire est une piste à évaluer. Le rapport s'écrit sur le port série plutôt que dans une fenêtre, écart assumé par rapport à la case « fenêtre minimale », qui reste ouverte avec la validation 6.0.7.

## Révisions

| Date | Révision |
| --- | --- |
| 16 octobre 2026 | Rédaction. |
| 18 octobre 2026 | Classement par sujet sous le code BN-01 ; liens et noms de fichiers mis à jour. |
