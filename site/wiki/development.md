---
title: Development
description: "How the code is laid out, and how to add a tab, a text, a piece or a video pattern."
---

To install the tools, compile and run the tests, see the [README](https://github.com/mducat/mbox2#build). This page is about working in the code.

## Layout

| Folder | Contents |
|---|---|
| `core/` | the music: a pure C++20 library, with no JUCE and no interface, tested on its own |
| `video/` | the video renderer, without JUCE, and its command-line tool |
| `plugin/` | the JUCE shell: MIDI, saved state, sound output and interface |
| `benchmark/` | chord recognition measured on real recordings |
| `site/` | musicbox2.com, and this wiki |
| `tools/` | release and translation scripts |

All the musical logic lives in `core/`, so it can be tested without a DAW. Its headers, under `core/include/mbox/`, each open with a comment that explains them:

| Folder | Contents |
|---|---|
| `theory/` | tunings, scales, chords, suggestions, voice leading, form, exercises |
| `analysis/` | partials, roughness, dissonance curves, transcription of recordings |
| `instrument/` | keyboard, fretboard, fingerings |
| `sound/` | piano, guitar and percussion synthesis, offline render, transport follower |
| `midi/` | microtonal MIDI output |
| `rhythm/` | meters, Euclidean rhythms, claves, syncopation |
| `notation/` | MusicXML, chord sheets, tablature reader |
| `geometry/` | the space of three-note chords |
| `i18n/` | current language and translations |

In `plugin/Source/`, `state/` holds the state shared by the tabs and the saved projects, `sound/` plays the notes and follows the DAW, and `widgets/` has the tabs.

## Any number of notes per octave

Nothing assumes 12 notes. A `PitchClass` is a step `0..N-1` of an octave divided into N: `PitchClass (6, 19)` is E in 19-TET. N is 12 by default. Scales and chords are defined in semitones and realised on the nearest step of any N, as in `Scale (PitchClass (0, 31), scales::major)`, or defined directly in their own N, as in `ChordQuality { "Neutral", "n", kNeutral, 24 }`.

`Tuning` says how the steps sound: an equal division, `Tuning::equal (19)`, or a table of cents. Note numbers extend the MIDI convention, `octave * N + step`, with middle C at `5 * N`.

## Add a tab

1. Create `plugin/Source/widgets/MyWidget.{h,cpp}`, deriving from `mbox::Widget`. It gives access to `state`, the shared `AppState`, and repaints on every change. New `.cpp` files are compiled automatically.
2. Add a line to the list in `WidgetRegistry.cpp`, with its group: `compose`, `harmony`, `scales`, `analyse` or `practice`.

`AppState` holds the tuning, the key, the progression with its selected chord, and the active notes. It tells its listeners what changed with a mask. To make several changes undo in one step, use `AppState::NamedUndoStep`.

## Add or translate a text

Translations are compiled into the program (`core/src/i18n/`). The French text written in the code is the key.

- **Write a text:** `tr ("Gamme")` or `trf ("Mesure {0}", n)` in the core, `loc ("Mesure {0}", n)` in the plugin, then its translation in every catalogue (`en.cpp`, `de.cpp`…). When one word has two translations, a context tells them apart: `"Mode@@menu"`.
- **Plurals:** the code chooses between “accord” and “accords”. When a language has more forms, the translation of the plural gives them all: `{0} {0|akord|akordy|akordów}`. So always pass the number, even if the French text does not show it: `loc (" accords", n)`.
- **Check:** `python3 tools/check_translations.py` lists texts that are missing, unused, doubled, or whose `{0}` no longer match. It is part of the tests.
- **Never translate what is saved**, such as identifiers and scale names. Translate it when it is displayed.

## Change what is saved

Every older save must still open. The steps to follow are in `plugin/Source/state/StateFormat.h`, and the tests open real saves of older versions (`plugin/tests/saves/`).

## Add a piece to the library

Only add works in the public domain (authors dead for more than 70 years, or traditional tunes without a known author), written out here and not copied from a modern edition.

A piece is an entry of `core/src/PieceLibrary.cpp`: chords, melody, bass, then `texture`, the other notes as the composer placed them. `~` after a length rolls the chord, `%` plays it as a tremolo. Always compare voicings, grace notes and octaves with a score. The tests check the bars, and that the notes go with the chords.

## Video patterns and effects

A pattern is a drawing function and a line in the list of `video/src/Motifs.cpp`, with its settings (identifier, name, bounds, default). The tab, the saves and the tests follow. An effect is added the same way in `video/src/Effects.cpp`, at the end of its list.

`mbox_render_video` tries them without the plugin:

```
mbox_render_video sound.wav video.mp4 --motif spiral --size 1080x1920 --fps 60
mbox_render_video sound.wav image.ppm --motif spiral --at 12.5
mbox_render_video sound.wav video.mp4 --motif knot --set loops=2 --effect kaleidoscope=8 --effect grain=0.4
```

## Change this wiki

The pages are Markdown files: in English in `site/wiki/`, in French in `site/wiki/fr/`. Change a page in both languages, then `python site/build_wiki.py` writes the HTML to commit. The [guide of the site](https://github.com/mducat/mbox2/blob/main/site/README.md) has the details.
