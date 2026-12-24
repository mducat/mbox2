#pragma once

#include "mbox/theory/JustIntonation.h"

#include <optional>
#include <vector>

namespace mbox::theory::ji
{

/**
    Adaptive intonation: every chord of a progression is retuned towards pure
    ratios (interpretChord) while it sounds, as a choir or a string quartet
    does, instead of keeping the fixed pitches of the tuning.

    A just chord says how its notes stand to each other, not how high the
    whole chord is. That is the Anchor:
      - steady:    the notes of the chord move as little as possible (their
                   deviations from the tuning average to zero), so the piece
                   never leaves its pitch; a note common to two chords may
                   move by a few cents between them.
      - heldNotes: common notes stay exactly in place from chord to chord
                   (progressionDrift), so the pitch of the piece may drift
                   by a comma: I vi ii V I ends 21.5 cents lower.

    Everything is in cents to add to the pitches of the tuning, so it works
    from any tuning whose period is the octave.
*/
enum class Anchor
{
    steady,
    heldNotes
};

/** A chord to retune. `root`: a note of the root's pitch class, in the chord or not (rootless voicings). */
struct IntonedInput
{
    std::vector<int> notes;
    int root = 0;
};

struct ChordIntonation
{
    JustChord chord;         // just reading of the chord (no notes: nothing to retune)
    double rootCents = 0.0;  // cents added to the root
    double driftCents = 0.0; // Anchor::heldNotes: how far the pitch of the piece has drifted; 0 when steady

    bool empty() const noexcept { return chord.notes.empty(); }
};

/** False for a tuning that cannot be retuned this way: its period is not the octave (Bohlen-Pierce...). */
bool canAdapt (const Tuning& tuning) noexcept;

/** One result per chord, in the same order (an empty one for a chord without notes, or a tuning that cannot adapt). */
std::vector<ChordIntonation> adaptProgression (const Tuning& tuning, const std::vector<IntonedInput>& chords,
                                               int primeLimit, Anchor anchor);

/**
    Cents to add to a note sounding with the chord, in any octave. A note that
    is not in the chord (melody, passing note) gets the simplest ratio of the
    5-limit to the notes of the chord.
*/
double centsFor (const Tuning& tuning, const ChordIntonation& intonation, int note);

/** Two notes whose partials nearly meet, and how fast they beat. */
struct Beating
{
    int low = 0, high = 0; // note numbers
    Ratio ratio;           // just ratio high / low: partial `num` of the low note meets partial `den` of the high one
    double perSecond = 0.0;
};

/**
    The simple interval of the chord (thirds, fifths, sixths, harmonic
    sevenths...) that beats the fastest with a share `amount` of the
    intonation applied (0 = as tuned, 1 = pure). nullopt: no simple interval.
*/
std::optional<Beating> fastestBeating (const Tuning& tuning, const ChordIntonation& intonation, double amount);

/** Beats per second of that interval of the chord with another share of the intonation. */
double beatsPerSecond (const Tuning& tuning, const ChordIntonation& intonation, const Beating& interval, double amount);

} // namespace mbox::theory::ji
