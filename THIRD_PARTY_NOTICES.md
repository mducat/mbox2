# Third-party notices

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
