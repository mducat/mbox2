---
title: In your DAW
description: Load the plugin in FL Studio, follow its playback, and send notes both ways.
---

## Load the plugin in FL Studio

1. Copy `Music Box 2.vst3` to `C:\Program Files\Common Files\VST3\`, or add its folder to *Options → Manage plugins → Plugin search paths*.
2. In *Manage plugins*, click **Find installed plugins**.
3. Add **Music Box 2** as an instrument (*Channel rack → Add*). It receives the notes of the piano roll or of the MIDI keyboard and shows them in every tab.

## Drag MIDI to a track

Grab a button and drop it on a track of the DAW, like a `.mid` file coming from the explorer. In FL Studio, drop it on a channel of the **Channel rack**, on the **piano roll** or on the background of the window (Shift skips the import window, Alt forces it).

- **Composition** tab, section **Drag to the DAW**: **All** (one track per line, with the voices of the Rhythms tab sent to the composition), **Chords**, **Melody** or **Bass**. The **MIDI…** button of the top bar can be dragged too, and drops everything.
- **Melodic blocks** tab: **To the DAW** drags the line shown, or the chosen block.

Each line keeps its place from the start of the piece, and the file carries the tempo and the time signature. The notes follow the [microtonal MIDI settings](microtonal-midi.md).

## Follow the DAW's playback

The **DAW** button, next to the tempo in **Composition** and next to the playback button in **Rhythms**, ties the plugin to the transport of the host.

- Play and Stop in the DAW play the composition, or the rhythm voices in a loop, at the DAW's **tempo** and from its **position**. Moving the cursor, looping a region and automating the tempo are all followed to the sample.
- The piece starts at bar 1 of the DAW. **Right-click** the button to make it start at the bar of the DAW's cursor.
- **Loop** repeats the composition until the DAW stops.
- The chord being heard is selected, and changes are heard without stopping playback.
- When the DAW is stopped, the plugin's own Play still works, at the DAW's tempo.
- One tab follows the DAW at a time. To hear rhythms and composition together, tick **Play with the composition** in Rhythms.

It works with the window closed and during the DAW's export, and the setting is saved with the project.

In FL Studio, use **Song** mode: in *Pattern* mode the position goes back to zero at each turn of the pattern, so only the start of the piece plays. The standalone application has no such button, as it has no DAW to follow.

## Send its notes to another instrument

1. In the plugin's wrapper, open the *Settings* tab (gear icon) and give a number to the **MIDI output port**.
2. Give the same number to the **MIDI input port** in the wrapper settings of the target instrument.
3. In 19 or 31-TET, choose how the notes are tuned with the **MIDI** button of the header: see [Microtonal MIDI](microtonal-midi.md).

## Analyse a sound of the DAW

The plugin has an optional stereo audio input, off by default. Route the mixer track of the source to it (*wrapper → Processing*, or a sidechain send to the plugin's track) to look at a real instrument in the [Harmonic spectrum](timbre.md#harmonic-spectrum) tab, or to measure its timbre in [Dissonance](timbre.md#dissonance-and-timbre).
