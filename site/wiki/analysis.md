---
title: Analysing a piece
description: "Tension, voice-leading mistakes, Schenkerian reading, statistics, pitch-class sets and tone rows."
---

The first three analyses are in the section **Display and analyses** of the Composition tab, the others in the **Analyse** group. To follow a progression on a map, see the [tonal map](harmony-maps.md#analysis).

## Tension

**Tension** shows a band under the staff with the tension of each chord, a mix of two measures:

- **Roughness** (dark part): how much the partials of the notes rub against each other, according to Plomp and Levelt's curve as formulated by Sethares. It follows the real tuning, the voicing and the chosen sound.
- **Tonal tension** (light part): tonic < subdominant < dominant, raised by sevenths, inversions, secondary dominants, borrowed and chromatic chords, and by the distance from the main key.

The slider **Function ↔ Roughness** sets the mix. Hover over a column for the reasons.

The **yellow curve** is the tension you want. Draw it by dragging over the band, or pick a shape. **Next chord** then ranks its suggestions by how close they come to the curve, and **Complete** writes chords to the end of the curve, returning to the tonic.

## Voice-leading mistakes

**Mistakes** checks the voice leading of the progression as written, and of the hand-written lines. The notes involved are circled and joined, red for a mistake and orange for a warning. **See all** explains each case: what happens, why it is a problem and how to fix it.

| Rule | Severity |
|---|---|
| Parallel fifths, octaves or unisons, between any two voices | mistake |
| Fifths or octaves by contrary motion | warning |
| Direct fifth or octave (outer voices, soprano by leap) | warning |
| Leading tone that does not rise to the tonic | mistake in an outer voice, warning in an inner one (allowed when it falls to the fifth of I) |
| Doubled leading tone in a dominant chord | mistake |
| Seventh that does not fall by step | mistake |
| Overlap: a voice passes the previous note of its neighbour | warning |
| More than an octave between two neighbouring upper voices | warning |
| Leap of more than an octave, melodic tritone | warning |

Voices are the notes of each chord from the lowest to the highest. When two chords have different numbers of notes, only bass and soprano are compared.

## Schenker

The **Schenker** menu reads the melody (or the top voice of the chords) as a simplified Schenkerian analysis, and draws it on the staff:

- **Fundamental line (Urlinie):** the stepwise descent from ^3, ^5 or ^8 to the tonic, circled in purple. A piece that stops on the dominant gives an interruption.
- **Bass arpeggiation (Bassbrechung):** I – V – I under the bass.
- **Middleground:** one structural note per harmony, the initial ascent and the linear progressions, as slurs.
- **Foreground:** every ornament is named under its note (passing note, neighbour note, appoggiatura, suspension, anticipation, échappée…) and tied to the note it prolongs.

**Foreground**, **Middleground** and **Background** fade the lower levels, to read the reduction layer by layer. It is a mechanical reading, not an analyst's: a plausible reduction, open to debate. It needs a seven-note scale.

## Statistics

The **Statistics** tab sums up the writing habits of the piece:

- a few sentences on what stands out;
- **pitches:** how long each one sounds, in chromatic order or by fifths, notes of the scale in blue;
- **melodic intervals** of the melody or bass, with the share of steps, leaps and repeated notes, and the range;
- **root motions** after Schoenberg (strong, superstrong, weak) and the matrix of functions T / SD / D;
- **frequent changes** of two and three chords: a click selects the next occurrence. Below are chord qualities, origins, inversions, harmonic rhythm, cadences and modulations.

## Pitch-class sets

The **Sets (Forte)** tab analyses a set of notes: those played or clicked on the circle, the selected chord, or the scale of the key. You can also type a Forte number (`4-Z15`) or a list of steps (`0 4 7`). It gives:

- the **normal form** and the **prime form** (Rahn's, and Forte's where they differ);
- the **Forte number** in 12-TET with the usual name; in other tunings, a catalogue number built the same way;
- the **interval vector**, the **invariance** under Tn and TnI, with the axes of symmetry on the circle, the **complement** and the **Z-relation** partners;
- the three and four-note **subsets**;
- the size of the **Fourier coefficients**: in 12-TET, f5 measures how diatonic the set is, f3 hexatonic, f4 octatonic, f6 whole-tone.

Buttons replace the notes with the prime form, the complement, the inversion or a Z partner. At the bottom, each chord of the progression carries its class and the operation that leads to the next (C → A minor: T4I).

## Tone-row matrix

Twelve-tone technique in any tuning: a row of 12, 19, 31… notes, or a shorter one, and all its forms.

- **Enter** a row as step numbers (`0 11 7 8 3…`, `t` and `e` for 10 and 11) or note names. **Random** and **All-interval** make one, and **Famous rows** has rows by Berg, Schoenberg, Webern and Nono.
- The **matrix** has the row on its first line and its inversion in the first column. P is read from the left, R from the right, I from the top, RI from the bottom. **P0 = the row** switches between absolute and relative numbering.
- **Click a label** to select and play a form, then **Add to the melody** (of the Harmonisation tab) or **Show on the instruments**. Click a cell to see every occurrence of the note.
- The analysis gives the missing notes, the successive intervals, the symmetries and the hexachordal combinatoriality.
