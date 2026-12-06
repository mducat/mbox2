#pragma once

#include "mbox/theory/Modulation.h"
#include "mbox/theory/Progressions.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    "What comes next?": ranked suggestions for the chord to write after a
    given chord of a progression, with the reason behind each one (French
    labels, for the UI). Used by the composition widget.

    The progression is first split into keys (analyseKeys), so the chord is
    heard in its local key. Then the candidates are:
      - functional motions of that key (motionStrength): cadences (parfaite,
        plagale, rompue, demi-cadence), fifth descents, pre-dominants,
        borrowed chords and chromatic pre-dominants (N6, augmented sixths);
      - secondary dominants (V7/x) of the good next chords;
      - tritone substitutions (subV7) of every suggested dominant seventh;
      - modulations to the closely related keys: when the current chord
        belongs to the new key it is the pivot and the new key's V7 follows,
        otherwise a pivot chord shared by both keys is suggested.

    Inserting between two chords also rewards the candidates that lead well
    into the chord that follows. Harmony is 12-TET (like Harmony.h): chords of
    another division count are read at their closest 12-TET root.
*/

/** Why a chord is suggested (also what the UI colours it by). */
enum class SuggestionKind
{
    Start,               // first chord of the progression
    Cadence,             // parfaite, plagale, rompue, demi-cadence
    Functional,          // other usual motions (fifth descent, pre-dominant...)
    Borrowed,            // modal mixture
    Chromatic,           // Neapolitan, augmented sixths
    SecondaryDominant,   // V7/x
    TritoneSubstitution, // subV7
    Modulation           // pivot chord or dominant of a related key
};

struct ChordSuggestion
{
    Chord chord;                     // 12-TET, root + quality
    int inversion = 0;               // 0 = root position (only the cadential 6/4 and N6 are inverted)
    Key key;                         // key `numeral` is written in (the new key for a modulation)
    std::string numeral;             // "V7", "V7/ii", "subV7", "I6/4"
    std::string symbol;              // "G7", "Db7", "C/G"
    std::string homeNumeral;         // numeral in the key passed as `home` (for the score), may equal numeral
    SuggestionKind kind = SuggestionKind::Functional;
    std::string label;               // "Cadence parfaite", "Substitution tritonique"...
    std::string reason;              // one sentence explaining the choice
    double score = 0.0;              // 0..1, higher = more expected
    std::optional<Key> modulatesTo;  // set for SuggestionKind::Modulation

    /** Bass pitch class (12-TET): the root moved by the inversion. */
    PitchClass bass() const;
};

struct SuggestionRequest
{
    std::vector<Chord> chords;   // the progression (any division count)
    std::vector<int> inversions; // optional, one per chord (0 when missing)
    int after = -1;              // suggest the chord to insert after this index (-1: at the start)
    Key home;                    // the key the piece starts in (state key)
    int maxSuggestions = 10;
};

/** What the suggestions were computed from, for the UI ("après Dm7 (ii7) en C majeur"). */
struct SuggestionContext
{
    Key localKey;                      // key of the chord at `after` (home at the start)
    std::optional<RomanChord> current; // that chord in its key (nullopt: start, or foreign chord)
};

struct SuggestionResult
{
    SuggestionContext context;
    std::vector<ChordSuggestion> suggestions; // best first, no two with the same symbol
};

SuggestionResult suggestNextChords (const SuggestionRequest& request);

/** "Cadence", "Emprunt"...: short French name of a kind. */
const char* suggestionKindName (SuggestionKind kind) noexcept;

/**
    Voices `chord` (any division count) with `bass` in the bass, close to the
    previous chord: the bass goes to the closest octave of the previous bass
    (kept between G2 and A3), and the upper voices take the keyboard voicing
    (keyboardVoicings) that moves the least. Without a previous chord, a close
    position from the octave of C3. Notes are note numbers of the chord's
    division count, ascending.
*/
std::vector<int> voiceAfter (const Chord& chord, PitchClass bass, const std::vector<int>& previousNotes);

} // namespace mbox::theory
