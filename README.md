# Music Box 2

Free software that helps you compose, built around music theory and the ways to
picture it: tonal map, circle of fifths, Tonnetz, chords in space. It suggests chords
and says why they follow each other, writes melodies and basses, and works in 12, 19,
31 notes per octave or any other tuning. It comes as a **standalone application** and
a **VST3 plugin**, designed with **FL Studio** in mind.

- **[musicbox2.com](https://musicbox2.com)**: what it looks like, and the latest version
- **[Wiki](https://musicbox2.com/wiki/)**: what each tab does and how to use it
- **[Releases](https://github.com/mducat/mbox2/releases)**: downloads and changes

## Install (Windows)

1. Download `MusicBox2-…-Windows-x64.zip` from the
   [latest release](https://github.com/mducat/mbox2/releases/latest) and unzip it.
2. **Application**: start `Music Box 2.exe`.
3. **Plugin**: copy `Music Box 2.vst3` to `C:\Program Files\Common Files\VST3\`, then
   scan for plugins in your DAW. In FL Studio: *Options → Manage plugins → Find
   installed plugins*, then add **Music Box 2** as an instrument.

The software is not signed yet, so Windows shows a warning at the first start: click
*More info*, then *Run anyway*.

Next: [getting started](https://musicbox2.com/wiki/getting-started/) and
[using it in your DAW](https://musicbox2.com/wiki/daw/).

## Build

You need:

- **Visual Studio 2022 or later** (or its Build Tools), with the *Desktop development
  with C++* workload
- **CMake 3.22 or later** (included in Visual Studio, or from <https://cmake.org>)
- **Git**

CMake downloads JUCE 8 and Catch2 by itself the first time. From a *Developer
PowerShell for VS*, at the root of the repository:

```powershell
cmake -S . -B build -A x64
cmake --build build --config Release --parallel
```

| Target | Where |
|---|---|
| VST3 | `build\plugin\MusicBox2_artefacts\Release\VST3\Music Box 2.vst3` |
| Standalone | `build\plugin\MusicBox2_artefacts\Release\Standalone\Music Box 2.exe` |

To build only the application, without the VST3 or the tests, add
`--target MusicBox2_Standalone`. CMake picks the latest Visual Studio installed; to
choose one, add for example `-G "Visual Studio 17 2022"`. To work in an IDE, open the
solution generated in `build\`, or the folder itself in Visual Studio, CLion or VS Code.

### Tests

```powershell
ctest --test-dir build -C Release --output-on-failure
```

The music library and its tests also build on their own, quickly and without JUCE:

```powershell
cmake -S . -B build-core -DMBOX_BUILD_PLUGIN=OFF
cmake --build build-core --config Release
ctest --test-dir build-core -C Release
```

### CMake options

| Option | Default | Purpose |
|---|---|---|
| `MBOX_BUILD_PLUGIN` | `ON` | JUCE plugin (VST3 and standalone) |
| `MBOX_BUILD_TESTS` | `ON` | Unit tests |
| `MBOX_BUILD_BENCHMARK` | `ON` | `mbox_chord_bench`, which measures chord recognition ([`benchmark/`](benchmark/README.md)) |
| `MBOX_BUILD_VIDEO_TOOL` | `ON` | `mbox_render_video`, the command-line video renderer |
| `MBOX_BUILD_CLAP` | `OFF` | Also a CLAP version, through `clap-juce-extensions` |
| `MBOX_LTO` | `OFF` | Link-time optimisation of the plugin in Release (slow; turned on by `tools/release.ps1`) |
| `MBOX_WITH_MTS_ESP` | `ON` | MTS-ESP master (downloads ODDSound's MTS-ESP SDK) |

To use a local copy of JUCE instead of the download:
`-DFETCHCONTENT_SOURCE_DIR_JUCE=C:/path/to/JUCE`.

## Code

| Folder | Contents |
|---|---|
| `core/` | the music: a pure C++20 library, without JUCE or interface |
| `video/` | the video renderer |
| `plugin/` | the JUCE shell: MIDI, saved state, sound and interface |
| `benchmark/` | chord recognition measured on real recordings |
| `site/` | [musicbox2.com](https://musicbox2.com) and the wiki ([guide](site/README.md)) |
| `tools/` | release and translation scripts |

The [development page](site/wiki/development.md) of the wiki explains how the code is
laid out, and how to add a tab, a text and its translations, a piece or a video pattern.

## Publish a release

Double-click `tools\Publier une release.cmd`. The window shows the last published
version, suggests the next number and points out anything in the way. It can test
without publishing, send a draft, or publish.

The same thing from a terminal, where nothing is published without `-Publish` (or
`-Draft`, for a draft to review on GitHub):

```powershell
powershell -ExecutionPolicy Bypass -File tools\release.ps1 -Publish
```

The script builds in `build-release\`, runs the tests and makes
`build-release\dist\MusicBox2-x.y.z-Windows-x64.zip`.

- The first time, install GitHub CLI (`winget install --id GitHub.cli`), then sign in
  from a new terminal (`gh auth login`).
- The version goes up by itself: 0.1.0 becomes 0.1.1, or 0.2.0 with `-Minor`, or 1.0.0
  with `-Major`. Once the tests pass, the script writes it in `CMakeLists.txt`, pushes
  it to `main` and creates the tag `vx.y.z`. Running it again after a failure keeps the
  same number.
- Release notes are in **English**: a short text, then the titles of the pull requests
  merged since the last release. So pull request titles are in English too; they can
  still be corrected after the merge, before the release.

## Licence

Copyright (C) 2026 Mathias Ducatillon

Music Box 2 is free software under the GNU Affero General Public License, version 3
(`AGPL-3.0-only`): see [LICENSE](LICENSE). It comes without any warranty.

Third-party components keep their own licences, compatible with the AGPLv3: see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
