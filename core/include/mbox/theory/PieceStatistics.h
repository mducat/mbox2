#pragma once

#include "mbox/theory/FunctionalAnalysis.h"
#include "mbox/theory/Scale.h"

#include <array>
#include <map>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Statistics of a piece: which notes it uses, how its lines move, how its
    chords follow each other. Meant to show a composer their writing habits
    ("my melodies move by step 80 % of the time", "I always go ii -> V").

    Everything works in the piece's own division count (12, 19, 31-TET...),
    except the harmonic part (numerals, functions, root motions), which uses
    the functional model and therefore reads roots at their closest 12-TET step.
*/

/** One note of a line (melody or bass), times in quarter-note beats. */
struct StatsNote
{
    int note = 60;      // note number of the piece's tuning (MIDI in 12-TET)
    double start = 0.0;
    double length = 1.0;
};

/** One chord of the piece. */
struct StatsChord
{
    Chord chord;
    std::vector<int> notes; // voicing (note numbers, ascending); empty: root position from the chord
    double beats = 4.0;
};

struct PieceInput
{
    int divisions = kDefaultDivisions;
    Key home;                     // key the piece starts in (functional analysis)
    std::vector<StatsChord> chords;

    /**
        Lines written by the composer. An empty melody is read from the top
        voice of the chords, an empty bass from their lowest note (see
        PieceStatistics::melodyFromChords / bassFromChords).
    */
    std::vector<StatsNote> melody, bass;
};

/** Where pitch statistics come from. */
enum class StatsVoice
{
    chords,
    melody,
    bass
};

/** Root motion between two chords, by the interval the root moves (Schoenberg's classes). */
enum class RootMotion
{
    fifthDown, // up a fourth: "strong" (ascending in Schoenberg's sense)
    thirdDown, // strong
    stepUp,    // "superstrong"
    stepDown,  // superstrong
    fifthUp,   // "weak" (descending)
    thirdUp,   // weak
    tritone,
    same,      // same root (another quality or inversion)
    count
};

/** French label: "quinte descendante", "tierce montante"... */
const char* rootMotionName (RootMotion) noexcept;

/** Schoenberg's class of a root motion: 0 strong, 1 superstrong, 2 weak, 3 other (tritone, same root). */
int rootMotionStrength (RootMotion) noexcept;

/** Root motion from one root to the next (12-TET reading). */
RootMotion rootMotion (PitchClass from, PitchClass to) noexcept;

/** Melodic intervals of one line. */
struct IntervalStatistics
{
    std::map<int, int> counts; // signed interval in steps (+ up) -> how many times
    int total = 0;
    int repeated = 0;   // unison
    int steps = 0;      // up to a major second (conjunct motion)
    int leaps = 0;      // more than a major second
    int up = 0, down = 0;
    int largest = 0;    // signed, largest in absolute value
    double meanSize = 0.0; // mean absolute size, in steps
};

/** A chord-to-chord move counted in the piece ("ii7 -> V7"). */
struct Succession
{
    std::vector<std::string> numerals; // 2 (or 3) numerals, root position
    int count = 0;
    std::vector<int> at;               // index of the first chord of each occurrence
};

struct PieceStatistics
{
    int divisions = kDefaultDivisions;

    // -- Pitches ------------------------------------------------------------------

    /** Time (beats) each pitch class sounds, per source; divisions entries each. */
    std::vector<double> chordPitches, melodyPitches, bassPitches;

    bool melodyFromChords = false; // no melody written: top voice of the chords
    bool bassFromChords = false;   // no bass written: lowest note of the chords

    int lowestMelody = 0, highestMelody = 0; // range of the melody (note numbers), equal when empty
    int lowestBass = 0, highestBass = 0;

    const std::vector<double>& pitches (StatsVoice v) const noexcept
    {
        return v == StatsVoice::melody ? melodyPitches : v == StatsVoice::bass ? bassPitches : chordPitches;
    }

    /** Sum of the three sources. */
    std::vector<double> allPitches() const;

    // -- Lines --------------------------------------------------------------------

    IntervalStatistics melodyIntervals, bassIntervals;

    /** Note values of the melody: length in beats -> count (written melody only). */
    std::map<double, int> melodyDurations;

    // -- Harmony ------------------------------------------------------------------

    FunctionalAnalysis analysis;

    std::array<int, static_cast<std::size_t> (RootMotion::count)> rootMotions {};
    int motionCount = 0; // chord changes counted (= number of chords - 1)

    /** Function transitions, [from][to], indices of HarmonicFunction (T, SD, D). */
    std::array<std::array<int, 3>, 3> functionMoves {};

    /** Numerals used (root position) -> count, and the successions, most frequent first. */
    std::vector<std::pair<std::string, int>> numerals;
    std::vector<Succession> pairs, triples;

    /** Chord qualities by symbol ("m7", "" for major...) -> count, most frequent first. */
    std::vector<std::pair<std::string, int>> qualities;

    /** Chord origins (ChordOrigin) and inversions (0..3) -> count. */
    std::array<int, 5> origins {};
    std::array<int, 4> inversions {};

    /** Chord durations (beats) -> count: the harmonic rhythm. */
    std::map<double, int> chordDurations;

    double totalBeats = 0.0;
};

/** Computes every statistic of a piece. */
PieceStatistics computePieceStatistics (const PieceInput&);

/** Interval statistics of a sequence of notes (in the given division count). */
IntervalStatistics intervalStatistics (const std::vector<int>& notes, int divisions);

} // namespace mbox::theory
