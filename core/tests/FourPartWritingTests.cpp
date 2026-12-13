#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/FourPartWriting.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>

using namespace mbox::theory;

namespace
{
    const Scale cMajor { PitchClass (0), scales::major };
    const Scale aMinor { PitchClass (9), scales::harmonicMinor };

    FourPartChord fp (const Chord& c, std::optional<int> bassPc = std::nullopt, std::optional<int> soprano = std::nullopt)
    {
        FourPartChord f { c, std::nullopt, {}, soprano };
        if (bassPc)
            f.bass = PitchClass (*bassPc, c.divisions());
        return f;
    }

    Chord chord (int root, const ChordQuality& q, int n = 12) { return Chord (PitchClass (root, n), q); }

    int errorsOf (const FourPartRealisation& r)
    {
        return static_cast<int> (std::count_if (r.issues.begin(), r.issues.end(),
                                                [] (const auto& i) { return i.severity == VoiceLeadingSeverity::error; }));
    }

    void checkShape (const FourPartRealisation& r, const std::vector<FourPartChord>& chords, int n)
    {
        const auto ranges = fourPartRanges();
        REQUIRE (r.voices.size() == chords.size());
        for (std::size_t k = 0; k < r.voices.size(); ++k)
        {
            const auto& v = r.voices[k];
            CHECK (v[0] < v[1]);
            CHECK (v[1] < v[2]);
            CHECK (v[2] < v[3]);
            CHECK (v[3] - v[2] <= n);
            CHECK (v[2] - v[1] <= n);
            for (std::size_t i = 0; i < 4; ++i)
            {
                CHECK (v[i] >= std::lround (ranges[i].low * n / 12.0));
                CHECK (v[i] <= std::lround (ranges[i].high * n / 12.0));
            }
            // The bass is the requested chord tone, and the third is there.
            const auto c = chords[k].chord;
            const auto bass = chords[k].bass.value_or (c.root());
            CHECK (PitchClass::fromNote (v[0], n) == bass);
            const auto third = c.root().transposed (c.steps()[1]);
            CHECK (std::any_of (v.begin(), v.end(), [&] (int note) { return PitchClass::fromNote (note, n) == third; }));
        }
    }
} // namespace

TEST_CASE ("I - IV - V - I in C major is written without fault")
{
    const std::vector<FourPartChord> chords { fp (chord (0, chords::major)), fp (chord (5, chords::major)),
                                              fp (chord (7, chords::major)), fp (chord (0, chords::major)) };
    const auto r = realiseFourParts (chords, 12, { cMajor });
    REQUIRE (r);
    checkShape (*r, chords, 12);
    CHECK (r->errors == 0);
    CHECK (errorsOf (*r) == 0);
    CHECK (r->warnings == 0);
    // Root position triads: the root is doubled.
    CHECK (r->doublings[0] == "fondamentale doublée");
    // The leading tone (B) of V goes up to C.
    const auto& v = r->voices[2];
    for (std::size_t i = 0; i < 4; ++i)
        if (v[i] % 12 == 11)
            CHECK (r->voices[3][i] == v[i] + 1);
}

TEST_CASE ("A cadence with V7 resolves the seventh and the leading tone")
{
    const std::vector<FourPartChord> chords { fp (chord (0, chords::major)), fp (chord (2, chords::minor7)),
                                              fp (chord (7, chords::dominant7)), fp (chord (0, chords::major)) };
    const auto r = realiseFourParts (chords, 12, { cMajor });
    REQUIRE (r);
    checkShape (*r, chords, 12);
    CHECK (r->errors == 0);

    const auto& g7 = r->voices[2];
    const auto& c = r->voices[3];
    for (std::size_t i = 0; i < 4; ++i)
    {
        if (g7[i] % 12 == 5) // F, the seventh, falls by step
            CHECK ((g7[i] - c[i] == 1 || g7[i] - c[i] == 2));
    }
    // The seventh is never doubled.
    CHECK (std::count_if (g7.begin(), g7.end(), [] (int n) { return n % 12 == 5; }) == 1);
}

TEST_CASE ("Inversions are kept and a 6/4 chord doubles its bass")
{
    // I - I6/4 - V - I (cadential 6/4) and vii°6 - I.
    const std::vector<FourPartChord> chords { fp (chord (0, chords::major)), fp (chord (5, chords::major), 9),
                                              fp (chord (0, chords::major), 7), fp (chord (7, chords::dominant7)),
                                              fp (chord (0, chords::major)) };
    const auto r = realiseFourParts (chords, 12, { cMajor });
    REQUIRE (r);
    checkShape (*r, chords, 12);
    CHECK (r->errors == 0);
    // C/G: the fifth (G) is doubled.
    const auto& sixFour = r->voices[2];
    CHECK (std::count_if (sixFour.begin(), sixFour.end(), [] (int n) { return n % 12 == 7; }) == 2);
}

TEST_CASE ("A minor key: the raised leading tone is never doubled")
{
    const std::vector<FourPartChord> chords { fp (chord (9, chords::minor)), fp (chord (2, chords::minor)),
                                              fp (chord (4, chords::major)), fp (chord (9, chords::minor)),
                                              fp (chord (5, chords::major)), fp (chord (4, chords::dominant7)),
                                              fp (chord (9, chords::minor)) };
    const auto r = realiseFourParts (chords, 12, { aMinor });
    REQUIRE (r);
    checkShape (*r, chords, 12);
    CHECK (r->errors == 0);
    for (const auto& v : r->voices)
        CHECK (std::count_if (v.begin(), v.end(), [] (int n) { return n % 12 == 8; }) <= 1);
}

TEST_CASE ("The soprano can be imposed (a melody to harmonise)")
{
    // Melody E5 D5 D5 C5 over I - V - V - I... soprano notes are kept exactly.
    const std::vector<FourPartChord> chords { fp (chord (0, chords::major), std::nullopt, 76), fp (chord (7, chords::major), std::nullopt, 74),
                                              fp (chord (5, chords::major), std::nullopt, 72), fp (chord (7, chords::dominant7), std::nullopt, 71),
                                              fp (chord (0, chords::major), std::nullopt, 72) };
    const auto r = realiseFourParts (chords, 12, { cMajor });
    REQUIRE (r);
    CHECK (r->voices[0][3] == 76);
    CHECK (r->voices[1][3] == 74);
    CHECK (r->voices[2][3] == 72);
    CHECK (r->voices[3][3] == 71);
    CHECK (r->voices[4][3] == 72);
    CHECK (r->errors == 0);
}

TEST_CASE ("Alternatives differ and the soprano start is honoured")
{
    const std::vector<FourPartChord> chords { fp (chord (0, chords::major)), fp (chord (9, chords::minor)),
                                              fp (chord (5, chords::major)), fp (chord (7, chords::major)),
                                              fp (chord (0, chords::major)) };
    const auto all = fourPartAlternatives (chords, 12, { cMajor }, 4);
    REQUIRE (all.size() >= 3);
    for (std::size_t i = 0; i < all.size(); ++i)
    {
        checkShape (all[i], chords, 12);
        CHECK (all[i].errors == 0);
        CHECK (! all[i].label.empty());
        for (std::size_t j = 0; j < i; ++j)
            CHECK (all[i].voices != all[j].voices);
    }

    for (const auto start : { SopranoStart::octave, SopranoStart::third, SopranoStart::fifth })
    {
        FourPartSettings s { cMajor, start };
        const auto r = realiseFourParts (chords, 12, s);
        REQUIRE (r);
        CHECK (r->start == start);
    }

    FourPartSettings close { cMajor, SopranoStart::automatic, FourPartSpacing::close };
    const auto rc = realiseFourParts (chords, 12, close);
    REQUIRE (rc);
    for (const auto& v : rc->voices)
        CHECK (v[3] - v[1] <= 12);
}

TEST_CASE ("Four-part writing works in 19-TET and 31-TET")
{
    for (const int n : { 19, 31 })
    {
        const Scale key { PitchClass (0, n), scales::major };
        const int fifth = edo::fifth (n);
        const int fourth = n - fifth;
        const std::vector<FourPartChord> chords { fp (chord (0, chords::major, n)), fp (chord (fourth, chords::major, n)),
                                                  fp (chord (fifth, chords::dominant7, n)), fp (chord (0, chords::major, n)) };
        const auto r = realiseFourParts (chords, n, { key });
        REQUIRE (r);
        checkShape (*r, chords, n);
        CHECK (r->errors == 0);
    }
}

TEST_CASE ("A ninth from the written voicing is kept, the fifth left out")
{
    FourPartChord g9 = fp (chord (7, chords::dominant7));
    g9.extraTones.push_back (PitchClass (9)); // A, the 9th
    const std::vector<FourPartChord> chords { fp (chord (0, chords::major)), g9, fp (chord (0, chords::major)) };
    const auto r = realiseFourParts (chords, 12, { cMajor });
    REQUIRE (r);
    const auto& v = r->voices[1];
    CHECK (std::any_of (v.begin(), v.end(), [] (int n) { return n % 12 == 9; }));
    CHECK (std::none_of (v.begin(), v.end(), [] (int n) { return n % 12 == 2; }));
    CHECK (r->doublings[1] == "quinte omise");
}

TEST_CASE ("A long progression is written quickly enough for the interface")
{
    const std::vector<FourPartChord> cycle { fp (chord (0, chords::major)), fp (chord (9, chords::minor)), fp (chord (2, chords::minor7)),
                                             fp (chord (7, chords::dominant7)), fp (chord (4, chords::minor)), fp (chord (5, chords::major7)),
                                             fp (chord (11, chords::halfDiminished7)), fp (chord (4, chords::dominant7)) };
    std::vector<FourPartChord> chords;
    for (int i = 0; i < 12; ++i)
        chords.insert (chords.end(), cycle.begin(), cycle.end());
    chords.push_back (fp (chord (9, chords::minor)));

    const auto start = std::chrono::steady_clock::now();
    const auto all = fourPartAlternatives (chords, 12, { cMajor }, 4);
    const auto seconds = std::chrono::duration<double> (std::chrono::steady_clock::now() - start).count();
    REQUIRE (! all.empty());
    checkShape (all.front(), chords, 12);
    CHECK (seconds < 2.0);
}
