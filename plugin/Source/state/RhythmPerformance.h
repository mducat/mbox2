#pragma once

#include "AppState.h"

#include <mbox/sound/TransportFollower.h>

#include <vector>

namespace mbox
{

/** Length of what the "Rythmes" tab loops over, in quarter notes: one bar, or the bars of the progression. */
double rhythmLoopQuarters (const AppState&, bool followChords);

/**
    Notes of the chord under the rhythm section at `quarter` (counted from the
    start of the loop, which repeats): its root in the bass first, then its
    voicing. Following the progression, or else the selected chord, or else
    the tonic triad. `chordIndex` receives its index, -1 for the tonic.
*/
std::vector<int> rhythmChordAt (const AppState&, bool followChords, double quarter, int* chordIndex = nullptr);

/** What a voice of the section plays for one hit at `quarter`; `event.start` and `length` are left to 0. */
std::vector<sound::SequenceEvent> performRhythmHit (const AppState&, bool followChords, const rhythm::Voice&, double quarter, float velocity);

/** Quarter notes from hit `h` to the next one of its voice. */
double rhythmHitQuarters (const rhythm::Section&, const rhythm::Hit& h);

/** One turn of the loop of the "Rythmes" tab, to repeat (Sequence::loop is set). */
sound::Sequence performRhythmLoop (const AppState&, bool followChords);

} // namespace mbox
