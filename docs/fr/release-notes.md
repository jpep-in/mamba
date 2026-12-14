# Notes de version

[English](../en/release-notes.md)

Chaque version publiée de Mamba a sa section, du plus récent au plus ancien. Les archives se téléchargent depuis la page [Releases](https://github.com/jpep-in/mamba/releases) du dépôt ; la [procédure de publication](contributing/release.md) décrit leur contenu et les essais joués avant publication.

## 0.7.0 — 14 décembre 2026

Première version publiée. Mamba est en développement : le volume est en **lecture seule**, et la plupart des résultats viennent de l'émulation, sous Snow.

- Un partage SMB2/3, de Samba ou du partage de fichiers de macOS, se monte depuis le Chooser comme un volume du Finder, sous System 6.0.8, 6.0.7 et 7.0.1, et sous 7.5.3 avec Open Transport. Le Finder en ouvre les dossiers, et les applications y lisent leurs documents.
- L'entrée du Chooser cherche les serveurs du réseau (Bonjour, NetBIOS), garde les serveurs déjà employés, présente les partages, et « Other… » ouvre le dialogue de connexion.
- Les Finder Info et les resource forks sont lus sur le serveur, rangés par `vfs_fruit` dans des flux nommés ou des fichiers AppleDouble.
- Sous System 7, le volume et les dialogues du Chooser portent l'icône de Mamba en couleur.
- La perte du réseau, le démontage et la libération de la mémoire sont pris en charge.
- Sur une SE/30 réelle, reliée en Wi-Fi par une BlueSCSI qui émule une carte DaynaPORT, la recherche des serveurs, la connexion, le montage et la copie d'un gros fichier ont abouti. Sur un Plus réel, MacTCP manque encore de place à sa première ouverture.
- L'installeur complet installe Mamba, MacTCP, AppleTalk, EtherTalk, le driver DaynaPORT et Wi-Fi DA.

Limites : pas d'écriture ; aucun NAS essayé ; essais sur matériel limités à la SE/30.
