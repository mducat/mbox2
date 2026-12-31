---
title: Getting started
description: Install Music Box 2, find your way around the tabs, and write a first progression.
---

## Install

1. Download the latest `MusicBox2-…-Windows-x64.zip` from the [releases page](https://github.com/mducat/mbox2/releases/latest) and unzip it. It holds the application and the VST3 plugin.
2. Start `Music Box 2.exe`. The software is not signed yet, so Windows shows a warning the first time: click *More info*, then *Run anyway*.
3. To use it inside a DAW, copy `Music Box 2.vst3` to `C:\Program Files\Common Files\VST3\`. [In your DAW](daw.md) explains the rest, with FL Studio as the example.

The application and the plugin are the same software. The application is handy for composing without a DAW, or for trying things with a MIDI keyboard (*Options → Audio/MIDI settings*).

## A first progression

1. In the header, choose a key.
2. Open **Compose → Composition**, then the section **Generate a chord chart**. Pick a style and click a chart to hear it; double-click to write it.
3. Click a chord on the staff to select it, and open **Next chord** or **Reharmonise** to see what else could go there.
4. Open **Harmony → Tonal map** and click **Analysis** to see the path your chords take.
5. Drag the **MIDI…** button to a track of your DAW, or click it to export.

Every step can be undone with Ctrl+Z.

## The tabs

The tabs are in five groups. The first line under the header chooses the group, the second line its tabs.

| Group | Tabs |
|---|---|
| **Compose** | [Project](projects.md), [Composition](composition.md), [Melodic blocks](melody.md#melodic-blocks), [Harmonisation](melody.md#harmonise-a-melody), [Counterpoint](practice.md#species-counterpoint), [Rhythms](rhythms.md) |
| **Harmony** | [Tonal map](harmony-maps.md#tonal-map), [Circle of fifths](harmony-maps.md#circle-of-fifths), [Tonnetz](harmony-maps.md#tonnetz), [3D chord space](harmony-maps.md#3d-chord-space) |
| **Scales and tunings** | [Modes and scales](scales.md), [Tunings](tunings.md), [Harmonic spectrum](timbre.md#harmonic-spectrum), [Dissonance](timbre.md#dissonance-and-timbre) |
| **Analyse** | [Statistics](analysis.md#statistics), [Sets (Forte)](analysis.md#pitch-class-sets), [Tone-row matrix](analysis.md#tone-row-matrix), [Audio analysis](audio-analysis.md), [Video](video.md) |
| **Practise** | [Piano / guitar](practice.md#piano-and-guitar), [Ear](practice.md#ear-training), [Sight-reading](practice.md#sight-reading), [Learn a piece](practice.md#learn-a-piece) |

Each group remembers its last tab, and all the tabs work on the same piece: change the key, the tuning or the selected chord in one and the others follow. In a narrow window some buttons keep only their icon; the tooltip still gives the name.

## A tab in its own window

**Right-click** a tab and choose **Open in its own window**, or drag it out of the bar and drop it where the window should open. The window can go to another screen: for instance, keep **Tonal map** in **Analysis** on one side, following the chords you write in **Composition** on the other.

- The tab keeps its name in the bar, with a small arrow. Click it to bring its window to the front; right-click it to put it back, or to put back every tab.
- Closing the window puts the tab back as you left it. A tab is in one place at a time, and at least one stays in the main window.
- All the windows work on the same piece and the same key. Ctrl+Z works in each of them.
- The windows and their positions come back when the application starts again, or with the project of your DAW. They are not part of a `.mbox2` file.

## Undo and redo

The arrows ↶ ↷ in the header, **Ctrl+Z** and **Ctrl+Y** (or **Ctrl+Shift+Z**; Cmd on macOS) undo and redo any change to the piece, whichever tab made it. **Right-click** an arrow to list the steps and go back several at once.

A drag counts as one step, and so does an action that changes several things together, such as writing a generated melody or changing the tuning. The history starts afresh when a project is opened. The exercises of the practice tabs, the MIDI output settings, the selected chord and the note names are not part of it.

## Sound

The selector **Sound: piano / guitar / muted** is shared by all the tabs and saved with the project. The two instruments are computed, not sampled: each partial has its own level and length, as on a real string, and every note sounds at its exact frequency in the current tuning.

## Language and note names

The interface exists in English, French, German, Spanish, Italian, Portuguese and Polish. It follows the language of your system, or English if that one is not translated; **File → Language** picks another. The choice belongs to the computer, not to the project.

Note names have their own setting in the header: C D E or Do Re Mi. In German and Polish too, B is the seventh note of C major and Bb the one below, not H and B.
