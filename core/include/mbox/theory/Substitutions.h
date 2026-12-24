#pragma once

#include "mbox/theory/Modulation.h"
#include "mbox/theory/Reharmonization.h"

#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Reharmonisation of an existing progression: around a chosen chord, the
    usual substitutions of tonal and jazz harmony, each one a proposal that
    replaces one to three chords of the progression by new chords lasting
    exactly as long (French labels and explanations, for the UI).

    The progression is first split into keys (analyseKeys) so each chord is
    heard in its local key. Then, around the chosen chord:
      - dominants: tritone substitution (subV7), backdoor dominant (iv7 - bVII7),
        Aeolian cadence (bVI - bVII - I);
      - preparations of the next chord: secondary dominant, ii - V (also
        ii - subV), chain of dominants, Coltrane changes (cycle of major thirds);
      - passing chords: diminished seventh between two chords a whole step
        apart (or vii°7 of the next chord), common-tone diminished, line cliché
        (Am - Am(maj7) - Am7 - Am6), tonic / dominant pedal;
      - colour: diatonic substitution (same function: I / vi / iii, IV / ii,
        V / vii°), modal borrowing, chromatic mediants, Neapolitan sixth and
        augmented sixth instead of a pre-dominant.

    When the progression carries a melody, every proposal is checked against
    it: the share of the melody (weighted by length, strong beats first) that
    the new chords hold as chord tones or available tensions. Proposals that
    clash with the melody more than the original chords are dropped, the
    others are ranked with it.

    Harmony is 12-TET (like Harmony.h): chords and melody notes of another
    division count are read at their closest 12-TET pitch; the caller
    realises the proposed chords back in N.
*/

enum class ReharmTechnique
{
    TritoneSubstitution,  // G7 -> Db7
    Backdoor,             // G7 -> Fm7 - Bb7 -> C
    AeolianCadence,       // G7 -> Ab - Bb -> C
    SecondaryDominant,    // ... - A7 -> Dm
    TwoFive,              // ... - Em7 - A7 -> Dm (or ii - subV)
    DominantChain,        // E7 - A7 - D7 - G7 -> C
    ColtraneChanges,      // Dm7 G7 -> Eb7 Ab B7 E G7 -> C
    PassingDiminished,    // C - C#°7 - Dm
    CommonToneDiminished, // C - C°7 - C
    LineCliche,           // Am - Am(maj7) - Am7 - Am6
    Pedal,                // C - F/C - G/C - C
    DiatonicSubstitution, // C -> Am, F -> Dm
    ModalBorrowing,       // F -> Fm, Am -> Ab
    ChromaticMediant,     // C -> E, Ab, Eb, A
    ChromaticPredominant  // F -> Db/F (N6), Ab Ger+6
};

/** Families of techniques (what the UI colours a proposal by). */
enum class ReharmFamily
{
    Dominant,    // substitutes for a dominant
    Preparation, // chords that lead into the next chord
    Passing,     // passing chords, pedals, chromatic lines
    Colour       // other chords of the same function, borrowed or chromatic
};

ReharmFamily familyOf (ReharmTechnique technique) noexcept;

/** Short French name ("Substitution tritonique"), UTF-8. */
const char* reharmTechniqueName (ReharmTechnique technique) noexcept;

/** French name of a family ("Dominantes", "Préparations"...), UTF-8. */
const char* reharmFamilyName (ReharmFamily family) noexcept;

/** A chord of a proposal. */
struct ReharmChord
{
    Chord chord;           // 12-TET, root + quality
    PitchClass bass;       // 12-TET bass (the root unless inverted or over a pedal)
    int beats = 4;         // duration in quarter-note beats (>= 1)
    std::string numeral;   // in the local key: "subV7", "V7/ii", "bVII7", "IV/I"
    std::string symbol;    // "Db7", "F/C"
    int keptFrom = -1;     // index of the original chord when this one is kept as it was (-1: a new chord)
};

struct ReharmProposal
{
    ReharmTechnique technique = ReharmTechnique::TritoneSubstitution;
    std::string label;   // "Substitution tritonique", "ii – V vers Dm"
    std::string reason;  // one or two sentences: what changes and why it works
    int first = 0, last = 0;          // replaced chords of the progression, inclusive
    std::vector<ReharmChord> chords;  // the new chords, as long in total as the replaced ones
    double score = 0.0;               // 0..1, higher = more idiomatic here
    double melodyFit = -1.0;          // 0..1, share of the melody the new chords hold (-1: no melody there)
    double originalFit = -1.0;        // same for the replaced chords

    /** "Db7 – C" style summary of the new chords. */
    std::string symbols() const;
    /** "subV7 – I" style summary. */
    std::string numerals() const;
};

struct ReharmRequest
{
    std::vector<Chord> chords;     // the progression (any division count)
    std::vector<int> inversions;   // optional, one per chord (0 when missing)
    std::vector<int> beats;        // optional, one per chord (4 when missing)
    int selected = 0;              // the chord to reharmonise (proposals replace it, possibly with its neighbours)
    Key home;                      // the key the piece starts in
    std::vector<MelodyNote> melody; // optional: times in beats from the start of the progression
    int divisions = kDefaultDivisions; // of the melody note numbers
    int maxProposals = 16;
};

struct ReharmResult
{
    Key localKey;                         // key of the selected chord
    std::optional<RomanChord> current;    // the selected chord in that key (nullopt: foreign chord)
    std::vector<ReharmProposal> proposals; // best first, at most two per technique, no duplicates
};

ReharmResult suggestReharmonizations (const ReharmRequest& request);

/** Roman numeral of any 12-TET chord in a key, root position: as the key's map spells it, else from its root and quality ("bIIIM7"). */
std::string numeralIn (const Key& key, const Chord& chord);

/**
    Share (0..1) of the melody notes sounding over [start, start + beats) that
    `chord` holds: chord tones count fully, available tensions (9, 11, 13 and
    the altered tensions of a dominant) almost, short notes off the beat a
    little; -1 when no melody note sounds there. Notes in `divisions` steps,
    read at their closest 12-TET pitch.
*/
double melodyFit (const Chord& chord, const std::vector<MelodyNote>& melody, double start, double beats,
                  int divisions = kDefaultDivisions);

} // namespace mbox::theory
