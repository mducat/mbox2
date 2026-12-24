#pragma once

#include "mbox/theory/ChordSymbol.h"
#include "mbox/theory/Harmony.h"

#include <string>
#include <string_view>
#include <vector>

namespace mbox::theory
{

/**
    A library of famous progressions (anatole, Pachelbel, 12-bar blues, rhythm
    changes, Andalusian cadence...): written out in any key to be inserted in a
    piece, and recognised in an existing one, whatever its key.

    The functional model behind it works in 12-TET, like FunctionalAnalysis:
    chords of other division counts are read at their closest 12-TET step.
*/

enum class ProgressionFamily
{
    Jazz,
    Blues,
    Pop,        // pop and rock
    Traditional // baroque grounds, flamenco, folk songs
};

/** French, for the UI: "Jazz", "Blues", "Pop et rock", "Baroque et traditions". */
const char* familyName (ProgressionFamily family) noexcept;

struct FamousProgression
{
    std::string id;          // "pachelbel": stable, for tests and saved settings
    std::string name;        // "Canon de Pachelbel"
    ProgressionFamily family = ProgressionFamily::Jazz;
    Mode mode = Mode::Major;
    std::string numerals;    // "I – V – vi – iii – IV – I – IV – V"
    std::string chords;      // with bar lines (see parseChordProgression), in C major or A minor
    std::string description; // French, for the UI
    std::string examples;    // well-known pieces that use it (may be empty)

    /** Other ways of playing it, recognised as the same progression (same writing and key as `chords`). */
    std::vector<std::string> variants;

    /**
        A form (12-bar blues, 32-bar AABA) is recognised by what sounds in each
        bar, so that substitutions and turnarounds do not hide it; the others by
        the order of their chords, whatever their durations.
    */
    bool form = false;

    /** Times in a row it must be heard to be recognised (2 or 3 for three-chord loops, which are otherwise everywhere). */
    int minRepeats = 1;
};

/** The whole library, by family. */
const std::vector<FamousProgression>& famousProgressions();

/** nullptr if there is none. */
const FamousProgression* findFamousProgression (std::string_view id);

/** The key to write a progression in for a piece in `piece`: that key, or its relative when the modes differ (A minor for C major). */
Key keyForProgression (const FamousProgression& progression, const Key& piece);

/**
    The progression in the key of `tonic` (its mode is the progression's own),
    spelled by degree (bVII of C is Bb, not A#), in the current note naming.
    Every bar of the library becomes one bar of `meter`, and every chord has its
    duration (never 0). A chord held for several bars is one entry per bar.
*/
ParsedProgression realiseFamous (const FamousProgression& progression, PitchClass tonic, const TimeSignature& meter = {});

/** A famous progression found in a piece. */
struct FamousMatch
{
    const FamousProgression* progression = nullptr; // into famousProgressions()
    Key key;                 // key it is heard in (not always the piece's: a ii-V-I towards another degree)
    int first = 0, last = 0; // chord indices, inclusive, all repeats together
    int startTick = 0, endTick = 0;
    int repeats = 1;         // times it is played in a row
    bool exact = true;       // false: some chords are substituted or added
};

/**
    Finds the famous progressions of a piece, in order. Triads and sevenths
    are taken for each other (C for Cmaj7 or C7), not major and minor. Long
    progressions may have a chord replaced or added. When readings overlap,
    the forms are kept first, then the longest reading: the ii-V-I inside a
    rhythm changes is not listed on its own.

    `ticks`: duration of each chord (<= 0: one bar of `meter`).
*/
std::vector<FamousMatch> recogniseFamous (const std::vector<Chord>& chords, const std::vector<int>& ticks,
                                          const TimeSignature& meter = {});

} // namespace mbox::theory
