#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/JustIntonation.h"

#include <algorithm>

using namespace mbox::theory;
using namespace mbox::theory::ji;
using Catch::Approx;

namespace
{
    bool hasComma (const TemperamentReport& r, Ratio c)
    {
        return std::any_of (r.temperedCommas.begin(), r.temperedCommas.end(), [&] (const Comma& x) { return x.ratio == c; });
    }

    const Approximation& find (const TemperamentReport& r, Ratio ratio)
    {
        return *std::find_if (r.intervals.begin(), r.intervals.end(), [&] (const auto& a) { return a.interval.ratio == ratio; });
    }

    std::vector<int> chordNotes (const Tuning& t, std::initializer_list<int> semitones, int base = 60)
    {
        std::vector<int> out;
        const int root = t.convertNote (base, Tuning {});
        for (const int s : semitones)
            out.push_back (root + t.stepsFromSemitones (s));
        return out;
    }
} // namespace

TEST_CASE ("Ratios reduce, measure and factor")
{
    CHECK (Ratio::make (6, 4) == Ratio { 3, 2 });
    CHECK (Ratio { 3, 2 }.cents() == Approx (701.955).margin (1e-3));
    CHECK (Ratio { 5, 4 }.cents() == Approx (386.314).margin (1e-3));
    CHECK (Ratio { 3, 1 }.octaveReduced() == Ratio { 3, 2 });
    CHECK (Ratio { 3, 8 }.octaveReduced() == Ratio { 3, 2 });
    CHECK (Ratio { 7, 4 }.primeLimit() == 7);
    CHECK (Ratio { 15, 8 }.oddLimit() == 15);
    CHECK ((Ratio { 3, 2 } * Ratio { 4, 3 }) == Ratio { 2, 1 });
    CHECK ((Ratio { 5, 4 } / Ratio { 6, 5 }) == Ratio { 25, 24 });
    CHECK (Ratio { 81, 80 }.toString() == "81/80");
}

TEST_CASE ("Lattice points and Johnston-style spelling")
{
    const auto p = latticeOf ({ 15, 8 });
    REQUIRE (p);
    CHECK (p->e[0] == 1);
    CHECK (p->e[1] == 1);
    CHECK (p->ratio() == Ratio { 15, 8 });
    CHECK (! latticeOf ({ 17, 16 }));

    CHECK (spell (*latticeOf ({ 3, 2 })) == "G");
    CHECK (spell (*latticeOf ({ 5, 4 })) == "E\xe2\x81\xbb");      // E⁻
    CHECK (spell (*latticeOf ({ 6, 5 })) == "Eb\xe2\x81\xba");     // Eb⁺
    CHECK (spell (*latticeOf ({ 7, 4 })) == "Bb\xe2\x81\xb7");     // Bb⁷
    CHECK (spell (*latticeOf ({ 11, 8 })) == "F\xc2\xb9\xc2\xb9"); // F¹¹
    CHECK (spell (*latticeOf ({ 5, 4 }), 1) == "B\xe2\x81\xbb");   // from G
    CHECK (spell (*latticeOf ({ 45, 32 })) == "F#\xe2\x81\xbb");
}

TEST_CASE ("Interval catalogues grow with the prime limit")
{
    const auto five = justIntervals (5);
    const auto seven = justIntervals (7);
    CHECK (five.front().ratio == Ratio { 1, 1 });
    CHECK (five.back().ratio == Ratio { 2, 1 });
    CHECK (seven.size() > five.size());
    CHECK (std::is_sorted (five.begin(), five.end(), [] (auto& a, auto& b) { return a.ratio.cents() < b.ratio.cents(); }));
    for (const auto& i : five)
        CHECK (i.ratio.primeLimit() <= 5);
    CHECK (intervalName ({ 7, 4 }) == "Septième harmonique");
    CHECK (std::none_of (five.begin(), five.end(), [] (auto& i) { return i.ratio == Ratio { 81, 64 }; }));
    const auto three = justIntervals (3);
    CHECK (std::any_of (three.begin(), three.end(), [] (auto& i) { return i.ratio == Ratio { 81, 64 }; }));
}

TEST_CASE ("12-TET errors: fifths good, thirds and the harmonic seventh off")
{
    const auto r = compareTemperament (Tuning::equal (12), 7);
    CHECK (find (r, { 3, 2 }).errorCents == Approx (-1.955).margin (1e-3));
    CHECK (find (r, { 5, 4 }).errorCents == Approx (13.686).margin (1e-3));
    CHECK (find (r, { 6, 5 }).errorCents == Approx (-15.641).margin (1e-3));
    CHECK (find (r, { 7, 4 }).steps == 10);
    CHECK (find (r, { 7, 4 }).errorCents == Approx (31.174).margin (1e-3));
    CHECK (r.maxError > 30.0);
    REQUIRE (r.best() != nullptr);
    CHECK (r.best()->interval.ratio.oddLimit() == 3); // a fifth or a fourth
}

TEST_CASE ("31-TET beats 12-TET on 7-limit intervals; 53-TET on 5-limit")
{
    const auto r12 = compareTemperament (Tuning::equal (12), 7);
    const auto r31 = compareTemperament (Tuning::equal (31), 7);
    CHECK (r31.meanError < r12.meanError);
    CHECK (std::abs (find (r31, { 7, 4 }).errorCents) < 2.0);
    CHECK (std::abs (find (r31, { 5, 4 }).errorCents) < 1.0);

    const auto r53 = compareTemperament (Tuning::equal (53), 5);
    CHECK (std::abs (find (r53, { 3, 2 }).errorCents) < 0.1);
    CHECK (r53.maxError < 3.0); // 25/24 sums three errors
}

TEST_CASE ("Tempered commas name the temperament families")
{
    const auto r12 = compareTemperament (Tuning::equal (12), 7);
    CHECK (hasComma (r12, { 81, 80 }));
    CHECK (hasComma (r12, { 128, 125 }));
    CHECK (hasComma (r12, { 648, 625 }));
    CHECK (hasComma (r12, { 531441, 524288 }));
    CHECK (hasComma (r12, { 64, 63 })); // 7/4 and 16/9 are both 10 steps
    CHECK (patentSteps (12, { 81, 80 }) == 0);

    const auto r19 = compareTemperament (Tuning::equal (19), 5);
    CHECK (hasComma (r19, { 81, 80 }));
    CHECK (hasComma (r19, { 15625, 15552 }));
    CHECK (! hasComma (r19, { 128, 125 }));

    const auto r31 = compareTemperament (Tuning::equal (31), 7);
    CHECK (hasComma (r31, { 81, 80 }));
    CHECK (hasComma (r31, { 225, 224 }));

    const auto r53 = compareTemperament (Tuning::equal (53), 5);
    CHECK (! hasComma (r53, { 81, 80 }));
    CHECK (hasComma (r53, { 32805, 32768 }));
    CHECK (hasComma (r53, { 15625, 15552 }));
}

TEST_CASE ("Consistency limits of a few equal divisions")
{
    CHECK (consistencyLimit (12) >= 9);
    CHECK (consistencyLimit (12) < 11); // 11/8 and 11/9 do not add up in 12-TET
    CHECK (consistencyLimit (31) >= 11);
    CHECK (consistencyLimit (72) >= 17);
    CHECK (compareTemperament (Tuning::equal (19), 5).consistency >= 9);
}

TEST_CASE ("Notable divisions are the classic equal temperaments")
{
    const auto five = notableDivisions (5, 5, 60);
    for (const int n : { 12, 19, 22, 31, 34, 41, 53 })
        CHECK (std::find (five.begin(), five.end(), n) != five.end());
    CHECK (std::find (five.begin(), five.end(), 17) == five.end());
    const auto seven = notableDivisions (7, 5, 80);
    for (const int n : { 31, 41, 72 })
        CHECK (std::find (seven.begin(), seven.end(), n) != seven.end());
    CHECK (meanErrorByDivisions (5, 5, 60).size() == 56);
}

TEST_CASE ("Table tunings are compared from their own steps")
{
    const auto just = Tuning::fromCents ("Juste", { 0.0, 111.73, 203.91, 315.64, 386.31, 498.04, 582.51, 701.96, 813.69, 884.36, 1017.6, 1088.27 });
    const auto r = compareTemperament (just, 5);
    CHECK (std::abs (find (r, { 5, 4 }).errorCents) < 0.1);
    CHECK (std::abs (find (r, { 3, 2 }).errorCents) < 0.1);
    CHECK (r.temperedCommas.empty());
    CHECK (r.consistency == 0);
}

TEST_CASE ("Chords read in just intonation")
{
    const Tuning t;
    SECTION ("major triad = 4:5:6")
    {
        const auto c = interpretChord (t, chordNotes (t, { 0, 4, 7 }), 5);
        CHECK (c.ratios == "4:5:6");
        CHECK (c.otonal);
        CHECK (c.notes[1].ratio == Ratio { 5, 4 });
        CHECK (c.notes[1].errorCents == Approx (13.686).margin (1e-3));
        CHECK (c.primeLimit == 5);
    }
    SECTION ("minor triad = 10:12:15, utonal 1/6 : 1/5 : 1/4")
    {
        const auto c = interpretChord (t, chordNotes (t, { 0, 3, 7 }), 5);
        CHECK (c.ratios == "10:12:15");
        CHECK (c.utonalRatios == "1/6 : 1/5 : 1/4");
        CHECK (! c.otonal);
    }
    SECTION ("dominant seventh = 4:5:6:7 in the 7-limit")
    {
        const auto c = interpretChord (t, chordNotes (t, { 0, 4, 7, 10 }), 7);
        CHECK (c.ratios == "4:5:6:7");
        CHECK (c.primeLimit == 7);
        const auto five = interpretChord (t, chordNotes (t, { 0, 4, 7, 10 }), 5);
        CHECK (five.primeLimit <= 5);
    }
    SECTION ("first inversion keeps the root's lattice point")
    {
        const auto notes = chordNotes (t, { 4, 7, 12 });
        const auto c = interpretChord (t, notes, 5, notes.back() - 12);
        CHECK (c.ratios == "5:6:8");
        CHECK (c.notes.front().ratio == Ratio { 5, 4 });
    }
    SECTION ("in 31-TET the errors are tiny")
    {
        const auto t31 = Tuning::equal (31);
        auto notes = chordNotes (t31, { 0, 4, 7 });
        notes.push_back (notes.front() + 25); // 25 steps: the harmonic seventh (26 is the minor seventh)
        const auto c = interpretChord (t31, notes, 7);
        CHECK (c.ratios == "4:5:6:7");
        CHECK (c.maxError < 6.0); // the fifth is 5.2 cents flat, the thirds and 7/4 within 1 cent
    }
}

TEST_CASE ("I vi ii V I pumps a syntonic comma down")
{
    const Tuning t;
    const std::vector<std::vector<int>> chords {
        { 60, 64, 67 }, // C
        { 57, 60, 64 }, // Am
        { 62, 65, 69 }, // Dm
        { 55, 59, 62 }, // G
        { 60, 64, 67 }, // C
    };
    const auto drift = progressionDrift (t, chords, { 60, 57, 62, 55, 60 }, 5);
    REQUIRE (drift.size() == 5);
    CHECK (drift[1].root.ratio() == Ratio { 5, 3 });
    CHECK (drift[2].root.ratio() == Ratio { 10, 9 });
    CHECK (drift[3].root.ratio() == Ratio { 40, 27 });
    CHECK (drift[4].root.ratio() == Ratio { 160, 81 });
    CHECK (drift[4].driftCents == Approx (-Ratio { 81, 80 }.cents()).margin (1e-6));
    CHECK (drift[1].commonTones == 2);
}
