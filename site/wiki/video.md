---
title: Video
description: Turn a sound into animated shapes and write them to an MP4, up to 4K.
---

The **Video** tab draws shapes from the notes and the spectrum of a sound, and writes them to an **MP4** file with the sound.

## Make a video

1. **Choose a sound…** opens an audio file (WAV, AIFF, FLAC, OGG or MP3, 30 minutes at most), takes the recording of the Audio analysis tab, or the composition as Play plays it. After changing the composition, choose it again.
2. Pick a **pattern** in the library at the bottom.
3. Adjust it on the right. The page *Pattern* has the settings shared by all (colours, reaction to the sound, glow, motion), then those of the chosen pattern. Double-click a slider to reset it.
4. The page **Effects** retouches the finished picture: lens (kaleidoscope, ripple, bass zoom, glitch…), colour, and texture (vignette, grain, scan lines). **Mood** has ready-made combinations.
5. **Start a render…** adds the video to a queue: landscape, portrait or square, up to 4K, at 30 or 60 frames per second. Renders go on in the background even with the window closed, unless the plugin is removed from the project.

On Windows the encoders of the system are used, so there is nothing to install, except the *Media Feature Pack* on N editions. On Linux and macOS the `ffmpeg` command is needed.

## The patterns

| Family | Pattern | What it shows |
|---|---|---|
| Spectrum | Halo | the spectrum around a circle, its past moving away in waves |
| Spectrum | Octave spiral | one turn per octave, so a note and its octaves share a radius |
| Spectrum | Relief | the last seconds of the spectrum as mountains |
| Spectrum | Tunnel | the spectrum as a kaleidoscope, the past at the far end |
| Spectrum | Chladni plate | the still lines of a vibrating plate, one mode per zone of the spectrum |
| Spectrum | Bloom | a flower per attack, in the colours of the notes |
| Spectrum | Equaliser | one bar per frequency band, with peaks and reflection |
| Spectrum | Sparks | a fountain where each frequency throws its own, fireworks on attacks |
| Spectrum | Lava | one drop per zone of the spectrum, swelling and merging |
| Spectrum | 3D planet | a ball whose every region rises with its frequency |
| Spectrum | 3D city | towers, with the bass in the centre and the treble outside |
| Spectrum | 3D knot | a knotted tube that swells where its frequency sounds |
| Particles | 3D galaxy | thousands of stars, the bass at the heart, a wave per attack |
| Particles | 3D attractor | particles carried by a chaotic flow, scattered by their frequency |
| Particles | 3D tornado | a funnel, bass on the ground and treble at the top |
| Particles | 3D ocean | the sound falls in the centre and leaves in waves |
| Particles | 3D hyperspace | stars rush at the screen and stretch when their frequency sounds |
| Particles | 3D metamorphosis | a cloud goes from sphere to torus, cube and double helix |
| Particles | 3D supernova | each attack blows up a star |
| Chords | Chord polygons | each chord joins its notes on the circle, past ones sinking behind |
| Chords | Tonnetz | the triangles of the chords light up on the network |
| Chords | Rosette | a wheel per note, clear on a consonance, blurred on a tense chord |
| Chords | Chord fractal | the chord, then the same transposed on each of its notes, and so on |
| Voices | Voice lines | time scrolls by, one line per voice; what comes next is pale |
| Voices | Glides | each note slides to its place in the next chord |
| Voices | Braid | the voices as threads stretched from chord to chord |
| Tuning | Interval stars | each interval repeated until it closes: `{12/4}` makes triangles, `{31/10}` a star with 31 points |
| Tuning | Mosaic | a rosette of rhombuses, one tile per pair of notes |
| Tuning | Quasicrystal | one wave per note of the tuning, an order that never repeats |
| Tuning | Torus | notes on a ring where fifths and thirds are neighbours |

The *Particles* patterns, and those from Equaliser to 3D knot, follow only the frequencies. The *Tuning* patterns and the chord fractal take their shape from the tuning itself, so the same music draws something else in 12, 19 or 31 notes.

In the *Voices* family, chords are spotted in the sound and each note goes to the next chord with the smallest total motion. The real octave of each voice is not known.

There is also a [command-line renderer](development.md#video-patterns-and-effects).
