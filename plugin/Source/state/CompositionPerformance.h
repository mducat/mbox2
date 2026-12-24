#pragma once

#include "AppState.h"

#include <mbox/sound/Instruments.h>
#include <mbox/theory/Tuning.h>

#include <optional>
#include <vector>

namespace mbox
{

/** Notes struck together, or a drum hit, of the composition as "Play" performs it. */
struct PerformedEvent
{
    double start = 0.0;  // quarter notes from the start of the performance
    double length = 0.0; // quarter notes, a little shorter than written (notes are detached)
    std::vector<int> notes; // note numbers of the tuning (empty for a drum hit)
    float velocity = 0.8f;
    bool strumUp = false;   // guitar: strummed from the highest string down
    std::optional<sound::Instrument> instrument; // nullopt: the one chosen in the "Son" box
    std::optional<sound::Drum> drum;             // a percussion hit
};

/** A chord of the progression, at its turn in the performance (repeated sections come back). */
struct PerformedStep
{
    int chord = 0;    // index in the progression
    double end = 0.0; // quarter notes from the start of the performance
};

struct CompositionPerformance
{
    std::vector<PerformedStep> steps;
    std::vector<PerformedEvent> events; // not sorted

    double quarters() const noexcept { return steps.empty() ? 0.0 : steps.back().end; }
};

/**
    Everything heard when the composition is played: the chords with their
    accompaniment, the bass and the melody (tied notes held as one), and the
    voices of the "Rythmes" tab when they are sent to the composition (an
    "accords" voice then replaces the accompaniment). Times are in quarter
    notes, so the tempo is left to the caller. `firstStep` starts further on
    in the playing order (theory::playOrder); time 0 is then that step.
*/
CompositionPerformance performComposition (const AppState&, int firstStep = 0);

/**
    The performance as events of the sound engine: frequencies in the tuning,
    strums spread, times in samples from the start.
*/
std::vector<sound::NoteEvent> toNoteEvents (const CompositionPerformance&, const theory::Tuning&, sound::Instrument chosen,
                                            double secondsPerQuarter, double sampleRate);

} // namespace mbox
