#include "mbox/analysis/Dissonance.h"

#include "mbox/sound/Instruments.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mbox::analysis
{

const char* timbreName (Timbre timbre) noexcept
{
    switch (timbre)
    {
        case Timbre::harmonic: return "Harmonique";
        case Timbre::piano:    return "Piano";
        case Timbre::guitar:   return "Guitare";
    }
    return "";
}

std::vector<Partial> tonePartials (double f0, Timbre timbre, int source, double maxFrequencyHz)
{
    std::vector<Partial> partials;
    if (f0 <= 0.0)
        return partials;

    switch (timbre)
    {
        case Timbre::harmonic:
            for (int n = 1; n <= 10 && n * f0 < maxFrequencyHz; ++n)
                partials.push_back ({ n * f0, harmonicAmplitude (n, 1.0), source, n });
            break;

        case Timbre::piano:
        {
            // Same spectrum as sound::PianoTone::start at a medium velocity (0.75):
            // stretched partials, hammer position comb, hardness slope, felt low-pass.
            constexpr double velocity = 0.75;
            const double B = sound::PianoTone::inharmonicityFor (f0);
            const double hammerPos = 1.0 / 7.3;
            const double hardness = 1.9 - 0.9 * velocity;
            const double cutoff = 1200.0 + 4000.0 * velocity;
            for (int n = 1; n <= 16; ++n)
            {
                const double fn = sound::PianoTone::partialFrequency (f0, n, B);
                if (fn >= maxFrequencyHz)
                    break;
                const double shape = std::abs (std::sin (std::numbers::pi * n * hammerPos)) + 0.05;
                const double a = shape / std::pow (static_cast<double> (n), hardness) / (1.0 + (fn / cutoff) * (fn / cutoff));
                partials.push_back ({ fn, a, source, n });
            }
            break;
        }

        case Timbre::guitar:
        {
            // Karplus-Strong string of sound::PluckedString: harmonic partials, plucked
            // at 0.13 of the string (comb), excitation and loop filter dulling the top.
            constexpr double pick = 0.13;
            for (int n = 1; n <= 16 && n * f0 < maxFrequencyHz; ++n)
            {
                const double fn = n * f0;
                const double comb = std::abs (std::sin (std::numbers::pi * n * pick)) + 0.03;
                const double a = comb / std::pow (static_cast<double> (n), 0.9) / (1.0 + (fn / 3500.0) * (fn / 3500.0));
                partials.push_back ({ fn, a, source, n });
            }
            break;
        }
    }

    // Strongest partial = 1 so that every timbre is on the same scale.
    double peak = 0.0;
    for (const auto& p : partials)
        peak = std::max (peak, p.amplitude);
    if (peak > 0.0)
        for (auto& p : partials)
            p.amplitude /= peak;
    return partials;
}

std::vector<Partial> chordPartials (std::span<const double> fundamentalsHz, Timbre timbre, double maxFrequencyHz)
{
    std::vector<Partial> all;
    for (std::size_t i = 0; i < fundamentalsHz.size(); ++i)
    {
        const auto tone = tonePartials (fundamentalsHz[i], timbre, static_cast<int> (i), maxFrequencyHz);
        all.insert (all.end(), tone.begin(), tone.end());
    }
    std::sort (all.begin(), all.end(), [] (const Partial& a, const Partial& b) { return a.frequency < b.frequency; });
    return all;
}

double chordRoughness (std::span<const double> fundamentalsHz, Timbre timbre)
{
    if (fundamentalsHz.empty())
        return 0.0;
    // Only pairs of partials of two different notes: the roughness of a note
    // with itself is part of its timbre, the same for every chord.
    const auto partials = chordPartials (fundamentalsHz, timbre);
    double total = 0.0;
    for (std::size_t i = 0; i < partials.size(); ++i)
        for (std::size_t j = i + 1; j < partials.size(); ++j)
            if (partials[i].source != partials[j].source)
                total += pairRoughness (partials[i].frequency, partials[i].amplitude,
                                        partials[j].frequency, partials[j].amplitude);
    return total;
}

double referenceRoughness (Timbre timbre)
{
    static const double references[] = {
        [] { const double f[] = { midiToFrequency (60), midiToFrequency (61) }; return chordRoughness (f, Timbre::harmonic); }(),
        [] { const double f[] = { midiToFrequency (60), midiToFrequency (61) }; return chordRoughness (f, Timbre::piano); }(),
        [] { const double f[] = { midiToFrequency (60), midiToFrequency (61) }; return chordRoughness (f, Timbre::guitar); }(),
    };
    return references[static_cast<int> (timbre)];
}

double sensoryDissonance (double r, Timbre timbre)
{
    const double x = r / referenceRoughness (timbre) - 0.8;
    return x <= 0.0 ? 0.0 : 1.0 - std::exp (-x / 2.2);
}

std::vector<double> dissonanceCurve (double f0, Timbre timbre, std::span<const double> cents)
{
    std::vector<double> curve;
    curve.reserve (cents.size());
    for (const auto c : cents)
    {
        const double pair[] = { f0, f0 * std::exp2 (c / 1200.0) };
        curve.push_back (chordRoughness (pair, timbre));
    }
    return curve;
}

} // namespace mbox::analysis
