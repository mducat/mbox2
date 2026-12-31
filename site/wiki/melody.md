---
title: Melody and bass
description: Write lines by hand, generate them, vary a motif, build blocks, and harmonise a melody.
---

## Write by hand

In the **Melody and bass** section of the Composition tab, the choice **Written by hand** gives a staff aligned with the chords: the melody in green above, the bass in orange below.

| Gesture | Effect |
|---|---|
| Click the staff | writes a note of the chosen **Value**; a ghost note shows where |
| Drag a note up or down, or ↑ ↓ | moves it by scale degree |
| Shift + ↑ ↓ | by one step of the tuning |
| Ctrl + ↑ ↓ | by an octave |
| ← → | previous or next note |
| 1 to 4, 8, `.` | quarter to whole note, eighth note, dotted |
| Del | deletes the note |
| Right-click | length, delete, clear the line, start again from a generated line |

Each note belongs to its chord and follows it when chords are inserted, moved or deleted. Changing a generated line turns it into a written one, so you can start from a generated bass and touch it up.

## Generated bass and countermelody

The **Bass** and **Melody** menus also write a line for you: one note per chord, half notes, or quarter notes (walking bass). Each has its own staff, plays with the chords, and is written again when the chords, the key or the tuning change. **↻** proposes another version.

The lines follow the voice-leading rules of tonal counterpoint: chord tones on the downbeat, passing and neighbour notes by step, leaps made up for, no parallel fifths or octaves with the outer voices, sevenths that fall and leading tones that rise.

## Generate a melody

This section writes melodies over the chart. Settings:

- **Contour:** arch with its climax at two thirds, rising, falling, valley, one wave per phrase, or free.
- **Density:** from half and whole notes to eighths and sixteenths.
- **Leaps:** stepwise, or with arpeggios and large leaps, always made up for in the other direction.
- **Register:** low, medium or high.
- **Tension:** the melody climbs, gets busier and dares appoggiaturas where the [tension curve](analysis.md#tension) is high.
- **Motif:** the rhythm and shape of the first bars come back within the phrase and from phrase to phrase.
- **Over:** the whole progression, from the selected chord on, or only the chords that have no melody yet.

Four suggestions appear as small piano rolls. A click plays one with the chords; **Write** puts it on the melody staff, ready to be edited.

## Motif variations

**Shift+click** another note of the line (or Shift + ← →) to select several notes in a row. The arrows then move the whole motif, and the section **Motif variations** offers:

- tonal inversion (mirrored within the scale) and real inversion (exact intervals), retrograde, retrograde inversion;
- augmentation (doubled lengths) and diminution (halved);
- tonal and real sequences, rising or falling, 2 to 6 times;
- diatonic and real transpositions.

Each card draws the variation over the motif in grey. A click plays it; a double-click or **Replace the motif** writes it in place, **Write after the motif** right after. What you wrote stays selected, so it can be varied again.

## Melodic blocks

The **Melodic blocks** tab is a piano roll for the melody or the bass, with the other line in grey, and a library of blocks to reuse.

- **Write:** click the grid for a note, drag a note to move it, drag its right edge for its length, click it to delete it. Drag over an empty area to select (Shift+click adds). ↑ ↓ move by a scale degree, with Shift by a step of the tuning, with Ctrl by an octave.
- **Create a block** from the selected notes. It remembers the chord it was taken from. **New** makes an empty one-bar block to write in the library's small roll.
- **Paste:** click a block, then click in the grid as many times as you like; Esc or a right-click stops. **Paste at the end** puts it after the last note. The block replaces what it covers.

How the block adapts when pasted:

| Choice | Effect |
|---|---|
| **Follow the chord** | the block keeps its role: a C arpeggio pasted on F becomes an F arpeggio |
| **In the scale** | tonal transposition |
| **Exact intervals** | real transposition |
| **Exact pitches** | the notes as they are |

**Fit to the chords** also moves the notes that fall on a beat outside the chord to the nearest chord tone.

## Harmonise a melody

In the **Harmonisation** tab you write a melody, and it proposes chords in the current key.

1. **Write the melody:** click the grid, play the MIDI keyboard (**MIDI entry**) or click the piano on the left. Right-click a note for its length. A melody found by [Audio analysis](audio-analysis.md), or written in Composition (**Harmonise…**), can be sent here. **Detect** guesses the key.
2. **Choose the harmonic rhythm:** one chord per beat, two per bar, one per bar or one every two bars.
3. **Compare the harmonisations:** *Classical* (I, IV, V), *Functional* (sevenths, ii – V – I), *Secondary dominants*, *Modal borrowing* (iv, bVI, bVII…), *Jazz* (the melody can be a 9th, 11th or 13th), then variants. Melody notes are blue when they belong to the chord, red otherwise.
4. **Adjust:** click a chord for the next possible one, right-click for the ranked list.
5. **Insert** the result into the composition, in place of the progression or after it, voiced under the melody.
