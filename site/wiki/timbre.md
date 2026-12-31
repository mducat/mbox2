---
title: Spectrum and timbre
description: See the partials of a chord, hear where they beat, and find the scale that suits a sound.
---

## Harmonic spectrum

The **Harmonic spectrum** tab breaks the sound down into partials.

- On the left is a scrolling spectrogram, and on the right the current spectrum. Over it are the theoretical partials of the active notes (one colour per note), the partials they share (yellow circles) and the detected peaks (white dots).
- **Wave** shows the waveform, held still over four periods of the lowest note.
- **Interference** shows the sum of all the waves of the chord over time. Below, for each pair of close partials of two notes, green is where they add up and red where they cancel out. The speed of the alternation is the beating, in Hz. Compare 12-TET and 31-TET: the beats slow down as the intervals approach just intonation.
- At the bottom are the virtual fundamental of the chord, its roughness and the number of shared partials.

The signal is chosen at the top left:

- **Internal synth** plays the notes received over MIDI and those clicked in the tabs, in the current tuning. It is silent until you tick **Audible**. **Partials** sets its number of harmonics.
- **Sidechain input** analyses a real instrument: see [In your DAW](daw.md#analyse-a-sound-of-the-daw).

## Dissonance and timbre

Which intervals, and so which scale, suit a given sound? The **Dissonance** tab draws Sethares's **dissonance curve**: the roughness between two notes, from the unison to a little over an octave. It dips wherever partials of the two notes meet. With harmonic sounds the dips are the just ratios (3/2, 5/4…); with a bell or a gong they fall elsewhere.

- **Timbres** of the low and the high note: harmonic, the piano and guitar of Music Box, clarinet, church bell, metal bar, Thai renat and bonang. The two can differ: a voice and a bonang give something close to slendro. **Stretch** spreads or tightens the partials.
- **Measure a sound** reads the partials of a note from an audio file, or from the sidechain input.
- On the **curve**, green dots are the consonant intervals and orange lines the steps of the current tuning. Click to hear an interval with these timbres.
- Drag a **partial** of the low note to change its frequency and level (it snaps to whole multiples, except with Shift). Double-click adds one, right-click removes it.

On the right are the **consonant intervals**, with the nearest step of the current tuning, the **scale of the timbre**, made of the deepest dips, and the **equal divisions** that come closest. **Use** makes that scale the tuning of the whole application, and the [Scala button](tunings.md#scala-files) can then export it.
