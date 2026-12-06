#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/MotifVariations.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const Scale cMajor (PitchClass (0), scales::major);

    // C D E C in quarter notes (2 ticks = a quarter).
    Motif cdec (int origin = 0)
    {
        return { { 60, origin + 0, 2 }, { 62, origin + 2, 2 }, { 64, origin + 4, 2 }, { 60, origin + 6, 2 } };
    }

    std::vector<int> pitches (const Motif& m)
    {
        std::vector<int> out;
        for (const auto& n : m)
            out.push_back (n.note);
        return out;
    }

    std::vector<int> starts (const Motif& m)
    {
        std::vector<int> out;
        for (const auto& n : m)
            out.push_back (n.start);
        return out;
    }

    const MotifVariation* find (const std::vector<MotifVariation>& all, MotifVariationKind kind, bool tonal)
    {
        for (const auto& v : all)
            if (v.kind == kind && v.tonal == tonal)
                return &v;
        return nullptr;
    }
} // namespace

TEST_CASE ("Diatonic positions round-trip in 12, 19 and 31-TET", "[motif]")
{
    for (int n : { 12, 19, 31 })
    {
        const Scale key (PitchClass (n == 12 ? 2 : 0, n), scales::major);
        for (int note = 3 * n; note < 7 * n; ++note)
        {
            const auto p = diatonicPosition (note, key);
            CHECK (noteAt (p, key) == note);
            CHECK (p.alteration >= 0);
            if (key.contains (PitchClass::fromNote (note, n)))
                CHECK (p.alteration == 0);
        }
    }

    // Degrees count from the tonic of octave 0: E4 = degree 5 * 7 + 2 in C major.
    CHECK (diatonicPosition (64, cMajor) == DiatonicPosition { 37, 0 });
    CHECK (diatonicPosition (61, cMajor) == DiatonicPosition { 35, 1 }); // C# hangs on C
}

TEST_CASE ("Inversions mirror the motif around its first note", "[motif]")
{
    CHECK (pitches (motif::invertedDiatonic (cdec(), cMajor)) == std::vector { 60, 59, 57, 60 }); // C B A C
    CHECK (pitches (motif::invertedReal (cdec())) == std::vector { 60, 58, 56, 60 });             // C Bb Ab C
    CHECK (starts (motif::invertedDiatonic (cdec(), cMajor)) == starts (cdec()));

    // A chromatic note mirrors to the other side.
    const Motif chromatic { { 64, 0, 2 }, { 66, 2, 2 } }; // E F#
    CHECK (pitches (motif::invertedDiatonic (chromatic, cMajor)) == std::vector { 64, 62 });
}

TEST_CASE ("Retrograde reverses notes, rhythm and silences", "[motif]")
{
    CHECK (pitches (motif::retrograde (cdec())) == std::vector { 60, 64, 62, 60 });

    // C (quarter) - rest - D (half): D (half) - rest - C (quarter), in place.
    const Motif withRest { { 60, 10, 2 }, { 62, 14, 4 } };
    const auto r = motif::retrograde (withRest);
    REQUIRE (r.size() == 2);
    CHECK (r[0] == MotifNote { 62, 10, 4 });
    CHECK (r[1] == MotifNote { 60, 16, 2 });
}

TEST_CASE ("Augmentation and diminution scale the rhythm", "[motif]")
{
    const auto doubled = motif::rhythmScaled (cdec (4), 2, 1);
    REQUIRE (doubled);
    CHECK (starts (*doubled) == std::vector { 4, 8, 12, 16 });
    CHECK (std::all_of (doubled->begin(), doubled->end(), [] (const MotifNote& n) { return n.length == 4; }));

    const auto halved = motif::rhythmScaled (cdec(), 1, 2);
    REQUIRE (halved);
    CHECK (starts (*halved) == std::vector { 0, 1, 2, 3 });

    // Eighth notes cannot be halved on an eighth-note grid.
    CHECK_FALSE (motif::rhythmScaled ({ { 60, 0, 1 }, { 62, 1, 1 } }, 1, 2));
}

TEST_CASE ("Tonal and real sequences", "[motif]")
{
    const auto tonal = motif::sequence (cdec(), 3, 1, cMajor, true);
    CHECK (pitches (tonal) == std::vector { 60, 62, 64, 60, 62, 64, 65, 62, 64, 65, 67, 64 }); // CDEC DEFD EFGE
    CHECK (starts (tonal) == std::vector { 0, 2, 4, 6, 8, 10, 12, 14, 16, 18, 20, 22 });

    const auto real = motif::sequence (cdec(), 3, 1, cMajor, false);
    CHECK (pitches (real) == std::vector { 60, 62, 64, 60, 62, 64, 66, 62, 64, 66, 68, 64 }); // CDEC DEF#D EF#G#E

    // Descending by thirds, starting later in the bar.
    const auto down = motif::sequence (cdec (4), 2, -2, cMajor, true);
    CHECK (pitches (down) == std::vector { 60, 62, 64, 60, 57, 59, 60, 57 });
    CHECK (down.front().start == 4);
    CHECK (down[4].start == 12);
}

TEST_CASE ("Transpositions", "[motif]")
{
    CHECK (pitches (motif::transposedDiatonic (cdec(), -2, cMajor)) == std::vector { 57, 59, 60, 57 }); // A B C A
    CHECK (pitches (motif::transposedDiatonic (cdec(), 4, cMajor)) == std::vector { 67, 69, 71, 67 });  // G A B G
    CHECK (pitches (motif::transposedReal (cdec(), 7)) == std::vector { 67, 69, 71, 67 });
}

TEST_CASE ("Variations work in 19-TET", "[motif]")
{
    const Scale c19 (PitchClass (0, 19), scales::major); // steps 0 3 6 8 11 14 17
    const int c = 5 * 19;
    const Motif m { { c, 0, 2 }, { c + 3, 2, 2 }, { c + 6, 4, 2 } }; // C D E
    CHECK (pitches (motif::invertedDiatonic (m, c19)) == std::vector { c, c - 2, c - 5 }); // C B A
    CHECK (pitches (motif::sequence (m, 2, 1, c19, true)) == std::vector { c, c + 3, c + 6, c + 3, c + 6, c + 8 });
    CHECK (pitches (motif::sequence (m, 2, 1, c19, false)) == std::vector { c, c + 3, c + 6, c + 3, c + 6, c + 9 });
}

TEST_CASE ("The list of variations", "[motif]")
{
    const auto all = motifVariations (cdec(), cMajor, { 1, 3 });
    for (auto kind : { MotifVariationKind::inversion, MotifVariationKind::retrograde, MotifVariationKind::retrogradeInversion,
                       MotifVariationKind::augmentation, MotifVariationKind::diminution, MotifVariationKind::sequence,
                       MotifVariationKind::transposition })
        CHECK (std::any_of (all.begin(), all.end(), [kind] (const MotifVariation& v) { return v.kind == kind; }));
    for (const auto& v : all)
    {
        CHECK_FALSE (v.name.empty());
        CHECK_FALSE (v.description.empty());
        CHECK (v.notes != cdec());
    }
    REQUIRE (find (all, MotifVariationKind::sequence, false));
    CHECK (find (all, MotifVariationKind::sequence, false)->description.find ("seconde") != std::string::npos);

    // A repeated note is its own inversion: no inversion offered. A step motif whose
    // real transposition equals the tonal one gets one transposition only.
    const Motif repeated { { 67, 0, 2 }, { 67, 2, 2 } };
    const auto r = motifVariations (repeated, cMajor, { 4, 2 });
    CHECK_FALSE (find (r, MotifVariationKind::inversion, true));
    CHECK_FALSE (find (r, MotifVariationKind::retrograde, true));
    CHECK (find (r, MotifVariationKind::transposition, true));
    CHECK_FALSE (find (r, MotifVariationKind::transposition, false));

    // Eighth notes: no diminution.
    const auto eighths = motifVariations ({ { 60, 0, 1 }, { 64, 1, 1 } }, cMajor);
    CHECK_FALSE (find (eighths, MotifVariationKind::diminution, true));

    CHECK (motifVariations ({}, cMajor).empty());
    CHECK (degreeIntervalName (-4, 7) == "quinte");
    CHECK (degreeIntervalName (2, 5) == "2 degr\xc3\xa9s");
}
