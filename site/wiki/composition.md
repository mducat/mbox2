---
title: The Composition tab
description: Write chords, change their notes, choose an accompaniment and lay out the form.
---

![The Composition tab: staff, tablature and suggestions for the next chord](/img/composition-en.webp)

The **top bar** is about the whole piece: playback, tempo, DAW, time signature, loop, sound and accompaniment, then **Enter…**, **Modulate…** and **MIDI…**. The **menu on the left** is made of sections, one open at a time. Their titles follow the selection: “Scales over G7”.

Only the displays you turn on in **Display and analyses** appear under the staff.

## Enter chords as text

**Enter…**, tab *Chords*, takes a progression typed as chord symbols: `Ebm7 Em7 GbM7 Bb7sus4`.

- Without bar lines, each chord lasts one bar. With bar lines, the chords of a bar share it: `| Dm7 G7 | Cmaj7 |`.
- `%` repeats the previous bar. `/` or `.` after a chord holds it for one more share of the bar: `| C / G7 . |`.
- Chords go at the end, after the selected chord, or in place of the progression. What could not be read is listed.

## Enter chords as tablature

**Enter…**, tab *Tablature*, shows the same tablature three ways:

- **Boxes:** one column per chord, one line per string. Type a fret (two digits in a row: `12`), `x` or Del to mute the string, arrows to move, Enter for the next chord. The name of the chord appears above as you type (click it to hear the chord), its length below (click it to change it).
- **Neck:** a click puts down or lifts a finger of the chosen chord.
- **Text:** a pasted tablature with one line per string, or fingerings from the lowest string, with or without names and bar lines: `x02210 320003`, `| Am x02210 G 320003 | C x32010 |`, `x-10-12-12-11-10`.

In a pasted tablature, the digits of a column sound together, an arpeggio becomes one chord, a repeated chord is held, and the place in the bar gives the length. Single melody notes are left out. The letters at the start of the lines choose the tuning of the instrument (Drop D, DADGAD, bass, ukulele…).

**Insert** writes the chords with exactly those notes and fingerings. In another tuning, the numbers are the frets of a neck in that tuning; **Convert from 12-TET** transposes an ordinary guitar tablature to it.

## Change the notes of a chord

The section **Selected chord** sets the length, voicing, octave and way of playing of the chord. **Notes…** opens a grid of every interval above the root, with those of the chord lit up. A click adds or removes one, and the chord changes its name: C, + b7 = C7, + 9 = C9, + 13 = C13.

The role of each note is written underneath. Optional notes (the fifth, the root of a seventh chord, the 9th and 11th of a 13th chord) can go without changing the name. Changing the voicing keeps the intervals you added.

## Fingerings and tablature

Chords without a fingering of your choice get one automatically, in one of two ways:

- **Auto: the easiest** uses simple positions with little movement of the hand.
- **Auto: close to the staff** keeps the notes as written, in the same octaves, with the same bass and top note. When the hand cannot reach them all, the closest fingering is kept, the bass and the top note counting more than the inner voices.

The panel says how many notes of the staff are played and lists other fingerings. **Export…** writes the diagrams and the tablature as PDF, PNG, SVG or text.

## Accompaniment

The accompaniment menu, next to the sound, chooses how **Play** plays the chords:

| Style | What it plays |
|---|---|
| **Block chords** | each chord held (default), or repeated on every beat |
| **Arpeggios** | rising, or rising and falling, in eighth notes, held as with the pedal |
| **Alberti bass** | low, high, middle, high |
| **Bass and chords (stride)** | bass on 1 and 3, upper voices on 2 and 4 |
| **Jazz comping** | the Charleston rhythm: 1, then the “and” of 2 |
| **Guitar strumming** | down, down-up, up-down-up; up-strokes leave out the bass |
| **Rolled chords, tremolo** | notes spread from low to high, or alternating fast |
| **Rhythm of the piece** | what the composer wrote, for pieces of the [library](library.md) |

**Playing**, in *Selected chord*, rolls a single chord or plays it as a tremolo. The staff writes what is really played; untick **Played rhythm** in *Display and analyses* to see each chord as one held block.

## Form

With **Form**, the piece is divided into sections: A, B, A', bridge, intro, verse, chorus, coda… A section starts on a chord, runs to the next section, and follows its chords when others are inserted or deleted.

- **Section here**, or a right-click on a chord → **Start a section here**, begins one. The next letter is suggested.
- **Played** repeats a section up to four times, with repeat signs on the staff.
- **Duplicate** copies the section to the end of the piece with the notes written over it, to build an AABA from one A.
- **Remove** takes away the division; the chords stay.

Phrases of 4 or 8 bars are marked above the chords with their cadence. The panel names the form (AABA, ternary, rondo, verse and chorus…), counts the bars with repeats, and describes each section: keys, cadences, periods, whether it ends closed or open, and how much it resembles the sections before it.

These divisions stay inside one workspace. To write parts of a piece separately, see [Projects and sections](projects.md).
