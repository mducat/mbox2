---
title: Tunings
description: "Work in 19, 31 or any number of notes: compare tunings, explore just intonation, import Scala files."
---

![The tuning comparison: deviation of each just interval, from 12 to 72 notes per octave](/img/temperaments-en.webp)

The tuning is chosen in the header, and everything follows it: scales, chords, staff, keyboard, guitar neck, analyses and sound. **N-TET** means the octave divided into N equal steps; 12-TET is the usual tuning of the piano. A tuning can also be a table of cents, such as just intonation, a historical temperament or an imported Scala file.

## Compare tunings

The view **Compare** of the **Tunings** tab shows how far each tuning is from the just intervals, from green (in tune) to red (30 cents or more). The **limit** chooses the intervals: 3 (Pythagorean), 5 (just thirds 5/4), 7 (harmonic seventh 7/4), 11 (neutral intervals) or 13.

- Click a cell to hear the just interval, then the tempered one.
- Click a heading for the details of a tuning: its step, mean and largest deviation, best and worst interval, **consistency** and **tempered commas**. When 81/80 disappears, for example, four fifths make a major third.
- **Use** switches the whole application to this tuning.
- The chart below gives the mean deviation of every N-TET from 5 to 72, in % of a step. The divisions that stand out are in blue: 12, 19, 22, 31, 41, 53, 72…

## Just lattice

**Just lattice** maps the just pitches around the tonic: fifths to the right, major thirds up, minor thirds down. Each node has its ratio. The chord analysed (selected chord, played notes, scale of the key or whole progression) is placed in its simplest just reading: C E G Bb = **4:5:6:7**, with the common fundamental and the deviation of each tempered note.

With **Progression**, each chord keeps the notes it shares with the one before, and the **drift** appears: I – vi – ii – V – I comes back a syntonic comma (21.5 cents) lower. **Hear just** plays it with the drift, **Just then tempered** plays both.

## Adaptive intonation

The section **Intonation** of the Composition tab moves each chord towards just ratios while it plays, as a choir or a string quartet does.

- **Tempered / Just** changes what you hear at once, even in the middle of a chord. It also applies to the WAV export.
- **Compare** plays the selected chord tempered, then just.
- **Purity**, from 0 to 100 %, goes only part of the way.
- **Pure thirds** uses 5/4 and 6/5. **Pure sevenths too** turns a seventh chord into 4:5:6:7, whose seventh is 31 cents lower than in 12-TET.
- **Stable** keeps the pitch of the piece, and a note shared by two chords may move a few cents. **Common notes held** never moves them, but the piece may drift.

For the selected chord the panel gives the ratio of each note, its deviation, and the beats per second of the roughest interval before and after. Exported MIDI files stay tempered.

## Scala files

The **Scala** button, next to the tuning, imports and exports the format of [Scala](https://www.huygens-fokker.org/scala/), which has several thousand tunings.

- **Import** reads a `.scl`, with degree 0 on middle C. A `.kbm` of the same name next to it is read too, for the note of degree 0 and the reference frequency. A keyboard mapping that is not linear is reported, then ignored. Imported scales join the list of tunings and are saved with the project.
- **Export** writes the `.scl` and a linear `.kbm`, for a synth that reads Scala.

To play these tunings on another synth, see [Microtonal MIDI](microtonal-midi.md).
