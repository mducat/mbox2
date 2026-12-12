#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/ChordTones.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const ChordTone& toneOf (const std::vector<ChordTone>& tones, const std::string& degree)
    {
        const auto it = std::find_if (tones.begin(), tones.end(), [&] (const ChordTone& t) { return t.degree == degree; });
        REQUIRE (it != tones.end());
        return *it;
    }
} // namespace

TEST_CASE ("G7: the fifth and the root are optional, the third and the seventh are not")
{
    const Chord g7 (PitchClass (7), chords::dominant7);
    const auto tones = chordTones (g7, { 55, 59, 62, 65 }); // G B D F
    REQUIRE (tones.size() == 4);
    CHECK (tones.front().role == ToneRole::Root);
    CHECK (toneOf (tones, "1").optional);
    CHECK (toneOf (tones, "5").optional);
    CHECK_FALSE (toneOf (tones, "3").optional);
    CHECK_FALSE (toneOf (tones, "b7").optional);
    for (const auto& t : tones)
    {
        CHECK (t.present);
        CHECK_FALSE (t.reason.empty());
    }
}

TEST_CASE ("Triads: the perfect fifth is optional, the root is not; an altered fifth is kept")
{
    const auto c = chordTones (Chord (PitchClass (0), chords::major), { 60, 64, 67 });
    CHECK (toneOf (c, "5").optional);
    CHECK_FALSE (toneOf (c, "1").optional);

    const auto dim = chordTones (Chord (PitchClass (11), chords::diminished), { 59, 62, 65 });
    CHECK_FALSE (toneOf (dim, "b5").optional);
    const auto halfDim = chordTones (Chord (PitchClass (2), chords::halfDiminished7), { 50, 53, 56, 60 });
    CHECK_FALSE (toneOf (halfDim, "b5").optional);
    CHECK (toneOf (halfDim, "1").optional);

    const auto power = chordTones (Chord (PitchClass (0), chords::power5), { 48, 55 });
    CHECK_FALSE (toneOf (power, "5").optional);
}

TEST_CASE ("G13: the 11th and the 9th are optional, the 13th is not")
{
    const Chord g7 (PitchClass (7), chords::dominant7);
    // G B D F A C E
    const auto tones = chordTones (g7, { 43, 59, 62, 65, 69, 72, 76 });
    CHECK (toneOf (tones, "11").optional);
    CHECK (toneOf (tones, "9").optional);
    CHECK_FALSE (toneOf (tones, "13").optional);
    CHECK (toneOf (tones, "11").reason.find ("tierce majeure") != std::string::npos);

    // G7(b9): the altered 9th is part of the name
    const auto b9 = chordTones (g7, { 55, 59, 62, 65, 68 });
    CHECK_FALSE (toneOf (b9, "b9").optional);
    // G9: the 9th is the name
    CHECK_FALSE (toneOf (chordTones (g7, { 55, 59, 65, 69 }), "9").optional);
}

TEST_CASE ("Omitted tones are listed, absent, so that they can be put back")
{
    const Chord g7 (PitchClass (7), chords::dominant7);
    const auto tones = chordTones (g7, { 55, 59, 65, 69, 76 }, { 5 }); // G13 without D and C
    const auto& eleventh = toneOf (tones, "11");
    CHECK_FALSE (eleventh.present);
    CHECK (eleventh.optional);
    CHECK_FALSE (toneOf (tones, "5").present);
}

TEST_CASE ("withoutChordTone removes every octave of a tone, keeping at least two notes")
{
    const Chord c (PitchClass (0), chords::major);
    CHECK (withoutChordTone (c, { 48, 60, 64, 67 }, 0) == std::vector<int> { 64, 67 });
    CHECK (withoutChordTone (c, { 60, 64, 67 }, 7) == std::vector<int> { 60, 64 });
    CHECK_FALSE (withoutChordTone (c, { 60, 64 }, 4).has_value());
    CHECK_FALSE (withoutChordTone (c, { 60, 64, 67 }, 2).has_value()); // not there
}

TEST_CASE ("withChordTone puts the root under the bass and other tones inside the voicing")
{
    const Chord g7 (PitchClass (7), chords::dominant7);
    // Rootless G7 (B D F): the root goes back to the bass.
    CHECK (withChordTone (g7, { 59, 62, 65 }, 0) == std::vector<int> { 55, 59, 62, 65 });
    // G7 without its fifth: D goes back between B and F, above the bass.
    const auto fifth = withChordTone (g7, { 43, 59, 65 }, 7);
    REQUIRE (fifth.has_value());
    CHECK (fifth->front() == 43);
    CHECK (fifth->size() == 4);
    CHECK ((*fifth)[1] % 12 == 2);
    // A 9th sits an octave or more above the bass.
    const auto ninth = withChordTone (g7, { 43, 59, 65 }, 2);
    REQUIRE (ninth.has_value());
    CHECK (std::find (ninth->begin(), ninth->end(), 57) != ninth->end()); // A3, above G2 + octave
    CHECK_FALSE (withChordTone (g7, { 43, 59, 65 }, 4).has_value()); // already there
}

TEST_CASE ("Optional tones in 19 and 31-TET")
{
    for (const int n : { 19, 31 })
    {
        const Chord g7 (PitchClass (7, kDefaultDivisions).convertedTo (n), chords::dominant7);
        const auto steps = g7.steps();
        const int rootNote = 4 * n + g7.root().value();
        std::vector<int> notes;
        for (const int s : steps)
            notes.push_back (rootNote + s);
        const auto tones = chordTones (g7, notes);
        REQUIRE (tones.size() == 4);
        CHECK (toneOf (tones, "5").optional);
        CHECK (toneOf (tones, "5").step == edo::fifth (n));
        CHECK_FALSE (toneOf (tones, "3").optional);

        const auto without = withoutChordTone (g7, notes, edo::fifth (n));
        REQUIRE (without.has_value());
        CHECK (without->size() == 3);
        const auto back = withChordTone (g7, *without, edo::fifth (n));
        REQUIRE (back.has_value());
        CHECK (*back == notes);

        // A 9th above the chord: 3 steps of 19-TET, 5 of 31-TET.
        const int ninth = edo::fromSemitones (2, n);
        auto extended = notes;
        extended.push_back (rootNote + n + ninth);
        extended.push_back (rootNote + n + edo::fromSemitones (9, n));
        const auto t13 = chordTones (g7, extended);
        CHECK (toneOf (t13, "9").optional);
        CHECK_FALSE (toneOf (t13, "13").optional);
    }
}
