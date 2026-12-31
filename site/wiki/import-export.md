---
title: Import and export
description: MIDI, WAV and MusicXML files, tablature, and what each one contains.
---

Everything is in the **MIDI…** button of the [Composition tab](composition.md), unless said otherwise. To drop MIDI straight on a track, see [Drag MIDI to a track](daw.md#drag-midi-to-a-track).

| You want | Use |
|---|---|
| To study an existing piece | *Import a MIDI file…* |
| The notes in a DAW | *Export the composition as MIDI…*, or drag the button |
| The sound | *Export the audio as WAV…* |
| A score for MuseScore, Dorico, Finale or Sibelius | *Export the score as MusicXML…* |
| Chord diagrams and tablature | *Export the diagrams and the tablature* |
| The chords of a recording | the [Audio analysis](audio-analysis.md) tab |
| A tuning | the **Scala** button of the header: see [Scala files](tunings.md#scala-files) |
| A video | the [Video](video.md) tab |

## MIDI

The import finds the chords, melody, bass and key of the file, at the harmonic rhythm you choose, and names the famous progressions it recognises. The export writes one track per line, plus the voices of the Rhythms tab sent to the composition. In other tunings, both follow the [microtonal MIDI](microtonal-midi.md) settings.

## WAV

The file is the whole piece as Play plays it: chords with their accompaniment, bass, melody, rhythm voices and repeats, with the chosen sound (the piano if it is muted). Notes are synthesised at their exact frequency in the current tuning.

It is mono, 24-bit, at the sample rate of the session, and ends when the last note has died away. If the mix goes above -1 dBFS the whole piece is turned down, and the export says by how much. The render runs in the background and can be cancelled from the same menu.

## MusicXML

- **Parts:** the melody if there is one, the chords on a grand staff, and the bass if there is one.
- **Chords:** each has its chord symbol, as you typed it if you did, and its Roman numeral under the staff.
- **Form:** a rehearsal mark at the start of each section, a double bar before it, and repeat signs.
- **Spelling:** chord notes as in the chord (Cb in Db7), others by their degree in the key.
- **Tunings:** in 19 or 31-TET each note is written as the nearest 12-TET note, or with a quarter-tone accidental, with the deviation in cents under the melody and bass. MuseScore does not read decimal accidentals; the box **MusicXML: exact pitches** writes them anyway, for Dorico or Finale.

The voices of the Rhythms tab are not in the score; the MIDI export has them. A polychord keeps all its notes, but only its lower chord has a symbol.
