#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mbox/analysis/TimbreScale.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

using namespace mbox::analysis;
using Catch::Approx;

namespace
{
    constexpr double kC4 = 261.6256;

    const ConsonantInterval* dipNear (const std::vector<ConsonantInterval>& v, double cents, double tolerance = 1.0)
    {
        for (const auto& i : v)
            if (std::abs (i.cents - cents) <= tolerance)
                return &i;
        return nullptr;
    }

    bool contains (const std::vector<DivisionFit>& fits, int n)
    {
        return std::any_of (fits.begin(), fits.end(), [n] (const auto& f) { return f.divisions == n; });
    }
}

TEST_CASE ("TimbreScale: harmonic tones make the just intervals consonant")
{
    const auto s = presetSpectrum (SpectrumPreset::harmonic, kC4);
    const auto dips = consonantIntervals (kC4, s, s);

    const std::vector<std::pair<double, std::string>> expected { { 315.6, "6/5" }, { 386.3, "5/4" }, { 498.0, "4/3" },
                                                                 { 702.0, "3/2" }, { 884.4, "5/3" }, { 1200.0, "2/1" } };
    for (const auto& [cents, ratio] : expected)
    {
        const auto* dip = dipNear (dips, cents);
        INFO (ratio);
        REQUIRE (dip != nullptr);
        CHECK (dip->ratioText() == ratio);
    }
    // The fifth is a deeper dip than the third; ascending order.
    CHECK (dipNear (dips, 702.0)->prominence > dipNear (dips, 386.3)->prominence);
    CHECK (std::is_sorted (dips.begin(), dips.end(), [] (const auto& a, const auto& b) { return a.cents < b.cents; }));

    const auto scale = timbreScale (dips, 7);
    CHECK (scale.periodFromTimbre);
    CHECK (scale.periodCents == Approx (1200.0).margin (0.2));
    REQUIRE (scale.stepCents.size() == 7);
    CHECK (scale.stepCents.front() == 0.0);

    const auto divisions = bestDivisions (dips, scale.periodCents);
    CHECK (contains (divisions, 12));
    CHECK (contains (divisions, 19));
    CHECK (contains (divisions, 31));
    CHECK_FALSE (contains (divisions, 13));
}

TEST_CASE ("TimbreScale: the spectrum overload agrees with the timbre one")
{
    const std::array cents { 0.0, 100.0, 386.0, 702.0, 1200.0 };
    const auto s = presetSpectrum (SpectrumPreset::harmonic, 220.0);
    const auto a = dissonanceCurve (220.0, s, s, cents);
    const auto b = dissonanceCurve (220.0, Timbre::harmonic, cents);
    for (std::size_t i = 0; i < cents.size(); ++i)
        CHECK (a[i] == Approx (b[i]).epsilon (1e-9));
}

TEST_CASE ("TimbreScale: a stretched timbre has a stretched octave")
{
    // Sethares' example: partials stretched so that the octave becomes 2.1/1.
    const double pseudoOctave = 1200.0 * std::log2 (2.1);
    const auto s = stretchSpectrum (presetSpectrum (SpectrumPreset::harmonic, kC4), pseudoOctave);
    CHECK (s[1].ratio == Approx (2.1));
    CHECK (s[3].ratio == Approx (2.1 * 2.1));

    const auto dips = consonantIntervals (kC4, s, s);
    const auto scale = timbreScale (dips, 12);
    CHECK (scale.periodCents == Approx (pseudoOctave).margin (0.2));
    CHECK (dipNear (dips, 1200.0, 10.0) == nullptr);
    CHECK (contains (bestDivisions (dips, scale.periodCents), 12)); // 12 equal steps of the stretched octave
}

TEST_CASE ("TimbreScale: odd harmonics repeat at the twelfth (Bohlen-Pierce)")
{
    const auto s = presetSpectrum (SpectrumPreset::clarinet, kC4);
    const auto dips = consonantIntervals (kC4, s, s);
    const auto period = timbrePeriod (dips);
    CHECK (period.periodCents == Approx (1901.96).margin (0.2));
    CHECK (contains (bestDivisions (dips, period.periodCents), 13));
}

TEST_CASE ("TimbreScale: bonang with a harmonic tone gives the slendro (about 5-TET)")
{
    const auto bonang = presetSpectrum (SpectrumPreset::bonang, kC4);
    const auto voice = presetSpectrum (SpectrumPreset::harmonic, kC4);
    const auto dips = consonantIntervals (kC4, voice, bonang);
    for (const double step : { 240.0, 480.0, 720.0, 960.0, 1200.0 })
        CHECK (dipNear (dips, step, 20.0) != nullptr);
    CHECK (contains (bestDivisions (dips, 1200.0), 5));

    // The two orders are not the same curve.
    CHECK (intervalRoughness (kC4, voice, bonang, 300.0) != Approx (intervalRoughness (kC4, bonang, voice, 300.0)));
}

TEST_CASE ("TimbreScale: scale size and gaps")
{
    const auto s = presetSpectrum (SpectrumPreset::guitar, kC4);
    const auto dips = consonantIntervals (kC4, s, s);
    const auto pentatonic = timbreScale (dips, 5);
    CHECK (pentatonic.stepCents.size() == 5);
    for (int notes = 1; notes < 20; ++notes)
    {
        const auto scale = timbreScale (dips, notes, 45.0);
        CHECK (static_cast<int> (scale.stepCents.size()) <= notes);
        for (std::size_t i = 1; i < scale.stepCents.size(); ++i)
            CHECK (scale.stepCents[i] - scale.stepCents[i - 1] >= 45.0);
        CHECK (scale.periodCents - scale.stepCents.back() >= 45.0);
    }

    // A single partial: no dip at all, the octave is assumed.
    const Spectrum sine { { 1.0, 1.0 } };
    const auto none = consonantIntervals (kC4, sine, sine);
    CHECK (none.empty());
    CHECK_FALSE (timbreScale (none, 7).periodFromTimbre);
    CHECK (timbreScale (none, 7).stepCents.size() == 1);
    CHECK (bestDivisions (none, 1200.0).empty());
    CHECK (consonantIntervals (kC4, {}, sine).empty());
}

TEST_CASE ("TimbreScale: fit of a tuning")
{
    const std::vector<ConsonantInterval> dips { { 702.0, 0.0, 0.3, 3, 2 }, { 1200.0, 0.0, 0.1, 2, 1 } };
    const std::array fifth { 0.0, 700.0 };
    const auto fit = fitSteps (dips, fifth, 1200.0);
    CHECK (fit.divisions == 2);
    CHECK (fit.meanErrorCents == Approx (0.3 * 2.0 / 0.4)); // the octave is exact
}

TEST_CASE ("TimbreScale: normaliseSpectrum")
{
    const auto s = normaliseSpectrum ({ { 3.0, 0.2 }, { 1.0, 0.4 }, { -1.0, 1.0 }, { 2.0, 0.0 } });
    REQUIRE (s.size() == 2);
    CHECK (s[0] == SpectrumPartial { 1.0, 1.0 });
    CHECK (s[1].amplitude == Approx (0.5));

    Spectrum many;
    for (int i = 1; i <= 40; ++i)
        many.push_back ({ static_cast<double> (i), static_cast<double> (i) });
    const auto kept = normaliseSpectrum (many);
    CHECK (kept.size() == kMaxSpectrumPartials);
    CHECK (kept.back().ratio == 40.0);

    for (const auto& p : spectrumPresets())
        CHECK (normaliseSpectrum (presetSpectrum (p.preset, kC4)) == presetSpectrum (p.preset, kC4));
}

TEST_CASE ("TimbreScale: the spectrum of a rendered note is measured back")
{
    for (const double rate : { 44100.0, 48000.0 })
        for (const auto preset : { SpectrumPreset::harmonic, SpectrumPreset::bar, SpectrumPreset::bonang })
        {
            const auto original = presetSpectrum (preset, kC4);
            const std::array note { SpectrumNote { kC4, original, 0.25 } }; // after a silence
            const auto audio = renderSpectrumNotes (note, rate);
            CHECK (*std::max_element (audio.begin(), audio.end()) <= 0.5001f);

            const auto measured = measureSpectrum (audio, rate);
            REQUIRE (measured.has_value());
            CHECK (std::abs (centsBetween (kC4, measured->fundamentalHz)) < 1.0);
            REQUIRE (measured->spectrum.size() == original.size());
            for (std::size_t i = 0; i < original.size(); ++i)
            {
                CHECK (std::abs (centsBetween (original[i].ratio, measured->spectrum[i].ratio)) < 1.0);
                CHECK (measured->spectrum[i].amplitude == Approx (original[i].amplitude).margin (0.03));
            }
        }

    CHECK_FALSE (measureSpectrum (std::vector<float> (48000, 0.0f), 48000.0).has_value());
    CHECK_FALSE (measureSpectrum (std::vector<float> (10, 0.5f), 48000.0).has_value());
}

TEST_CASE ("TimbreScale: a short capture is enough")
{
    // The spectrogram keeps 8192 samples.
    const auto original = presetSpectrum (SpectrumPreset::bar, 440.0);
    const std::array note { SpectrumNote { 440.0, original } };
    auto audio = renderSpectrumNotes (note, 48000.0);
    audio.erase (audio.begin(), audio.begin() + 20000);
    audio.resize (8192);
    const auto measured = measureSpectrum (audio, 48000.0);
    REQUIRE (measured.has_value());
    REQUIRE (measured->spectrum.size() == original.size());
    CHECK (measured->fundamentalHz == Approx (440.0).epsilon (0.001));
    CHECK (measured->spectrum[1].ratio == Approx (2.756).epsilon (0.001));
}
