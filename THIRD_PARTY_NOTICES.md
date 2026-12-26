# Third-party notices

Music Box 2 itself is under the GNU AGPL v3 (see `LICENSE`). It includes the
components below, each under its own licence.

## Basic Pitch (note model)

`core/src/analysis/NoteModel.cpp` is a C++ port of the inference of Basic
Pitch's note model, and `core/src/analysis/BasicPitchWeights.inc` holds its
weights (exported by `tools/export_basic_pitch.py` from the ICASSP 2022 model).

- Project: https://github.com/spotify/basic-pitch
- Copyright 2022 Spotify AB
- Licensed under the Apache License, Version 2.0:
  https://www.apache.org/licenses/LICENSE-2.0

R. M. Bittner, J. J. Bosch, D. Rubinstein, G. Meseguer-Brocal, S. Ewert,
*A Lightweight Instrument-Agnostic Model for Polyphonic Note Transcription and
Multipitch Estimation*, ICASSP 2022.

Changes: the model is re-implemented in plain C++ (constant-Q transform,
harmonic stacking, convolutions); only the note output is computed.

## MTS-ESP (master API)

`build/_deps/mtsesp-src/Master/libMTSMaster.cpp` is fetched at configure time
(option `MBOX_WITH_MTS_ESP`) and compiled into the plugin, which can then act
as an MTS-ESP tuning master. It loads ODDSound's `libMTS` system library at
run time when installed; the library itself is not distributed.

- Project: https://github.com/ODDSound/MTS-ESP
- Copyright (C) 2021 by ODDSound Ltd.
- Licence: "Permission to use, copy, modify, and/or distribute this software
  for any purpose with or without fee is hereby granted." (0BSD-style, see
  the repository's LICENSE).

## JUCE

Fetched at configure time and compiled into the application and the plugin.

- Project: https://github.com/juce-framework/JUCE (8.0.9)
- Copyright (c) Raw Material Software Limited
- Dual-licensed (AGPLv3 or commercial JUCE licence); used here under the AGPLv3.

JUCE itself contains third-party code: VST3 SDK (used under the GPLv3; parts
under a BSD licence), FLAC, Ogg Vorbis, libpng, zlib, jpeglib, HarfBuzz,
SheenBidi (Apache 2.0) and others, listed in its `LICENSE.md`.

## Bravura (music font)

`plugin/Resources/fonts/Bravura.otf`, embedded in the application and the plugin.

- Copyright Steinberg Media Technologies GmbH, Reserved Font Name "Bravura"
- Licensed under the SIL Open Font License 1.1:
  `plugin/Resources/fonts/Bravura-OFL.txt`

## Catch2 (tests only)

Fetched at configure time for the unit tests, not distributed.

- Project: https://github.com/catchorg/Catch2
- Boost Software License 1.0
