---
title: Projects and sections
description: Project files, sections written apart, and the plan of the whole piece.
---

## Project files

The **name of the project** is written under the **File** button, in the header. It is also the default file name of the exports.

The **File** menu saves the project to a `.mbox2` file and opens it again: *New project*, *Open…*, *Recent projects*, *Save*, *Save as…*. In the application the shortcuts are Ctrl+N, Ctrl+O, Ctrl+S and Ctrl+Shift+S (Cmd on a Mac). The word “modified” shows next to the menu as long as the project differs from its file, and the application opens your work in progress when it starts.

The file holds the music, the sections, the sounds and the video settings, but not the layout of the windows.

Older saves always open, whether they are `.mbox2` files or projects of a DAW, and are saved again in the current format. A file from a newer version whose format is unknown is refused with a message rather than half opened.

## Workspaces

A project has several workspaces: the **whole piece**, and as many **sections** as you want, each written apart (“Verse”, “Evening idea”). The list to the right of the tabs shows the open workspace and switches to another; every tab then works on it.

Each workspace has its own key, time signature, chords, lines, form, accompaniment and rhythms. The tuning and the melodic blocks are shared by the project.

## The Project tab

The sections are on the left. On the right is the piece: a timeline to scale, and a plan. Place a section with **Place** or by dragging it into the plan, gather lines into groups (“First part”), which can be nested, and drag them to change the order. Right-click for the other actions.

- Placed sections are **linked**. Changing a section changes it wherever it is placed, and changing its chords inside the piece changes the section. **Make independent** turns one into a variant. If a single action gives two placements different contents, the second becomes a variant.
- A **free passage** holds chords that belong only to the piece, such as a transition. Chords added at the end of the piece go into one. **Turn into sections** cuts it up following its form (A, B, bridge…).
- Clearing chords, or removing a line from the plan, keeps the section in the project.

The piece keeps its own time signature, accompaniment and rhythms, taken from the first section placed in an empty piece.

## Tempo

The project has one tempo, that of the piece, and its sections follow it. Changing the tempo inside a section gives that section its own, kept wherever it is placed: playback and exports then change tempo from one section to the next. The **Project** button next to the tempo makes the section follow the project again. When the plugin follows the DAW, the tempo is always the DAW's.
