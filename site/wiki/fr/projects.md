---
title: Projets et sections
description: Les fichiers de projet, les sections écrites à part et le plan du morceau complet.
source: e94c39ee664e
---

## Les fichiers de projet

Le **nom du projet** s'écrit sous le bouton **Fichier**, dans l'en-tête. Il sert aussi de nom de fichier par défaut aux exports.

Le menu **Fichier** enregistre le projet dans un fichier `.mbox2` et le rouvre : *Nouveau projet*, *Ouvrir…*, *Projets récents*, *Enregistrer*, *Enregistrer sous…*. Dans l'application, les raccourcis sont Ctrl+N, Ctrl+O, Ctrl+S et Ctrl+Maj+S (Cmd sur Mac). Le mot « modifié » s'affiche à côté du menu tant que le projet diffère de son fichier, et l'application rouvre au démarrage le travail en cours.

Le fichier contient la musique, les sections, les sons et les réglages vidéo, mais pas la disposition de la fenêtre.

Les anciennes sauvegardes s'ouvrent toujours, fichiers `.mbox2` ou projets d'un DAW, et sont réenregistrées au format actuel. Un fichier venu d'une version plus récente, au format encore inconnu, est refusé avec un message plutôt qu'ouvert à moitié.

## Les espaces de travail

Un projet a plusieurs espaces de travail : le **morceau complet**, et autant de **sections** que tu veux, écrites chacune à part (« Couplet », « Idée du soir »). La liste à droite des onglets montre l'espace ouvert et en change ; tous les onglets travaillent alors dessus.

Chaque espace a sa tonalité, sa mesure, ses accords, ses lignes, sa forme, son accompagnement et ses rythmes. Le tempérament et les blocs mélodiques sont communs au projet.

## L'onglet Projet

Les sections sont à gauche. À droite, le morceau : une frise à l'échelle et un plan. Place une section avec **Placer** ou en la glissant dans le plan, réunis des lignes en groupes (« Première partie »), eux-mêmes imbriquables, et glisse-les pour changer l'ordre. Un clic droit ouvre les autres actions.

- Les sections placées sont **liées**. Modifier une section la change partout où elle est placée, et modifier ses accords dans le morceau modifie la section. **Rendre indépendante** en fait une variante. Si une même action donne des contenus différents à deux placements, le second devient une variante.
- Un **passage libre** contient des accords qui n'appartiennent qu'au morceau, comme une transition. Les accords ajoutés à la fin du morceau y vont. **Transformer en sections** le découpe selon sa forme (A, B, pont…).
- Effacer des accords, ou retirer une ligne du plan, garde la section dans le projet.

Le morceau garde sa propre mesure, son accompagnement et ses rythmes, pris à la première section placée dans un morceau vide.

## Le tempo

Le projet a un tempo, celui du morceau, que ses sections suivent. Changer le tempo dans une section lui donne le sien, qu'elle garde partout où elle est placée : la lecture et les exports changent alors de tempo d'une section à l'autre. Le bouton **Projet**, à côté du tempo, fait suivre à nouveau celui du projet. Quand le plugin suit le DAW, c'est toujours le tempo du DAW.
