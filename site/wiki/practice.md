---
title: Practice
description: "Learn a piece on the piano, train your ear, read scores, write counterpoint."
---

## Learn a piece

![The Learn a piece tab: notes falling onto a keyboard](/img/entrainement-en.webp)

The notes of the piece fall towards a keyboard, and you play them on a MIDI keyboard or with the mouse as they reach the keys. Blue is the right hand, orange the left. A note played in time turns green, a missed one red.

- **Piece:** the whole piece or a section of your project, or a piece of the [library](library.md), found by genre, composer or search. Your best score shows next to each one.
- **Speed:** ×0.1 to ×1, or anything from 10 to 150 % with the slider, even while playing.
- **Wait for me** stops at each note until you press the right key.
- **Right hand, left hand or both.** With **Accompaniment**, the application plays the other hand and the percussion. Chords are shared out by what a hand can reach (a ninth), which is not always a pianist's choice.
- **Timeline:** click to start from a bar, drag to choose a passage, **Loop** to repeat it.

**The accuracy score** counts when the piece is played in time from start to end. Each note is worth 1 on time, down to 0.5 at the limit, and 0 if missed; a wrong key counts as one more missed note. The limit is 150 ms, and up to 400 ms at slow speed. How long you hold the notes is not judged. Bests are kept per piece, hand and speed: on the computer for the library, until the window closes for your own pieces.

Space starts and stops, Enter goes back to the start.

## Ear training

The **Ear** tab asks you to recognise **intervals**, **chords**, **degrees** of the key or **cadences**, in the current tuning. The levels go from *Beginner* to *Advanced*, and *Microtonal* adds what 12-TET does not have, such as neutral thirds, quarter tones and septimal chords.

Click an answer or press its number. Once you have answered, clicking any answer plays it, to compare. The score counts first tries only. The tab shows your success rate for each answer and your most frequent mix-ups, and what you miss comes back more often.

Space plays the question again, T the cadence that sets the key, Enter moves on.

## Sight-reading

Short scores of four bars to play on the MIDI keyboard, or on the keyboard at the bottom.

- **Exercise:** *Notes*, *Intervals* and *Chords* go at your own pace. *Rhythm* (any key) and *Melody* are played with the metronome, after a count-in bar.
- **Level:** from *Beginner* (five notes from C) to *Expert* (three ledger lines, every key signature, double accidentals, triplets).
- **Clef:** treble, bass, grand staff, alto, tenor, or a random one each time.
- **Help:** note names never, after a mistake, or always.
- **Key signature:** by level, or the key of the application.
- **Exact octave:** untick it to play on a small keyboard.

A note read at the first try turns green, orange after a mistake. In time, a note counts within 140 ms of its beat, and beyond 60 ms it is marked “early” or “late”. In *Notes*, the positions you often miss come back more often.

Enter gives a new score; Space starts, stops or starts over.

## Species counterpoint

A guided exercise in two voices after Fux's *Gradus ad Parnassum*, in the **Counterpoint** tab of the Compose group: you write a voice above or below a cantus firmus, and the tab corrects it.

- **Cantus:** Fux's six, one per mode, or your own (**Edit the cantus**).
- **Species:** first (note against note), second (half notes), third (quarter notes), fourth (syncopations and suspensions), fifth (florid).
- **Write:** click the staff for the next note, drag or ↑ ↓ for the pitch, `#`, `b` and `n` for accidentals, Backspace to delete the last one. Intervals are written between the staves, dissonances in orange.
- **Hint** shows, as green dots, the pitches allowed for the next note. **Live correction** flags mistakes as you write.
- **Check** lists mistakes and clumsy spots with an explanation, and gives a mark out of 20 (3 points per mistake, 1 per remark).
- **Solution** writes a counterpoint without mistakes. Click again for another.

The rules cover consonances (the fourth is a dissonance in two voices), beginning and cadence, dissonances by species, parallel and direct fifths and octaves, crossing and spacing, melodic intervals and leaps, a repeated climax and range. The exercise is modal and works in any tuning.

## Piano and guitar

The **Piano / guitar** tab shows the active notes on a keyboard and a neck, names the chord, and shows where else its notes lie. Click a key or a fret to turn a note on or off, one fret per string. **<** and **>** go through the playable fingerings of the chord. Both instruments are redrawn for the tuning, with N keys and N frets per octave.

Tick **MIDI out** to send these notes to [another instrument](daw.md#send-its-notes-to-another-instrument).
