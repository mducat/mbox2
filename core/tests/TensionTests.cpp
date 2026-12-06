#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mbox/analysis/Dissonance.h"
#include "mbox/theory/Tension.h"

#include <algorithm>
#include <cmath>

using namespace mbox::theory;
using namespace mbox::analysis;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };

    double roughnessOf (std::vector<int> midi, Timbre timbre = Timbre::piano)
    {
        return voicedRoughness (midi, Tuning::equal (12), timbre);
    }

    PlayedChord voiced (int root, const ChordQuality& q, std::vector<int> notes)
    {
        return { Chord (PitchClass (root), q), std::move (notes) };
    }

    // C - F - G7 - C, four voices.
    std::vector<PlayedChord> cadence()
    {
        return { voiced (0, chords::major, { 48, 64, 67, 72 }),
                 voiced (5, chords::major, { 53, 65, 69, 72 }),
                 voiced (7, chords::dominant7, { 43, 65, 67, 71 }),
                 voiced (0, chords::major, { 48, 64, 67, 72 }) };
    }
} // namespace

TEST_CASE ("Roughness: a note alone is smooth, a semitone is rough, a fifth is smooth")
{
    for (const auto t : { Timbre::harmonic, Timbre::piano, Timbre::guitar })
    {
        CHECK (roughnessOf ({ 60 }, t) == 0.0);
        CHECK (roughnessOf ({ 60, 61 }, t) > 1.5 * roughnessOf ({ 60, 67 }, t));
        CHECK (referenceRoughness (t) == Catch::Approx (roughnessOf ({ 60, 61 }, t)));
    }
}

TEST_CASE ("Sensory dissonance orders the usual chords")
{
    const auto s = [] (std::vector<int> notes) { return sensoryDissonance (roughnessOf (notes), Timbre::piano); };
    const double major = s ({ 48, 64, 67, 72 });
    const double dominant7 = s ({ 43, 59, 65, 67 });
    const double cluster = s ({ 60, 61, 62, 63 });
    CHECK (major < dominant7);
    CHECK (dominant7 < cluster);
    CHECK (major > 0.1);
    CHECK (major < 0.4);
    CHECK (cluster > 0.75);
    CHECK (cluster <= 1.0);
}

TEST_CASE ("Roughness follows the tuning: 31-TET thirds are smoother than 12-TET ones")
{
    // Major third + octave above the bass (C3 - E4): 400 cents in 12-TET, 387 in 31-TET.
    const auto t12 = Tuning::equal (12), t31 = Tuning::equal (31);
    const double r12 = voicedRoughness ({ 4 * 12, 5 * 12 + 4 }, t12, Timbre::harmonic);
    const double r31 = voicedRoughness ({ 4 * 31, 5 * 31 + 10 }, t31, Timbre::harmonic);
    CHECK (r31 < r12);
}

TEST_CASE ("Dissonance curve of harmonic tones dips at the fifth")
{
    std::vector<double> cents;
    for (int c = 600; c <= 800; c += 5)
        cents.push_back (c);
    const auto curve = dissonanceCurve (261.63, Timbre::harmonic, cents);
    const auto lowest = std::min_element (curve.begin(), curve.end()) - curve.begin();
    CHECK (std::abs (cents[static_cast<std::size_t> (lowest)] - 702.0) <= 5.0);
}

TEST_CASE ("Tonal tension: tonic < subdominant < dominant seventh, back home releases")
{
    const auto t = progressionTension (cadence(), Tuning::equal (12), cMajor);
    REQUIRE (t.size() == 4);
    CHECK (t[0].tonal < t[1].tonal);
    CHECK (t[1].tonal < t[2].tonal);
    CHECK (t[3].tonal == Catch::Approx (t[0].tonal));
    CHECK (t[2].total > t[0].total);
    CHECK (t[2].total > t[3].total);
    CHECK (t[2].tonalReason.find ("dominante") != std::string::npos);
    CHECK (t[2].tonalReason.find ("septième") != std::string::npos);
}

TEST_CASE ("Applied and borrowed chords are tenser than diatonic ones")
{
    const auto t = progressionTension ({ voiced (0, chords::major, { 48, 64, 67, 72 }),
                                         voiced (2, chords::dominant7, { 50, 66, 69, 72 }),  // D7 = V7/V
                                         voiced (7, chords::major, { 43, 62, 67, 71 }),
                                         voiced (5, chords::minor, { 53, 65, 68, 72 }),     // Fm = iv borrowed
                                         voiced (0, chords::major, { 48, 64, 67, 72 }) },
                                       Tuning::equal (12), cMajor);
    REQUIRE (t.size() == 5);
    CHECK (t[1].tonal > t[2].tonal); // V7/V above V
    CHECK (t[3].tonal > 0.35);       // iv: subdominant + mixture
    CHECK (t[1].tonalReason.find ("secondaire") != std::string::npos);
}

TEST_CASE ("The weight mixes the two measures")
{
    TensionSettings onlySensory { Timbre::piano, 1.0 }, onlyTonal { Timbre::piano, 0.0 };
    const auto a = progressionTension (cadence(), Tuning::equal (12), cMajor, onlySensory);
    const auto b = progressionTension (cadence(), Tuning::equal (12), cMajor, onlyTonal);
    for (std::size_t i = 0; i < a.size(); ++i)
    {
        CHECK (a[i].total == Catch::Approx (a[i].sensory));
        CHECK (b[i].total == Catch::Approx (b[i].tonal));
    }
}

TEST_CASE ("Works in 19 and 31-TET")
{
    for (const int n : { 19, 31 })
    {
        const auto step = [n] (int semitones) { return static_cast<int> (std::lround (semitones * n / 12.0)); };
        std::vector<PlayedChord> chords;
        for (const auto& c : cadence())
        {
            std::vector<int> notes;
            for (const auto m : c.notes)
                notes.push_back ((m / 12) * n + step (m % 12));
            chords.push_back ({ Chord (c.chord.root().convertedTo (n), c.chord.quality()), notes });
        }
        const auto t = progressionTension (chords, Tuning::equal (n), cMajor);
        REQUIRE (t.size() == 4);
        CHECK (t[2].total > t[0].total);
        CHECK (t[0].roughness > 0.0);
    }
}

TEST_CASE ("Target curves")
{
    const auto arc = makeCurve (CurveShape::arc, 32);
    REQUIRE (arc.beats() == 32);
    const auto peak = std::max_element (arc.values.begin(), arc.values.end()) - arc.values.begin();
    CHECK (peak > 16);
    CHECK (peak < 26);
    CHECK (arc.values.front() < 0.3);
    CHECK (arc.values.back() < 0.3);

    const auto rise = makeCurve (CurveShape::rise, 16);
    CHECK (rise.at (0.0) < rise.at (15.0));
    CHECK (rise.at (-3.0) == Catch::Approx (rise.values.front()));
    CHECK (rise.at (40.0) == Catch::Approx (rise.values.back()));
    CHECK (rise.over (0.0, 4.0) == Catch::Approx (rise.at (2.0)).margin (0.02));

    CHECK (tensionFit (0.5, 0.5) == 1.0);
    CHECK (tensionFit (0.5, 0.9) == 0.0);
    CHECK (tensionFit (0.4, 0.5) > tensionFit (0.3, 0.5));
}

TEST_CASE ("A high target brings tense chords first, a low one the resolution")
{
    TensionRequest r;
    r.chords = { voiced (0, chords::major, { 48, 64, 67, 72 }), voiced (5, chords::major, { 53, 65, 69, 72 }) };
    r.after = 1;
    r.home = cMajor;
    r.maxSuggestions = 6;

    r.target = 0.75;
    const auto tense = suggestForTension (r);
    r.target = 0.1;
    const auto calm = suggestForTension (r);
    REQUIRE_FALSE (tense.empty());
    REQUIRE_FALSE (calm.empty());
    CHECK (tense.front().tension.total > calm.front().tension.total);
    CHECK (calm.front().suggestion.symbol == "C");
    for (const auto& s : tense)
        CHECK_FALSE (s.notes.empty());

    r.target.reset();
    const auto plain = suggestForTension (r);
    REQUIRE (plain.size() >= 2);
    CHECK (plain[0].suggestion.score >= plain[1].suggestion.score); // harmonic order kept
}

TEST_CASE ("Completing along an arc rises then comes home")
{
    TensionRequest r;
    r.chords = { voiced (0, chords::major, { 48, 64, 67, 72 }) };
    r.home = cMajor;
    const auto curve = makeCurve (CurveShape::arc, 32);
    const auto added = completeAlongCurve (r, curve, 4.0, 4);
    REQUIRE (added.size() == 7);
    double maxTension = 0.0;
    std::size_t maxAt = 0;
    for (std::size_t i = 0; i < added.size(); ++i)
        if (added[i].tension.total > maxTension)
        {
            maxTension = added[i].tension.total;
            maxAt = i;
        }
    CHECK (maxAt >= 2);
    CHECK (maxAt <= 5);
    CHECK (added.back().suggestion.chord.root() == PitchClass (0));
    CHECK (added.back().tension.total < maxTension);
}
