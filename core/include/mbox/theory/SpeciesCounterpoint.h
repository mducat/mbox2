#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mbox::theory
{

/**
    Species counterpoint (Fux, Gradus ad Parnassum, 1725): a second voice
    written against a cantus firmus of whole notes, one bar per cantus note.

      1. note contre note: one whole note per bar, consonances only;
      2. deux notes contre une: halves, the second may be a passing dissonance;
      3. quatre notes contre une: quarters, passing / neighbour notes, cambiata;
      4. syncopes: halves tied over the bar line, dissonant suspensions that
         resolve down by step (7-6, 4-3; 2-3 in the lower voice);
      5. contrepoint fleuri: a free mix of the four, with pairs of eighths.

    The exercise is modal and diatonic: notes are spelled (staff position +
    alteration), so intervals are told by their spelling (a diminished fifth
    is not a perfect fifth, whatever the tuning). The same exercise works in
    every N-TET: CpPitch::noteNumber() gives the note of an N-division
    octave (meantone-like spelling: a sharp is 7 fifths minus 4 octaves), so
    the counterpoint is heard and measured in the current tuning.
*/
enum class Species
{
    first = 1,
    second,
    third,
    fourth,
    fifth
};

/** "1re espèce" ... */
std::string speciesName (Species);

/** One line on what the species is about ("Note contre note : uniquement des consonances."). */
std::string speciesSummary (Species);

/** The six modes of the exercises (white-note finals). */
enum class CounterpointMode
{
    dorian,     // final D
    phrygian,   // final E
    lydian,     // final F
    mixolydian, // final G
    aeolian,    // final A
    ionian      // final C
};

/** "Dorien", "Phrygien"... */
std::string_view counterpointModeName (CounterpointMode) noexcept;

/** Letter index of the final (C = 0 ... B = 6): D for Dorian... */
int modeFinalLetter (CounterpointMode) noexcept;

/** Mode whose final is `letter` (C = 0 ... B = 6); B (no mode) gives Phrygian's neighbour, Aeolian. */
CounterpointMode modeOfFinal (int letter) noexcept;

/** A spelled note: staff position + alteration. */
struct CpPitch
{
    int diatonic = 28; // octave * 7 + letter (C = 0 ... B = 6): middle C (C4) = 28
    int alter = 0;     // +1 sharp, -1 flat

    constexpr int letter() const noexcept { const int r = diatonic % 7; return r < 0 ? r + 7 : r; }
    constexpr int octave() const noexcept { return (diatonic - letter()) / 7; }

    /** Position on the line of fifths (C = 0, G = 1, F = -1, F# = 6...). */
    int lineOfFifths() const noexcept;

    /** Note number in an N-division octave, middle C = 5 * N (MIDI in 12-TET). */
    int noteNumber (int divisions) const noexcept;

    /** "D4", "Do#4" (current note naming). */
    std::string name() const;

    friend constexpr bool operator== (const CpPitch&, const CpPitch&) noexcept = default;
};

/** Pitch from a letter (C = 0 ... B = 6), an octave (4 = middle C's) and an alteration. */
constexpr CpPitch cpPitch (int letter, int octave, int alter = 0) noexcept { return { octave * 7 + letter, alter }; }

/** An interval between two spelled notes, from the lower to the upper. */
struct CpInterval
{
    int generic = 0; // 0 = unison, 1 = second ... 7 = octave, 9 = tenth (compound kept)
    int fifths = 0;  // distance on the line of fifths: 0 = perfect unison / octave, 1 = fifth, 3 = major sixth...

    int simple() const noexcept { return generic % 7; }
    bool isPerfect() const noexcept;    // unison, fifth, octave (and compounds), perfect ones only
    bool isConsonant() const noexcept;  // perfect, or major / minor third or sixth (the fourth is a dissonance)
    bool isUnisonOrOctave() const noexcept { return simple() == 0 && fifths == 0; }
    bool isFifth() const noexcept { return simple() == 4 && fifths == 1; }
    bool isTritone() const noexcept;    // augmented fourth or diminished fifth

    /** "sixte majeure", "quinte diminuée", "dixième mineure"... */
    std::string name() const;

    /** Figure written between the staves: "8", "6", "10"... */
    std::string figure() const { return std::to_string (generic + 1); }
};

/** Interval between two notes, whichever is higher (lower to upper; equal notes give a unison). */
CpInterval intervalBetween (const CpPitch& a, const CpPitch& b) noexcept;

/** true if a sounds higher than b (by staff position, then alteration). */
bool isAbove (const CpPitch& a, const CpPitch& b) noexcept;

/** A classical cantus firmus (Fux's, one per mode). */
struct CantusFirmus
{
    std::string_view name;
    CounterpointMode mode;
    std::vector<CpPitch> notes;
};

const std::vector<CantusFirmus>& classicCantusFirmi();

/** Ticks of one bar (one cantus note): 8 eighths of a 2/2 bar. */
inline constexpr int kCpTicksPerBar = 8;

/** One note of the counterpoint. A note crossing a bar line is written as tied notes. */
struct CpNote
{
    CpPitch pitch;
    int start = 0;  // ticks from the start of the exercise (kCpTicksPerBar per bar)
    int length = kCpTicksPerBar;

    int end() const noexcept { return start + length; }
    friend bool operator== (const CpNote&, const CpNote&) noexcept = default;
};

struct CounterpointExercise
{
    std::vector<CpPitch> cantus;  // one whole note per bar
    CounterpointMode mode = CounterpointMode::dorian;
    Species species = Species::first;
    bool above = true;            // the counterpoint is written above the cantus (false: under it)
};

/** Rules checked by checkCounterpoint(). */
enum class CpRule
{
    rhythm,               // note values that do not belong to the species, silence in the middle
    incomplete,           // bars without a note at the end
    badStart,             // the first interval is not a perfect consonance (unison, fifth, octave; no fifth under the cantus)
    badEnding,            // the last interval is not a unison / an octave
    cadence,              // no sixth -> octave / third -> unison by contrary steps with a leading tone
    harmonicDissonance,   // a dissonance where only consonances are allowed
    strongBeatDissonance, // a dissonance attacked on the downbeat
    unresolvedDissonance, // a weak-beat dissonance that is neither a passing note, a neighbour nor a cambiata
    badSuspension,        // a dissonant suspension that does not resolve down by step to a consonance
    forbiddenSuspension,  // 2-1 in the upper voice, 7-8 in the lower voice
    weakSuspension,       // 4-5 in the lower voice
    parallelFifths,
    parallelOctaves,      // octaves or unisons
    contraryPerfect,      // fifth to fifth / octave to octave by contrary motion
    strongBeatParallels,  // perfect consonances of the same kind on successive downbeats (or upbeats in 4th species)
    hiddenPerfect,        // a fifth / an octave reached by similar motion
    unison,               // a unison inside the exercise, on a downbeat
    voiceCrossing,
    wideSpacing,          // more than a twelfth between the voices
    parallelImperfects,   // more than three parallel thirds / sixths in a row
    repeatedNote,
    forbiddenLeap,        // augmented / diminished interval, seventh, more than an octave, chromatic semitone
    sixthLeap,            // major sixth, descending minor sixth
    unrecoveredLeap,      // a leap of a fifth or more not followed by a change of direction
    consecutiveLeaps,     // two large leaps in the same direction
    outlinedTritone,      // the line outlines a tritone between two turning points
    repeatedClimax,       // the highest note comes back
    wideRange,            // more than a tenth from the lowest to the highest note
    foreignNote,          // a note outside the mode (other than the leading tone at the cadence, B flat)
    brokenSyncopation,    // 4th species: a half not tied over the bar line
    badTie,               // 5th species: a short value tied to a longer one
    badEighths,           // 5th species: eighths not in a stepwise pair on a weak beat
    monotonousRhythm,     // 5th species: the same rhythm three bars in a row
};

enum class CpSeverity
{
    error,
    warning
};

struct CpIssue
{
    CpRule rule;
    CpSeverity severity;
    int bar = 0;            // bar (cantus note) where it happens
    std::vector<int> notes; // involved notes of the counterpoint (indices into the line)
    bool cantus = false;    // the cantus note of `bar` is involved too (an interval)
    std::string title;      // "Quintes parallèles"
    std::string detail;     // "mesure 4 : Ré4 / Sol3 → Mi4 / La3"
    std::string explanation;
};

/**
    Checks a counterpoint written against a cantus firmus and returns the
    issues, ordered by bar. `line` is sorted by start and its notes do not
    overlap; it may start with a rest (half a bar at most, not in the first
    species) and must have no rest after that.

    With `complete` false the line is a beginning being written: rules that
    need the notes after the last one (resolution of the last dissonance,
    recovery of the last leap, ending, climax) are left out, so the result
    only holds faults already made. The cadence is checked once the line
    reaches the last bar.
*/
std::vector<CpIssue> checkCounterpoint (const CounterpointExercise& exercise, const std::vector<CpNote>& line,
                                        bool complete = true);

/** Same, counting only: {errors, warnings}. Faster (no text). */
std::pair<int, int> countCounterpointIssues (const CounterpointExercise& exercise, const std::vector<CpNote>& line,
                                             bool complete = true);

/** Mark out of 20 for a checked exercise: 20, minus 3 per error and 1 per warning (at least 0). */
int counterpointMark (const std::vector<CpIssue>& issues) noexcept;

/** Range searched for the counterpoint: a tenth above / under the cantus (diatonic positions, inclusive). */
std::pair<int, int> counterpointRange (const CounterpointExercise& exercise);

/**
    Note values that the species allows for a note starting at `tick` (its
    length in ticks), the most usual first. Empty past the end.
*/
std::vector<int> counterpointLengthsAt (const CounterpointExercise& exercise, int tick);

/** Same, for the note after `line` (`startTick` when the line is empty: 0, or half a bar after a rest). */
std::vector<int> nextCounterpointLengths (const CounterpointExercise& exercise, const std::vector<CpNote>& line,
                                          int startTick = 0);

/**
    Pitches that can be written next (at the end of `line`, or at `startTick`
    when it is empty, lasting `length` ticks) without making an error: the
    hint of the guided exercise. Ordered from the lowest.
*/
std::vector<CpPitch> possibleNextPitches (const CounterpointExercise& exercise, const std::vector<CpNote>& line,
                                          int length, int startTick = 0);

/**
    Writes a counterpoint against the cantus: a correct line (no error), with
    as few warnings as the search finds. `variant` gives other solutions
    (same value, same line). Empty if none was found (a cantus that cannot
    be set, e.g. one leaping a tritone).
*/
std::vector<CpNote> writeCounterpoint (const CounterpointExercise& exercise, int variant = 0);

} // namespace mbox::theory
