#pragma once

#include "mbox/theory/FamousProgressions.h"
#include "mbox/theory/FunctionalAnalysis.h"
#include "mbox/theory/Meter.h"
#include "mbox/theory/Progressions.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    A progression already written, retraced on the tonal map: where each chord
    sits (its function in the local key), how each one is reached, and the
    passages worth looking at (keys, famous progressions, ii-V-I, cadences).

    It gathers analyseFunctions(), motionStrength() and recogniseFamous().
    Like them it works in 12-TET.
*/

struct JourneyChord
{
    Chord chord;
    std::optional<PitchClass> bass; // lowest note (nullopt: root position)
    int ticks = 0;                  // duration; <= 0: one bar
};

/** How a chord is reached from the one before. */
enum class JourneyMove
{
    Start,      // the first chord
    Same,       // the same chord again (another inversion, triad or seventh)
    Strong,     // MotionStrength::Strong, or an applied dominant that resolves
    Common,     // MotionStrength::Common
    Deceptive,  // MotionStrength::Deceptive
    Retrograde, // from the dominant back to the subdominant (V -> IV)
    Free        // anything else: towards an applied or a foreign chord, a jump to another key...
};

struct JourneyStep
{
    ChordFunction reading; // in the key of its region
    JourneyMove move = JourneyMove::Start;
    int startTick = 0, ticks = 0;
};

enum class PassageKind
{
    Key,     // a stretch in one key (only when the progression changes key)
    Famous,  // a progression of the library
    TwoFive, // ii-V or ii-V-I
    Cadence
};

/** A part of the progression worth looking at on its own. */
struct Passage
{
    PassageKind kind = PassageKind::Key;
    int first = 0, last = 0; // chord indices, inclusive
    Key key;
    const FamousProgression* famous = nullptr;   // Famous
    int repeats = 1;                             // Famous: times in a row
    bool exact = true;                           // Famous: false for a variant
    std::string label;                           // TwoFive: "ii–V–I", "ii–V → vi"
    CadenceKind cadence = CadenceKind::Perfect;  // Cadence
};

struct Journey
{
    std::vector<KeyRegion> regions;
    std::vector<JourneyStep> steps;    // one per chord
    std::vector<Passage> passages;     // by kind (in the order of PassageKind), then in order

    /** Share of the time spent in each function (index: HarmonicFunction) over chords first..last; sums to 1. */
    std::array<double, 3> functionShares (int first, int last) const;
};

/** `home`: the key the piece starts in. */
Journey traceJourney (const std::vector<JourneyChord>& chords, const Key& home, const TimeSignature& meter = {});

/**
    Where a chord sits on the map of `mapKey` (chordsInKey): as analysed when
    that is its key, else as that key hears it. nullopt when the map does not
    have it.
*/
std::optional<RomanChord> placeOnMap (const JourneyStep& step, const Key& mapKey);

} // namespace mbox::theory
