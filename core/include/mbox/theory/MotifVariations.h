#pragma once

#include "mbox/theory/Scale.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    One note of a melodic motif: a note number of the scale's tuning (MIDI in
    12-TET, `octave * N + step` in N-TET) and its place in time, in any whole
    unit (the composition uses eighth notes). Silences are the gaps between
    the notes.
*/
struct MotifNote
{
    int note = 60;
    int start = 0;
    int length = 2;

    int end() const noexcept { return start + length; }
    friend bool operator== (const MotifNote&, const MotifNote&) = default;
};

using Motif = std::vector<MotifNote>;

/**
    Where a note sits in a scale: a degree counted from the tonic of octave 0
    (degree 9 of a heptatonic scale = the third of octave 1) and a chromatic
    alteration in steps of the tuning from that degree (0 for a note of the
    scale; a note outside the scale hangs on the degree just under it).
*/
struct DiatonicPosition
{
    int degree = 0;
    int alteration = 0;

    friend bool operator== (const DiatonicPosition&, const DiatonicPosition&) = default;
};

DiatonicPosition diatonicPosition (int note, const Scale& scale);
int noteAt (DiatonicPosition position, const Scale& scale);

/**
    The classic transformations of a motif (development techniques). They all
    keep the motif's own starting time and work in any tuning; "diatonic" ones
    move by degrees of the scale (the size of the intervals adapts to the key:
    a major third can become a minor one), "real" ones keep every interval
    exactly, in steps of the tuning (and may leave the key).
*/
namespace motif
{
    /** Sorted by start, shifted so that the motif starts at 0. */
    Motif normalised (Motif);

    /** From the first start to the last end. */
    int span (const Motif&) noexcept;

    Motif transposedReal (Motif, int steps);
    Motif transposedDiatonic (Motif, int degrees, const Scale&);

    /** Mirror around the first note: every interval changes direction, same size in steps. */
    Motif invertedReal (Motif);

    /**
        Mirror around the first note in the scale: a third up becomes a third
        down, in the key. Chromatic notes (and every note, when the first one
        is chromatic) mirror exactly, as in invertedReal.
    */
    Motif invertedDiatonic (Motif, const Scale&);

    /** Backwards in time: the last note first, rhythm and silences reversed. */
    Motif retrograde (Motif);

    /** Every start and length times num / den; nullopt when one would not be a whole number (or would vanish). */
    std::optional<Motif> rhythmScaled (Motif, int num, int den);

    /**
        The motif followed by `copies - 1` copies, each one `degrees` degrees
        above the previous one (below when negative). Tonal: the copies move
        in the scale (diatonic transposition). Real: each copy is the exact
        transposition that takes the first note to the degree a tonal sequence
        would reach, so the first notes follow the key and the intervals stay.
    */
    Motif sequence (const Motif&, int copies, int degrees, const Scale&, bool tonal);
} // namespace motif

enum class MotifVariationKind
{
    inversion,
    retrograde,
    retrogradeInversion,
    augmentation,
    diminution,
    sequence,
    transposition
};

struct MotifVariationOptions
{
    /** Interval of the sequences and transpositions, in degrees (+1 = a step up, -2 = a third down). */
    int degrees = 1;

    /** Number of statements in a sequence, the motif included (2 to 6). */
    int copies = 3;
};

struct MotifVariation
{
    MotifVariationKind kind = MotifVariationKind::inversion;
    bool tonal = true;          // diatonic (in the key) or real (exact intervals); the rhythmic ones are both
    std::string name;           // French, "Renversement tonal"
    std::string description;    // French, one sentence on what was done
    Motif notes;                // starts where the motif starts
};

/**
    The variations of a motif: tonal and real inversion, retrograde,
    retrograde inversion, augmentation and diminution (when the rhythm can be
    halved), tonal and real sequences, diatonic and real transpositions. A
    real version identical to its tonal one is left out (e.g. when the motif
    moves only by steps of the same size), and so is a variation identical to
    the motif itself. Empty for an empty motif.
*/
std::vector<MotifVariation> motifVariations (const Motif& motif, const Scale& key, const MotifVariationOptions& = {});

/** "seconde", "tierce"... "octave" for 1..7 degrees of a heptatonic scale, otherwise "N degrés". */
std::string degreeIntervalName (int degrees, int scaleSize);

} // namespace mbox::theory
