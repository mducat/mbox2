#pragma once

#include "mbox/theory/FunctionalAnalysis.h"
#include "mbox/theory/Scale.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Chord-scale theory: which scale to play over each chord of a progression,
    and which of its notes to avoid.

    A chord-scale is a scale on the chord's root that holds every chord tone
    (D Dorian over Dm7, G Mixolydian over G7). Its other notes are either
    available tensions (9, 11, 13 and their alterations) or avoid notes: a
    note a half step above a chord tone that is not a chord tone itself (the
    4 of Ionian over the major third, the b6 of Aeolian over the fifth, the
    b2 of Phrygian over the root). On a dominant chord, b9 and b13 are
    tensions, not avoid notes.

    The scales are ranked in context, from the functional analysis of the
    progression (analyseFunctions):
    - a diatonic chord prefers the mode of its local key (iii in C: E Phrygian);
    - a dominant that resolves takes the scale of the key it points to
      (E7 -> Am: A harmonic minor, so E Phrygian dominant; altered scales
      come next);
    - a borrowed chord takes the parallel key (Bb7 in C: Bb Mixolydian);
    - notes of the melody written over the chord must belong to the scale.

    Every built-in scale usable in the tuning is a candidate (scales native to
    19- or 31-TET included), so the result works in any N-TET: chord tones and
    scales are realised in the chord's own division count.
*/

/** What a note of a chord-scale does over the chord. */
enum class ChordScaleRole
{
    ChordTone,
    Tension, // available tension (9, #11, 13, b9 on a dominant...)
    Avoid    // a half step above a chord tone: to pass through, not to hold
};

struct ChordScaleNote
{
    PitchClass pitch;
    int steps = 0;              // above the chord root, in steps of the chord's divisions
    std::string label;          // "1", "b3", "5", "b7" for chord tones; "9", "#11", "b13" for the others
    ChordScaleRole role = ChordScaleRole::Tension;
    bool characteristic = false; // the note that sets the mode apart (6 of Dorian, #4 of Lydian...)
    bool outsideKey = false;     // not in the scale of the context (local key, target key...)
    bool inMelody = false;       // the written melody plays it over the chord
    std::string avoidReason;     // "demi-ton au-dessus de la tierce" for avoid notes
};

struct ChordScale
{
    Scale scale;                 // tonic = the chord root
    std::string name;            // "sol mixolydien", "mi phrygien dominant"
    std::string source;          // "mode V de do majeur", "mode VII de la mineur mélodique" (empty for a parent scale)
    std::vector<ChordScaleNote> notes; // in scale order, from the root
    std::string reason;          // why it is proposed here (French)
    double score = 0.0;          // 0..1, the best one gets 1
    int outsideCount = 0;        // notes outside the context scale
    int melodyMisses = 0;        // melody notes the scale does not hold
    bool omitsFifth = false;     // a dominant seventh played without its fifth (altered, whole-tone scales)

    int avoidCount() const noexcept;

    /** Labels of the avoid notes, "11" or "4, b13". Empty when there are none. */
    std::string avoidLabels() const;

    /** Labels of the available tensions: "9, 11, 13". */
    std::string tensionLabels() const;
};

/** Where a chord stands: what its scales are compared with. */
struct ChordScaleContext
{
    Key key;                         // local key (12-TET tonic)
    ChordOrigin origin = ChordOrigin::Diatonic;
    bool explained = true;           // the key explains the chord
    std::optional<Chord> target;     // for a dominant-type chord: the chord it resolves to (or would)
    std::vector<PitchClass> melody;  // melody notes heard over the chord (any divisions)
    std::string numeral;             // "ii7", "V7/ii" (for the reason texts)
};

/**
    Scales for one chord, best first, at most `maxScales`, distinct as sets of
    notes. Sets that cannot hold the chord tones are left out.
*/
std::vector<ChordScale> chordScales (const Chord& chord, const ChordScaleContext& context, int maxScales = 6);

/** One chord of a progression and its scales. */
struct ChordScaleChoice
{
    ChordScaleContext context;
    std::string contextLabel;        // "ii7 de do majeur", "V7/ii → ré mineur", "emprunt à do mineur"
    std::string referenceLabel;      // the scale the notes are compared with: "do majeur", "ré mineur harmonique"
    std::vector<ChordScale> scales;
};

struct ChordScaleRequest
{
    std::vector<Chord> chords;                      // any divisions (all the same)
    std::vector<std::optional<PitchClass>> basses;  // lowest note of each chord (optional, empty = root position)
    std::vector<std::vector<PitchClass>> melody;    // melody notes over each chord (optional)
    Key home;                                       // key the piece starts in
    int maxScales = 6;
};

/** The scales of every chord of a progression, each in its local key (analyseFunctions). */
std::vector<ChordScaleChoice> progressionChordScales (const ChordScaleRequest& request);

/** The context scale of a chord: the local key, the target key of a dominant, the parallel key... */
Scale contextScale (const ChordScaleContext& context, int divisions);

} // namespace mbox::theory
