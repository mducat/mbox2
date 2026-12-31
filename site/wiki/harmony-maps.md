---
title: Maps of harmony
description: "The tonal map, the circle of fifths, the Tonnetz and the 3D space of chords."
---

## Tonal map

![The timeline of the tonal map: chords placed on the tonic, subdominant and dominant lines](/img/carte-tonale-en.webp)

The map places every chord of the key by function: tonic, subdominant or dominant. **Target** puts the tonic at the centre, with the chords of the key in the inner ring, then the borrowed ones, then secondary dominants and chromatic chords. **Columns** shows the three functions side by side.

- Click a chord to hear it and add it to the progression. Right-click, or Ctrl+wheel, for its inversion.
- **Moves** draws arrows to the chords that usually follow, by strength.
- **Progression…** draws a common progression as a numbered path you can play or add.
- **Modulate to…** circles the pivot chords to a related key and draws the way there. *Detailed plan, other key…* opens [Plan a modulation](chords.md#plan-a-modulation).

### Analysis

**Analysis** retraces a progression on the map: the one open in the other tabs, or a famous one from the list. Nothing is changed in this mode.

When the project has sections, the list also holds the whole piece and each section. Choose one to keep studying it while you write another in **Composition**, for instance with the map in [its own window](getting-started.md#a-tab-in-its-own-window). It is only redrawn when its own chords change.

- **Timeline** reads from left to right, each chord on the line of its function and in its key. Keys are written above, famous progressions and ii – V below; click one to study only that passage.
- **Target** and **Columns** show the same path on the map. Each chord carries its numbers in the progression, and the colour of each arrow tells the kind of move: strong, frequent, broken, from dominant back to subdominant, other.
- **Chord by chord:** use ‹ and ›, click a chord, or **Listen** to move along with the sound. The map changes key by itself when the progression modulates.
- The list gives the degree in the local key, the move that leads to the chord, pivots, cadences, borrowed chords and secondary dominants. Drag over several chords to study only those.
- **Passages** lists keys, famous progressions, ii – V – I and cadences. The bar T / SD / D shows the share of time spent in each function.

## Circle of fifths

Shows the notes being played on the circle of fifths of the current tuning, joined into a polygon, with the key and the name of the chord. Click a note to turn it on or off.

## Tonnetz

![The Tonnetz: a network of triangles and the path of a progression](/img/tonnetz.webp)

The Tonnetz lays the notes on a triangular network, with fifths to the right and major thirds along the diagonal. Every triangle is a triad, major pointing up and minor pointing down. Neighbouring triangles share two notes, so only one voice moves between them:

| Move | Example |
|---|---|
| **P** (parallel) | C ↔ C minor |
| **L** (leading-tone exchange) | C ↔ E minor |
| **R** (relative) | C ↔ A minor |
| **N** = RLP | C ↔ F minor |
| **S** = LPR | C ↔ C# minor |
| **H** = LPL | C ↔ Ab minor |

- The current triad is lit and its neighbours carry their letter. Triads of the key are brighter.
- The buttons P, L, R, N, S and H transform the current triad. With **Chain into the progression** the result is inserted after the selected chord, so you compose by walking on the network.
- Click a triangle to play it, Shift+click to insert it.
- The progression is drawn on the network, each step labelled with its shortest P/L/R word.

The network is built from the fifths and thirds of the tuning. In 24-TET, fifths reach only every other step, so there are two families of triads with no path between them. Tunings whose major and minor thirds do not add up to the fifth, such as 22-TET, have no Tonnetz.

## 3D chord space

![The space of three-note chords in 3D](/img/espace-accords.webp)

Every three-note chord is a point in a triangular prism, the orbifold described by Dmitri Tymoczko in *The Geometry of Musical Chords* (Science, 2006). There are 364 of them in 12-TET.

- The vertical axis is transposition. The top joins the bottom after a third of a turn.
- Augmented chords sit on the central axis, major and minor ones turn around it, chords with a doubled note lie on the faces and unisons on the edges.
- The distance between two points is the size of the voice leading between them. Thin lines join chords one step apart.

The notes being played light up every three-note chord they contain, and the progression is drawn in orange. Click a point to play it. Drag to turn, Shift or right-drag to move, wheel to zoom, double-click to centre again.

**P/L/R transformations** links each major triad to its three neighbours (P pink, L cyan, R yellow), which form a chain around the axis.
