#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/AdaptiveIntonation.h"

#include <cmath>

using namespace mbox::theory;
using namespace mbox::theory::ji;
using Catch::Approx;

namespace
{
    /** Size of the interval between two notes once retuned, in cents. */
    double sounding (const Tuning& t, const ChordIntonation& c, int low, int high)
    {
        return t.centsFromMiddleC (high) + centsFor (t, c, high) - t.centsFromMiddleC (low) - centsFor (t, c, low);
    }

    double cents (std::int64_t n, std::int64_t d) { return Ratio { n, d }.cents(); }

    ChordIntonation adapt (const Tuning& t, std::vector<int> notes, int root, int limit = 5)
    {
        return adaptProgression (t, { { std::move (notes), root } }, limit, Anchor::steady).front();
    }
} // namespace

TEST_CASE ("Adaptive intonation makes the intervals of a chord pure")
{
    const Tuning t;
    const auto major = adapt (t, { 48, 60, 64, 67 }, 48);
    CHECK (sounding (t, major, 60, 64) == Approx (cents (5, 4)));
    CHECK (sounding (t, major, 60, 67) == Approx (cents (3, 2)));
    CHECK (sounding (t, major, 48, 64) == Approx (cents (5, 2)));

    const auto minor = adapt (t, { 57, 60, 64 }, 57);
    CHECK (sounding (t, minor, 57, 60) == Approx (cents (6, 5)));

    SECTION ("the 7-limit gives the harmonic seventh")
    {
        const auto seventh = adapt (t, { 55, 59, 62, 65 }, 55, 7);
        CHECK (seventh.chord.ratios == "4:5:6:7");
        CHECK (sounding (t, seventh, 55, 65) == Approx (cents (7, 4)));
    }

    SECTION ("in other equal tunings too")
    {
        for (const int n : { 19, 31, 53 })
        {
            const auto tet = Tuning::equal (n);
            const int c = tet.middleC(), e = c + tet.stepsFromSemitones (4), g = c + tet.stepsFromSemitones (7);
            const auto chord = adapt (tet, { c, e, g }, c);
            CHECK (sounding (tet, chord, c, e) == Approx (cents (5, 4)));
            CHECK (sounding (tet, chord, c, g) == Approx (cents (3, 2)));
        }
    }
}

TEST_CASE ("A steady chord keeps its height")
{
    const Tuning t;
    // C counts once although it is doubled.
    const auto c = adapt (t, { 48, 60, 64, 67 }, 48);
    CHECK (centsFor (t, c, 60) + centsFor (t, c, 64) + centsFor (t, c, 67) == Approx (0.0).margin (1e-9));
    CHECK (centsFor (t, c, 48) == Approx (centsFor (t, c, 60)));
    CHECK (c.driftCents == 0.0);

    // Any piece: never further than the deviations of one chord.
    std::vector<IntonedInput> loop;
    for (int i = 0; i < 40; ++i)
        for (const auto& chord : { IntonedInput { { 60, 64, 67 }, 60 }, { { 57, 60, 64 }, 57 }, { { 62, 65, 69 }, 62 }, { { 55, 59, 62 }, 55 } })
            loop.push_back (chord);
    for (const auto& chord : adaptProgression (t, loop, 5, Anchor::steady))
        CHECK (std::abs (chord.rootCents) < 10.0);
}

TEST_CASE ("Held notes stay in place and the piece drifts by a comma")
{
    const Tuning t;
    const std::vector<IntonedInput> chords { { { 60, 64, 67 }, 60 }, { { 57, 60, 64 }, 57 }, { { 62, 65, 69 }, 62 },
                                             { {}, 0 }, { { 55, 59, 62 }, 55 }, { { 60, 64, 67 }, 60 } };
    const auto result = adaptProgression (t, chords, 5, Anchor::heldNotes);
    REQUIRE (result.size() == chords.size());

    CHECK (centsFor (t, result[0], 60) == Approx (0.0).margin (1e-9));
    CHECK (centsFor (t, result[0], 60) == Approx (centsFor (t, result[1], 60)).margin (1e-6)); // C and E held from C to Am
    CHECK (centsFor (t, result[0], 64) == Approx (centsFor (t, result[1], 64)).margin (1e-6));
    CHECK (centsFor (t, result[1], 69) == Approx (centsFor (t, result[2], 69)).margin (1e-6)); // A from Am to Dm
    CHECK (centsFor (t, result[2], 62) == Approx (centsFor (t, result[4], 62)).margin (1e-6)); // D over the empty chord
    CHECK (result[3].empty());
    CHECK (result[5].driftCents == Approx (-cents (81, 80)).margin (1e-6));
}

TEST_CASE ("Notes outside of the chord follow it")
{
    const Tuning t;
    const auto c = adapt (t, { 60, 64, 67 }, 60);
    CHECK (sounding (t, c, 60, 65) == Approx (cents (4, 3)));  // F
    CHECK (sounding (t, c, 60, 74) == Approx (cents (9, 4)));  // D, a fifth over G
    CHECK (sounding (t, c, 60, 71) == Approx (cents (15, 8))); // B
    CHECK (centsFor (t, c, 40) == Approx (centsFor (t, c, 64))); // the third in another octave

    // Rootless G7: the root of the bass player agrees with the chord.
    const auto rootless = adapt (t, { 59, 62, 65 }, 55);
    CHECK (sounding (t, rootless, 43, 59) == Approx (cents (5, 2)));

    CHECK (centsFor (t, {}, 60) == 0.0);
}

TEST_CASE ("Beats disappear as the chord gets pure")
{
    const Tuning t;
    const auto c = adapt (t, { 60, 64, 67 }, 60);
    const Beating third { 60, 64, { 5, 4 }, 0.0 };
    CHECK (beatsPerSecond (t, c, third, 0.0) == Approx (10.38).margin (0.02)); // the classic figure for C4 E4
    CHECK (beatsPerSecond (t, c, third, 1.0) == Approx (0.0).margin (1e-6));
    CHECK (beatsPerSecond (t, c, third, 0.5) == Approx (5.2).margin (0.1));

    const auto fastest = fastestBeating (t, c, 0.0);
    REQUIRE (fastest);
    CHECK (fastest->low == 64); // the minor third E G
    CHECK (fastest->high == 67);
    CHECK (fastest->ratio == Ratio { 6, 5 });
    CHECK (! fastestBeating (t, adapt (t, { 60 }, 60), 0.0));
}

TEST_CASE ("A tuning without octaves is left alone")
{
    const auto bohlenPierce = Tuning::equal (13, 1901.955);
    CHECK (! canAdapt (bohlenPierce));
    const auto r = adaptProgression (bohlenPierce, { { { 65, 69, 75 }, 65 } }, 7, Anchor::steady);
    REQUIRE (r.size() == 1);
    CHECK (r[0].empty());
    CHECK (centsFor (bohlenPierce, r[0], 69) == 0.0);
}
