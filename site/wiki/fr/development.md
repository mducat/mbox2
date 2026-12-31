---
title: Développement
description: "Comment le code est rangé, et comment ajouter un onglet, un texte, un morceau ou un motif vidéo."
source: 8b2b775a4489
---

Pour installer les outils, compiler et lancer les tests, voir le [README](https://github.com/mducat/mbox2#build). Cette page parle du travail dans le code.

## Organisation

| Dossier | Contenu |
|---|---|
| `core/` | la musique : une bibliothèque C++20 pure, sans JUCE ni interface, testée seule |
| `video/` | le rendu vidéo, sans JUCE, et son outil en ligne de commande |
| `plugin/` | l'enveloppe JUCE : MIDI, état enregistré, sortie audio et interface |
| `benchmark/` | la reconnaissance d'accords mesurée sur de vrais enregistrements |
| `site/` | musicbox2.com, et ce wiki |
| `tools/` | les scripts de release et de traduction |

Toute la logique musicale vit dans `core/`, donc elle se teste sans DAW. Ses en-têtes, sous `core/include/mbox/`, s'ouvrent chacun sur un commentaire qui les explique :

| Dossier | Contenu |
|---|---|
| `theory/` | tempéraments, gammes, accords, suggestions, conduite des voix, forme, exercices |
| `analysis/` | partiels, rugosité, courbes de dissonance, transcription d'enregistrements |
| `instrument/` | clavier, manche, doigtés |
| `sound/` | synthèse du piano, de la guitare et des percussions, rendu hors ligne, suivi du transport |
| `midi/` | sortie MIDI microtonale |
| `rhythm/` | mesures, rythmes euclidiens, claves, syncope |
| `notation/` | MusicXML, fiches d'accords, lecture de tablature |
| `geometry/` | l'espace des accords de trois notes |
| `i18n/` | langue courante et traductions |

Dans `plugin/Source/`, `state/` contient l'état partagé par les onglets et les projets enregistrés, `sound/` joue les notes et suit le DAW, et `widgets/` a les onglets.

## N'importe quel nombre de notes par octave

Rien ne suppose 12 notes. Une `PitchClass` est un pas `0..N-1` d'une octave divisée en N : `PitchClass (6, 19)` est mi en 19-TET. N vaut 12 par défaut. Les gammes et les accords sont définis en demi-tons et réalisés au pas le plus proche dans n'importe quel N, comme `Scale (PitchClass (0, 31), scales::major)`, ou définis directement dans leur propre N, comme `ChordQuality { "Neutral", "n", kNeutral, 24 }`.

`Tuning` dit comment sonnent les pas : une division égale, `Tuning::equal (19)`, ou une table de cents. Les numéros de note prolongent la convention MIDI, `octave * N + pas`, avec le do central à `5 * N`.

## Ajouter un onglet

1. Crée `plugin/Source/widgets/MonWidget.{h,cpp}`, qui dérive de `mbox::Widget`. Il donne accès à `state`, l'`AppState` partagé, et se repeint à chaque changement. Les nouveaux `.cpp` sont compilés automatiquement.
2. Ajoute une ligne à la liste de `WidgetRegistry.cpp`, avec son groupe : `compose`, `harmony`, `scales`, `analyse` ou `practice`.

`AppState` contient le tempérament, la tonalité, la progression avec son accord sélectionné, et les notes actives. Il dit à ses listeners ce qui a changé avec un masque. Pour que plusieurs changements s'annulent en une étape, utilise `AppState::NamedUndoStep`.

## Ajouter ou traduire un texte

Les traductions sont compilées dans le programme (`core/src/i18n/`). Le texte français écrit dans le code sert de clé.

- **Écrire un texte :** `tr ("Gamme")` ou `trf ("Mesure {0}", n)` dans le cœur, `loc ("Mesure {0}", n)` dans le plugin, puis sa traduction dans chaque catalogue (`en.cpp`, `de.cpp`…). Quand un mot a deux traductions, un contexte les distingue : `"Mode@@menu"`.
- **Les pluriels :** le code choisit entre « accord » et « accords ». Quand une langue a plus de formes, la traduction du pluriel les donne toutes : `{0} {0|akord|akordy|akordów}`. Passe donc toujours le nombre, même si le texte français ne l'affiche pas : `loc (" accords", n)`.
- **Vérifier :** `python3 tools/check_translations.py` liste les textes manquants, inutiles, en double, ou dont les `{0}` ne correspondent plus. Il fait partie des tests.
- **Ne jamais traduire ce qui est enregistré**, comme les identifiants et les noms de gammes. Traduis-le à l'affichage.

## Changer ce qui est enregistré

Toute ancienne sauvegarde doit encore s'ouvrir. La marche à suivre est dans `plugin/Source/state/StateFormat.h`, et les tests ouvrent de vraies sauvegardes d'anciennes versions (`plugin/tests/saves/`).

## Ajouter un morceau à la bibliothèque

N'ajoute que des œuvres du domaine public (auteurs morts depuis plus de 70 ans, ou airs traditionnels sans auteur connu), notées ici et non recopiées d'une édition moderne.

Un morceau est une entrée de `core/src/PieceLibrary.cpp` : les accords, la mélodie, la basse, puis `texture`, les autres notes telles que le compositeur les a placées. `~` après une durée égrène l'accord, `%` le joue en trémolo. Compare toujours les voicings, les petites notes et les octaves à une partition. Les tests vérifient les mesures, et que les notes vont avec les accords.

## Motifs et effets vidéo

Un motif est une fonction de dessin et une ligne dans la liste de `video/src/Motifs.cpp`, avec ses réglages (identifiant, nom, bornes, valeur de départ). L'onglet, les sauvegardes et les tests suivent. Un effet s'ajoute de même dans `video/src/Effects.cpp`, à la fin de sa liste.

`mbox_render_video` permet de les essayer sans le plugin :

```
mbox_render_video son.wav video.mp4 --motif spiral --size 1080x1920 --fps 60
mbox_render_video son.wav image.ppm --motif spiral --at 12.5
mbox_render_video son.wav video.mp4 --motif knot --set loops=2 --effect kaleidoscope=8 --effect grain=0.4
```

## Modifier ce wiki

Les pages sont des fichiers Markdown : en anglais dans `site/wiki/`, en français dans `site/wiki/fr/`. Une page se change dans les deux langues, puis `python site/build_wiki.py` écrit le HTML à commiter. Le [guide du site](https://github.com/mducat/mbox2/blob/main/site/README.md) donne les détails.
