#include "mbox/analysis/Dissonance.h"
#include "mbox/i18n/Translation.h"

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
        case Timbre::harmonic: return tr ("Harmonique");
        case Timbre::piano:    return tr ("Piano");
        case Timbre::guitar:   return tr ("Guitare");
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
            // The string of sound::PianoTone at a medium velocity: stretched partials,
            // hammer position comb, felt. Without the soundboard, whose resonances
            // would make the same chord rougher in one key than in another.
            constexpr double velocity = 0.75;
            const double B = sound::PianoTone::inharmonicityFor (f0);
            for (int n = 1; n <= 16; ++n)
            {
                const double fn = sound::PianoTone::partialFrequency (f0, n, B);
                if (fn >= maxFrequencyHz)
                    break;
                partials.push_back ({ fn, std::abs (sound::PianoTone::stringLevel (n, fn, f0, velocity)), source, n });
            }
            break;
        }

        case Timbre::guitar:
        {
            // The string of sound::PluckedString at a medium velocity, without the body
            // (as for the piano). It is hardly stiff: harmonic partials.
            constexpr double velocity = 0.75;
            for (int n = 1; n <= 16 && n * f0 < maxFrequencyHz; ++n)
                partials.push_back ({ n * f0, std::abs (sound::PluckedString::stringLevel (n, n * f0, velocity)), source, n });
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
