---
title: Analyse audio
description: Trouver le tempo, les accords, la mélodie, la basse et la tonalité d'un enregistrement, et les reprendre dans ton morceau.
source: b76b93229f80
---

L'onglet **Analyse audio** ouvre un enregistrement avec **Ouvrir un fichier…** ou par glisser-déposer (WAV, AIFF, FLAC, OGG ou MP3, 30 minutes au plus) et trouve, en tâche de fond :

- le **tempo**, les temps et le premier temps des mesures ;
- le **diapason** (A4 = 442 Hz…), compensé ensuite ;
- la **progression d'accords**, avec les renversements. Coche **Septièmes** pour reconnaître 7, maj7, m7, m7b5 et dim7 en plus des triades et des accords sus ;
- la **basse** et la **mélodie**, en notes du tempérament courant ;
- la **tonalité**.

## Lire le résultat

La frise montre les mesures, les accords avec leur chiffrage romain, l'énergie de chaque note, et un piano roll avec la mélodie en bleu et la basse en orange. Molette pour zoomer, glisser pour défiler, clic pour déplacer la tête de lecture, clic sur un accord pour l'entendre.

**Play** joue l'enregistrement. **Accords**, **Mélodie** et **Basse** jouent la transcription, pour comparer à l'oreille.

## S'en servir

- **Importer dans la composition…** remplace la progression ou s'y ajoute, chaque accord avec sa durée et un voicing sur la basse détectée. La tonalité détectée peut être appliquée en même temps, et la mélodie envoyée à l'[Harmonisation](melody.md#harmoniser-une-melodie).
- **Exporter MIDI…** écrit trois pistes (accords, mélodie, basse) calées sur les mesures détectées, avec les notes arrondies en 12-TET.

## À quoi s'attendre

L'analyse fait au mieux. Un mixage dense, des guitares saturées ou beaucoup de batterie amènent des erreurs, et la mélodie est simplement la ligne la plus présente. Tout est calculé dans le tempérament courant, et en changer relance l'analyse.

En 12-TET, les notes sont trouvées par un petit réseau de neurones, un portage en C++ de [Basic Pitch](https://github.com/spotify/basic-pitch) de Spotify, qui démêle bien mieux les mixages denses. La reconnaissance d'accords est mesurée sur de vrais enregistrements : voir le [benchmark](https://github.com/mducat/mbox2/blob/main/benchmark/README.md).
