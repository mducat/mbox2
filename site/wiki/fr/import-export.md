---
title: Importer et exporter
description: Fichiers MIDI, WAV et MusicXML, tablature, et ce que chacun contient.
source: 4b7604aa50bb
---

Tout est dans le bouton **MIDI…** de l'[onglet Composition](composition.md), sauf indication contraire. Pour déposer du MIDI directement sur une piste, voir [Glisser le MIDI vers une piste](daw.md#glisser-le-midi-vers-une-piste).

| Tu veux | Utilise |
|---|---|
| Étudier un morceau existant | *Importer un fichier MIDI…* |
| Les notes dans un DAW | *Exporter la composition en MIDI…*, ou glisse le bouton |
| Le son | *Exporter l'audio en WAV…* |
| Une partition pour MuseScore, Dorico, Finale ou Sibelius | *Exporter la partition en MusicXML…* |
| Les diagrammes d'accords et la tablature | *Exporter les diagrammes et la tablature* |
| Les accords d'un enregistrement | l'onglet [Analyse audio](audio-analysis.md) |
| Un tempérament | le bouton **Scala** de l'en-tête : voir [Fichiers Scala](tunings.md#fichiers-scala) |
| Une vidéo | l'onglet [Vidéo](video.md) |

## MIDI

L'import trouve les accords, la mélodie, la basse et la tonalité du fichier, au rythme harmonique que tu choisis, et nomme les progressions célèbres qu'il reconnaît. L'export écrit une piste par ligne, plus les voix de l'onglet Rythmes envoyées à la composition. Dans les autres tempéraments, les deux suivent les réglages du [MIDI microtonal](microtonal-midi.md).

## WAV

Le fichier est le morceau entier tel que Play le joue : accords avec leur accompagnement, basse, mélodie, voix rythmiques et reprises, avec le son choisi (le piano s'il est muet). Les notes sont synthétisées à leur fréquence exacte dans le tempérament courant.

Il est en mono, 24 bits, à la fréquence d'échantillonnage de la session, et se termine quand la dernière note s'est éteinte. Si le mixage dépasse -1 dBFS, tout le morceau est baissé, et l'export dit de combien. Le rendu se fait en tâche de fond et s'annule depuis le même menu.

## MusicXML

- **Parties :** la mélodie s'il y en a une, les accords sur une grande portée de piano, et la basse s'il y en a une.
- **Accords :** chacun a son symbole, tel que tu l'as tapé le cas échéant, et son chiffre romain sous la portée.
- **Forme :** un repère au début de chaque section, une double barre avant elle, et des barres de reprise.
- **Orthographe :** les notes des accords comme dans l'accord (Cb dans Db7), les autres par leur degré dans la tonalité.
- **Tempéraments :** en 19 ou 31-TET, chaque note est écrite par la note 12-TET la plus proche, ou avec une altération de quart de ton, l'écart en cents sous la mélodie et la basse. MuseScore ne lit pas les altérations décimales ; la case **MusicXML : hauteurs exactes** les écrit quand même, pour Dorico ou Finale.

Les voix de l'onglet Rythmes ne sont pas dans la partition ; l'export MIDI les contient. Un polyaccord garde toutes ses notes, mais seul son accord du bas a un symbole.
