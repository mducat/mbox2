#pragma once

#include "CompositionPerformance.h"

#include <mbox/theory/PianoPractice.h>

#include <optional>
#include <vector>

namespace mbox
{

/** What is played along with the pianist: percussion, a guitar of the "Rythmes" tab. Times in seconds at the tempo of the piece. */
struct BackingSound
{
    double start = 0.0, length = 0.0;
    std::vector<int> notes;
    std::vector<double> cents;
    float velocity = 0.8f;
    bool strumUp = false;
    std::optional<sound::Instrument> instrument;
    std::optional<sound::Drum> drum;
};

/**
    A piece as the "Entraînement" tab practises it: the performance of the
    composition (performComposition, repeats included) in seconds, as notes for
    two hands on a 12-key keyboard. In another tuning a note is on the key that
    sounds it, or the closest one.
*/
struct PracticePiece
{
    std::vector<theory::practice::Note> notes; // see theory::practice::prepare
    std::vector<BackingSound> backing;         // sorted by start
    std::vector<double> bars;                  // start of each bar, and the end of the piece
    std::vector<double> beats;                 // every beat, those of the bars included

    bool empty() const noexcept { return notes.empty(); }
    double length() const noexcept { return bars.empty() ? 0.0 : bars.back(); }
    int numBars() const noexcept { return bars.empty() ? 0 : static_cast<int> (bars.size()) - 1; }
    /** Bar (from 0) a time falls in. */
    int barAt (double seconds) const noexcept;
};

/** The current space of `state`. */
PracticePiece practicePieceOf (const AppState& state);

} // namespace mbox
