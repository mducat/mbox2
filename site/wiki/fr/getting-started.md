---
title: Premiers pas
description: Installer Music Box 2, se repérer dans les onglets et écrire une première progression.
source: 7e34511de92e
---

## Installer

1. Télécharge le dernier `MusicBox2-…-Windows-x64.zip` sur la [page des releases](https://github.com/mducat/mbox2/releases/latest) et décompresse-le. Il contient l'application et le plugin VST3.
2. Lance `Music Box 2.exe`. Le logiciel n'est pas encore signé, donc Windows affiche un avertissement la première fois : clique sur *Informations complémentaires*, puis *Exécuter quand même*.
3. Pour l'utiliser dans un DAW, copie `Music Box 2.vst3` dans `C:\Program Files\Common Files\VST3\`. La page [Dans ton DAW](daw.md) explique la suite, avec FL Studio comme exemple.

L'application et le plugin sont le même logiciel. L'application est pratique pour composer sans DAW, ou pour essayer avec un clavier MIDI (*Options → Audio/MIDI settings*).

## Une première progression

1. Dans l'en-tête, choisis une tonalité.
2. Ouvre **Composer → Composition**, puis la section **Générer une grille**. Choisis un style et clique sur une grille pour l'entendre ; un double-clic l'écrit.
3. Clique sur un accord de la portée pour le sélectionner, puis ouvre **Prochain accord** ou **Réharmoniser** pour voir ce qui pourrait aller là.
4. Ouvre **Harmonie → Carte tonale** et clique sur **Analyse** pour voir le chemin de tes accords.
5. Glisse le bouton **MIDI…** sur une piste de ton DAW, ou clique dessus pour exporter.

Chaque étape s'annule avec Ctrl+Z.

## Les onglets

Les onglets sont rangés en cinq groupes. La première ligne sous l'en-tête choisit le groupe, la seconde l'onglet.

| Groupe | Onglets |
|---|---|
| **Composer** | [Projet](projects.md), [Composition](composition.md), [Blocs mélodiques](melody.md#blocs-melodiques), [Harmonisation](melody.md#harmoniser-une-melodie), [Contrepoint](practice.md#contrepoint-par-especes), [Rythmes](rhythms.md) |
| **Harmonie** | [Carte tonale](harmony-maps.md#carte-tonale), [Cercle des quintes](harmony-maps.md#cercle-des-quintes), [Tonnetz](harmony-maps.md#tonnetz), [Espace des accords 3D](harmony-maps.md#espace-des-accords-3d) |
| **Gammes et tempéraments** | [Modes et gammes](scales.md), [Tempéraments](tunings.md), [Spectre harmonique](timbre.md#spectre-harmonique), [Dissonance](timbre.md#dissonance-et-timbre) |
| **Analyser** | [Statistiques](analysis.md#statistiques), [Ensembles (Forte)](analysis.md#ensembles-de-notes), [Matrice sérielle](analysis.md#matrice-serielle), [Analyse audio](audio-analysis.md), [Vidéo](video.md) |
| **Pratiquer** | [Piano / guitare](practice.md#piano-et-guitare), [Oreille](practice.md#entrainement-de-loreille), [Lecture](practice.md#lecture), [Entraînement](practice.md#entrainement-au-piano) |

Chaque groupe retient son dernier onglet, et tous les onglets travaillent sur le même morceau : change la tonalité, le tempérament ou l'accord sélectionné dans l'un, les autres suivent. Dans une fenêtre étroite, certains boutons ne gardent que leur icône ; l'info-bulle donne toujours leur nom.

## Un onglet dans sa propre fenêtre

Fais un **clic droit** sur un onglet et choisis **Ouvrir dans sa propre fenêtre**, ou tire-le hors de la barre et lâche-le là où la fenêtre doit s'ouvrir. Elle peut aller sur un autre écran : par exemple, garde la **Carte tonale** en **Analyse** d'un côté, qui suit les accords que tu écris dans **Composition** de l'autre.

- L'onglet garde son nom dans la barre, avec une petite flèche. Un clic ramène sa fenêtre devant ; un clic droit permet de le remettre en place, ou de remettre tous les onglets.
- Fermer la fenêtre remet l'onglet en place, comme tu l'as laissé. Un onglet est à un seul endroit à la fois, et il en reste toujours au moins un dans la fenêtre principale.
- Toutes les fenêtres travaillent sur le même morceau et la même tonalité. Ctrl+Z marche dans chacune.
- Les fenêtres et leur position reviennent au redémarrage de l'application, ou avec le projet de ton DAW. Elles ne font pas partie d'un fichier `.mbox2`.

## Annuler et rétablir

Les flèches ↶ ↷ de l'en-tête, **Ctrl+Z** et **Ctrl+Y** (ou **Ctrl+Maj+Z** ; Cmd sur macOS) annulent et rétablissent toute modification du morceau, quel que soit l'onglet qui l'a faite. Un **clic droit** sur une flèche liste les étapes, pour en remonter plusieurs d'un coup.

Un glisser compte pour une seule étape, tout comme une action qui change plusieurs choses à la fois, par exemple écrire une mélodie générée ou changer de tempérament. L'historique repart de zéro à l'ouverture d'un projet. Les exercices des onglets de pratique, les réglages de la sortie MIDI, l'accord sélectionné et les noms de notes n'en font pas partie.

## Le son

Le sélecteur **Son : piano / guitare / muet** est commun à tous les onglets et enregistré avec le projet. Les deux instruments sont calculés, sans échantillons : chaque partiel a son niveau et sa durée, comme sur une vraie corde, et chaque note sonne à sa fréquence exacte dans le tempérament courant.

## Langue et noms de notes

L'interface existe en français, anglais, allemand, espagnol, italien, portugais et polonais. Elle suit la langue de ton système, ou l'anglais si celle-ci n'est pas traduite ; **Fichier → Langue** en choisit une autre. Ce choix est propre à l'ordinateur, pas au projet.

Les noms de notes ont leur propre réglage dans l'en-tête : C D E ou Do Ré Mi. En allemand et en polonais aussi, si s'écrit B et si bémol Bb, et non H et B.
