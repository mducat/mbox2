---
title: Microtonal MIDI
description: Send 19-TET, 31-TET or just intonation to an external synth with MPE, pitch bend, MTS or MTS-ESP.
---

MIDI only knows 128 keys a semitone apart. The **MIDI** button of the header chooses how the notes of the tuning reach a synth. The setting applies to the notes clicked in the tabs **and** to the MIDI exports, and is saved with the project.

## Which mode to choose

If your synth supports MTS-ESP (Surge XT, Vital…), **Mapped keys** is the simplest. Otherwise use **MPE**, or **Multichannel pitch bend**.

| Mode | What is sent | On the synth | Precision |
|---|---|---|---|
| **Rounded 12-TET** | the nearest key | anything | up to ±50 cents |
| **Multichannel pitch bend** | nearest key and pitch bend, one channel per note (channel 10 is skipped) | multitimbral, same sound on these channels, same bend range | 0.01 cent at ±2 semitones |
| **MPE** | lower zone: master 1, notes on 2 to 16, range ±48 | an MPE synth (Surge XT, Vital, Pigments, Equator, Kontakt…) | 0.3 cent |
| **MTS SysEx** | one channel; a real-time tuning message before each note | a synth that reads the MIDI Tuning Standard (Surge XT, Pianoteq, hardware), in a host that passes SysEx on | 0.003 cent |
| **Mapped keys** | one key per note: middle C on 60, N keys per octave | tuned by **MTS-ESP** or by the Scala export `.scl` + `.kbm` | exact |

The panel says what to set on the synth and the precision you get in the current tuning. **Send the configuration again** repeats the bend ranges and the MPE zone, which is useful after loading the synth.

## MTS-ESP

In **Mapped keys** mode the plugin can be the MTS-ESP master of the session and tune every compatible synth. This needs ODDSound's `libMTS` library, free and installed with MTS-ESP Mini. If it is missing, or if another master is already active, the panel says so, and the [Scala export](tunings.md#scala-files) does the job instead.

## Files

In an exported file each track is encoded on its own. With pitch bend or MPE it uses the whole range of channels, so count one synth per track. The MIDI import reads these files back and recovers the notes of the tuning.
