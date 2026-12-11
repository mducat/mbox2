#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "mbox/theory/PieceStatistics.h"

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };

    StatsChord ch (int root, const ChordQuality& q, std::vector<int> notes = {}, double beats = 4.0)
    {
        return { Chord (PitchClass (root), q), std::move (notes), beats };
    }
} // namespace

TEST_CASE ("intervalStatistics counts steps, leaps and direction")
{
    const auto s = intervalStatistics ({ 60, 62, 64, 64, 67, 60 }, 12);
    CHECK (s.total == 5);
    CHECK (s.repeated == 1);
    CHECK (s.steps == 2);
    CHECK (s.leaps == 2);
    CHECK (s.up == 3);
    CHECK (s.down == 1);
    CHECK (s.largest == -7);
    CHECK (s.counts.at (2) == 2);
    CHECK_THAT (s.meanSize, Catch::Matchers::WithinAbs (14.0 / 5.0, 1e-9));
}

TEST_CASE ("intervalStatistics uses the whole tone of the tuning in 31-TET")
{
    // 5 steps of 31-TET = a whole tone (conjunct), 8 steps = a minor third (leap).
    const auto s = intervalStatistics ({ 155, 160, 168 }, 31);
    CHECK (s.steps == 1);
    CHECK (s.leaps == 1);
}

TEST_CASE ("rootMotion follows Schoenberg's classes")
{
    CHECK (rootMotion (PitchClass (2), PitchClass (7)) == RootMotion::fifthDown); // D -> G
    CHECK (rootMotion (PitchClass (0), PitchClass (9)) == RootMotion::thirdDown); // C -> A
    CHECK (rootMotion (PitchClass (5), PitchClass (7)) == RootMotion::stepUp);
    CHECK (rootMotion (PitchClass (0), PitchClass (7)) == RootMotion::fifthUp);
    CHECK (rootMotion (PitchClass (0), PitchClass (6)) == RootMotion::tritone);
    CHECK (rootMotionStrength (RootMotion::fifthDown) == 0);
    CHECK (rootMotionStrength (RootMotion::stepDown) == 1);
    CHECK (rootMotionStrength (RootMotion::thirdUp) == 2);
    // 19-TET roots are read at their closest 12-TET step: D (3) -> G (11).
    CHECK (rootMotion (PitchClass (3, 19), PitchClass (11, 19)) == RootMotion::fifthDown);
}

TEST_CASE ("computePieceStatistics counts the chords of a ii-V-I-vi loop")
{
    PieceInput in;
    in.home = cMajor;
    in.chords = { ch (2, chords::minor7, { 50, 53, 57, 60 }), ch (7, chords::dominant7, { 43, 53, 59, 62 }),
                  ch (0, chords::major7, { 48, 52, 55, 59 }), ch (9, chords::minor7, { 45, 52, 55, 60 }, 2.0),
                  ch (2, chords::minor7, { 50, 53, 57, 60 }), ch (7, chords::dominant7, { 43, 53, 59, 62 }),
                  ch (0, chords::major7, { 48, 52, 55, 59 }) };

    const auto s = computePieceStatistics (in);
    CHECK (s.motionCount == 6);
    CHECK (s.rootMotions[static_cast<std::size_t> (RootMotion::fifthDown)] == 5); // ii-V, V-I, vi-ii twice...
    CHECK (s.rootMotions[static_cast<std::size_t> (RootMotion::thirdDown)] == 1); // I-vi

    REQUIRE (! s.pairs.empty());
    CHECK (s.pairs.front().numerals == std::vector<std::string> { "ii7", "V7" });
    CHECK (s.pairs.front().count == 2);
    CHECK (s.pairs.front().at == std::vector<int> { 0, 4 });
    REQUIRE (! s.triples.empty());
    CHECK (s.triples.front().numerals == std::vector<std::string> { "ii7", "V7", "IM7" });
    CHECK (s.triples.front().count == 2);

    CHECK (s.functionMoves[1][2] == 2); // SD -> D
    CHECK (s.functionMoves[2][0] == 2); // D -> T
    CHECK (s.qualities.front().first == "m7");
    CHECK (s.qualities.front().second == 3);
    CHECK (s.chordDurations.at (4.0) == 6);
    CHECK (s.chordDurations.at (2.0) == 1);
    CHECK_THAT (s.totalBeats, Catch::Matchers::WithinAbs (26.0, 1e-9));

    // No line written: the melody is the top voice, the bass the lowest note.
    CHECK (s.melodyFromChords);
    CHECK (s.bassFromChords);
    CHECK (s.melodyIntervals.total == 6);
    CHECK (s.highestMelody == 62);
    CHECK (s.lowestBass == 43);
    // D sounds in ii7 (twice: D3 and... only one D), in V7 (D4): weighted by duration.
    CHECK_THAT (s.chordPitches[2], Catch::Matchers::WithinAbs (16.0, 1e-9));
}

TEST_CASE ("computePieceStatistics reads the written melody, weighted by duration")
{
    PieceInput in;
    in.home = cMajor;
    in.chords = { ch (0, chords::major) };
    in.melody = { { 64, 1.0, 1.0 }, { 60, 0.0, 1.0 }, { 67, 2.0, 2.0 } };

    const auto s = computePieceStatistics (in);
    CHECK_FALSE (s.melodyFromChords);
    CHECK (s.melodyIntervals.counts.at (4) == 1); // sorted by start: C E G
    CHECK (s.melodyIntervals.counts.at (3) == 1);
    CHECK_THAT (s.melodyPitches[7], Catch::Matchers::WithinAbs (2.0, 1e-9));
    CHECK (s.melodyDurations.at (1.0) == 2);
    CHECK (s.lowestMelody == 60);
    CHECK (s.highestMelody == 67);
}

TEST_CASE ("computePieceStatistics works in 19-TET")
{
    PieceInput in;
    in.divisions = 19;
    in.home = cMajor;
    in.chords = { ch (0, chords::major), ch (0, chords::major) };
    in.chords[0].chord = Chord (PitchClass (0, 19), chords::major);
    in.chords[1].chord = Chord (PitchClass (11, 19), chords::major);
    const auto s = computePieceStatistics (in);
    CHECK (s.chordPitches.size() == 19);
    CHECK (s.chordPitches[11] > 0.0); // G, the fifth of C and the root of G
    CHECK (s.rootMotions[static_cast<std::size_t> (RootMotion::fifthUp)] == 1);
}
