---
title: Audio analysis
description: Find the tempo, chords, melody, bass and key of a recording, and bring them into your piece.
---

The **Audio analysis** tab opens a recording with **Open a file…** or by drag and drop (WAV, AIFF, FLAC, OGG or MP3, 30 minutes at most) and finds, in the background:

- the **tempo**, the beats and the first beat of the bars;
- the **reference pitch** (A4 = 442 Hz…), then compensated for;
- the **chord progression**, with inversions. Tick **Sevenths** to recognise 7, maj7, m7, m7b5 and dim7 as well as triads and sus chords;
- the **bass** and the **melody**, as notes of the current tuning;
- the **key**.

## Read the result

The timeline shows the bars, the chords with their Roman numerals, the energy of each note, and a piano roll with the melody in blue and the bass in orange. Use the wheel to zoom, drag to scroll, click to move the playhead, click a chord to hear it.

**Play** plays the recording. **Chords**, **Melody** and **Bass** play the transcription, to compare by ear.

## Use it

- **Import into the composition…** replaces the progression or adds to it, each chord with its length and a voicing over the detected bass. It can apply the detected key at the same time, or send the melody to [Harmonisation](melody.md#harmonise-a-melody).
- **Export MIDI…** writes three tracks (chords, melody, bass) aligned on the detected bars, with the notes rounded to 12-TET.

## What to expect

This is a best effort. Dense mixes, distorted guitars or a lot of drums bring mistakes, and the melody is simply the most prominent line. Everything is computed in the current tuning, and changing it runs the analysis again.

In 12-TET, notes are found with a small neural network, a C++ port of [Basic Pitch](https://github.com/spotify/basic-pitch) by Spotify, which copes much better with dense mixes. Chord recognition is measured on real recordings: see the [benchmark](https://github.com/mducat/mbox2/blob/main/benchmark/README.md).
