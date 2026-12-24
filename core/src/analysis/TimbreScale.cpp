#include "mbox/analysis/TimbreScale.h"

#include "mbox/analysis/Transcription.h" // fft

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <limits>
#include <numbers>
#include <numeric>

namespace mbox::analysis
{

namespace
{
    constexpr double kMaxFrequency = 12000.0;
    constexpr double kRatioTolerance = 4.0; // cents
    constexpr double kPi = std::numbers::pi;

    constexpr std::array<SpectrumPresetInfo, 8> kPresets { {
        { SpectrumPreset::harmonic, "harmonic", "Harmonique", "Partiels 1, 2, 3... d'amplitude 1/n : voix, cordes, vents" },
        { SpectrumPreset::piano, "piano", "Piano", "Le piano de Music Box : partiels légèrement étirés par la raideur des cordes" },
        { SpectrumPreset::guitar, "guitar", "Guitare", "La guitare de Music Box : harmonique, plus brillante" },
        { SpectrumPreset::clarinet, "clarinet", "Clarinette (impairs)", "Harmoniques impairs seulement : 1, 3, 5, 7..." },
        { SpectrumPreset::bell, "bell", "Cloche d'église", "Cloche accordée : bourdon, prime, tierce mineure, quinte, nominal..." },
        { SpectrumPreset::bar, "bar", "Barre métallique", "Barre libre idéale : 1, 2,76, 5,40, 8,93" },
        { SpectrumPreset::renat, "renat", "Renat (Thaïlande)", "Xylophone thaï mesuré par Sethares : 1, 1,47, 2,85, 5,48, 8,88" },
        { SpectrumPreset::bonang, "bonang", "Bonang (gamelan)", "Gong du gamelan javanais mesuré par Sethares : 1, 1,52, 3,46, 3,92" },
    } };

    double ratioCents (double r) { return 1200.0 * std::log2 (r); }

    /** Simplest ratio n/d (smallest n * d, d <= 16) within kRatioTolerance of an interval. */
    void nameRatio (ConsonantInterval& interval)
    {
        const double value = std::exp2 (interval.cents / 1200.0);
        std::int64_t best = std::numeric_limits<std::int64_t>::max();
        for (std::int64_t d = 1; d <= 16; ++d)
        {
            const auto n = static_cast<std::int64_t> (std::llround (value * static_cast<double> (d)));
            if (n <= d || std::gcd (n, d) != 1 || n * d >= best || n * d > 150)
                continue;
            if (std::abs (ratioCents (static_cast<double> (n) / static_cast<double> (d)) - interval.cents) <= kRatioTolerance)
            {
                best = n * d;
                interval.num = n;
                interval.den = d;
            }
        }
    }
} // namespace

//==============================================================================
std::span<const SpectrumPresetInfo> spectrumPresets() noexcept { return kPresets; }

Spectrum normaliseSpectrum (Spectrum s)
{
    std::erase_if (s, [] (const SpectrumPartial& p)
                   { return ! std::isfinite (p.ratio) || ! std::isfinite (p.amplitude) || p.ratio <= 0.0 || p.amplitude <= 0.0; });
    if (s.size() > kMaxSpectrumPartials)
    {
        std::stable_sort (s.begin(), s.end(), [] (const auto& a, const auto& b) { return a.amplitude > b.amplitude; });
        s.resize (kMaxSpectrumPartials);
    }
    std::stable_sort (s.begin(), s.end(), [] (const auto& a, const auto& b) { return a.ratio < b.ratio; });

    double peak = 0.0;
    for (const auto& p : s)
        peak = std::max (peak, p.amplitude);
    if (peak > 0.0)
        for (auto& p : s)
            p.amplitude /= peak;
    return s;
}

Spectrum presetSpectrum (SpectrumPreset preset, double f0)
{
    const auto fromTimbre = [f0] (Timbre timbre)
    {
        Spectrum s;
        for (const auto& p : tonePartials (f0, timbre))
            s.push_back ({ p.frequency / f0, p.amplitude });
        return normaliseSpectrum (std::move (s));
    };

    switch (preset)
    {
        case SpectrumPreset::harmonic:
        {
            Spectrum s;
            for (int n = 1; n <= 10; ++n)
                s.push_back ({ static_cast<double> (n), harmonicAmplitude (n) });
            return s;
        }
        case SpectrumPreset::piano:  return fromTimbre (Timbre::piano);
        case SpectrumPreset::guitar: return fromTimbre (Timbre::guitar);
        case SpectrumPreset::clarinet:
        {
            Spectrum s;
            for (int n = 1; n <= 13; n += 2)
                s.push_back ({ static_cast<double> (n), harmonicAmplitude (n) });
            return s;
        }
        // The ratios are measured / theoretical; the amplitudes are typical values, they change with the strike.
        case SpectrumPreset::bell:
            return { { 0.5, 0.6 }, { 1.0, 0.8 }, { 1.2, 1.0 }, { 1.5, 0.3 }, { 2.0, 0.9 },
                     { 2.5, 0.35 }, { 8.0 / 3.0, 0.3 }, { 3.0, 0.5 }, { 4.0, 0.4 } };
        case SpectrumPreset::bar:
            return { { 1.0, 1.0 }, { 2.756, 0.8 }, { 5.404, 0.6 }, { 8.933, 0.4 } };
        case SpectrumPreset::renat:
            return { { 1.0, 1.0 }, { 1.47, 0.5 }, { 2.85, 0.8 }, { 5.48, 0.6 }, { 8.88, 0.4 } };
        case SpectrumPreset::bonang:
            return { { 1.0, 1.0 }, { 1.52, 0.9 }, { 3.46, 0.7 }, { 3.92, 0.6 } };
    }
    return {};
}

Spectrum stretchSpectrum (Spectrum s, double pseudoOctaveCents)
{
    const double exponent = pseudoOctaveCents / 1200.0;
    for (auto& p : s)
        p.ratio = std::pow (p.ratio, exponent);
    return s;
}

//==============================================================================
double intervalRoughness (double f0, const Spectrum& low, const Spectrum& high, double cents)
{
    const double f1 = f0 * std::exp2 (cents / 1200.0);
    double total = 0.0;
    for (const auto& a : low)
    {
        const double fa = f0 * a.ratio;
        if (fa >= kMaxFrequency)
            continue;
        for (const auto& b : high)
            if (const double fb = f1 * b.ratio; fb < kMaxFrequency)
                total += pairRoughness (fa, a.amplitude, fb, b.amplitude);
    }
    return total;
}

std::vector<double> dissonanceCurve (double f0, const Spectrum& low, const Spectrum& high, std::span<const double> cents)
{
    std::vector<double> curve;
    curve.reserve (cents.size());
    for (const double c : cents)
        curve.push_back (intervalRoughness (f0, low, high, c));
    return curve;
}

std::string ConsonantInterval::ratioText() const
{
    return hasRatio() ? std::to_string (num) + "/" + std::to_string (den) : std::string {};
}

std::vector<ConsonantInterval> consonantIntervals (double f0, const Spectrum& low, const Spectrum& high,
                                                   double maxCents, double minProminence)
{
    std::vector<ConsonantInterval> found;
    if (f0 <= 0.0 || low.empty() || high.empty() || maxCents <= 0.0)
        return found;

    // One value per cent, some way past the end so that the last dip has its right shoulder.
    std::vector<double> grid (static_cast<std::size_t> (maxCents) + 201);
    std::iota (grid.begin(), grid.end(), 0.0);
    const auto curve = dissonanceCurve (f0, low, high, grid);
    const double top = *std::max_element (curve.begin(), curve.end());
    if (top <= 0.0)
        return found;

    for (std::size_t i = 1; i + 1 < curve.size(); ++i)
    {
        if (! (curve[i] < curve[i - 1] && curve[i] <= curve[i + 1]))
            continue;

        // Shoulders: the highest point on each side before the curve gets lower than the dip.
        double left = curve[i], right = curve[i];
        for (std::size_t k = i; k-- > 0 && curve[k] >= curve[i];)
            left = std::max (left, curve[k]);
        for (std::size_t k = i + 1; k < curve.size() && curve[k] >= curve[i]; ++k)
            right = std::max (right, curve[k]);

        ConsonantInterval interval;
        interval.prominence = (std::min (left, right) - curve[i]) / top;
        if (interval.prominence < minProminence)
            continue;

        interval.roughness = curve[i];
        interval.cents = grid[i];
        for (int k = -10; k <= 10; ++k)
        {
            const double c = grid[i] + 0.1 * k;
            if (const double r = intervalRoughness (f0, low, high, c); r < interval.roughness)
            {
                interval.roughness = r;
                interval.cents = c;
            }
        }
        // The unison is not an interval; a ripple at its foot neither.
        if (interval.cents < 20.0 || interval.cents > maxCents)
            continue;
        nameRatio (interval);
        found.push_back (interval);
    }
    return found;
}

//==============================================================================
TimbreScale timbrePeriod (std::span<const ConsonantInterval> intervals)
{
    const auto deepest = [&] (double from, double to, double minProminence)
    {
        const ConsonantInterval* best = nullptr;
        for (const auto& i : intervals)
            if (i.cents >= from && i.cents <= to && i.prominence >= minProminence && (best == nullptr || i.prominence > best->prominence))
                best = &i;
        return best;
    };

    const auto* period = deepest (1185.0, 1215.0, 0.1);
    if (period == nullptr)
        period = deepest (1000.0, 1400.0, 0.1);
    if (period == nullptr)
        period = deepest (1400.0, 2000.0, 0.1);
    if (period == nullptr)
        return { { 0.0 }, 1200.0, false };
    return { { 0.0 }, period->cents, true };
}

TimbreScale timbreScale (std::span<const ConsonantInterval> intervals, int maxNotes, double minGapCents)
{
    auto scale = timbrePeriod (intervals);
    std::vector<ConsonantInterval> byDepth (intervals.begin(), intervals.end());
    std::stable_sort (byDepth.begin(), byDepth.end(), [] (const auto& a, const auto& b) { return a.prominence > b.prominence; });

    for (const auto& i : byDepth)
    {
        if (static_cast<int> (scale.stepCents.size()) >= maxNotes)
            break;
        const bool free = scale.periodCents - i.cents >= minGapCents
                       && std::all_of (scale.stepCents.begin(), scale.stepCents.end(),
                                       [&] (double c) { return std::abs (c - i.cents) >= minGapCents; });
        if (free)
            scale.stepCents.push_back (i.cents);
    }
    std::sort (scale.stepCents.begin(), scale.stepCents.end());
    return scale;
}

DivisionFit fitSteps (std::span<const ConsonantInterval> intervals, std::span<const double> stepCents, double periodCents)
{
    DivisionFit fit;
    fit.divisions = static_cast<int> (stepCents.size());
    if (stepCents.empty() || periodCents <= 0.0)
        return fit;

    double weights = 0.0, error = 0.0;
    for (const auto& i : intervals)
    {
        const double inPeriod = i.cents - periodCents * std::floor (i.cents / periodCents);
        double nearest = periodCents - inPeriod; // the next period
        for (const double s : stepCents)
            nearest = std::min (nearest, std::abs (s - inPeriod));
        error += i.prominence * nearest;
        weights += i.prominence;
    }
    if (weights > 0.0)
        fit.meanErrorCents = error / weights;
    fit.relativeError = fit.meanErrorCents * static_cast<double> (fit.divisions) / periodCents;
    return fit;
}

std::vector<DivisionFit> bestDivisions (std::span<const ConsonantInterval> intervals, double periodCents, int minDivisions, int maxDivisions)
{
    std::vector<DivisionFit> best;
    // The period itself is exact in every division: it says nothing.
    std::vector<ConsonantInterval> inside;
    std::copy_if (intervals.begin(), intervals.end(), std::back_inserter (inside),
                  [&] (const auto& i) { return i.cents < periodCents - 1.0; });
    if (inside.empty() || periodCents <= 0.0)
        return best;

    double record = std::numeric_limits<double>::max();
    for (int n = std::max (1, minDivisions); n <= maxDivisions; ++n)
    {
        std::vector<double> steps (static_cast<std::size_t> (n));
        for (int k = 0; k < n; ++k)
            steps[static_cast<std::size_t> (k)] = periodCents * k / n;
        const auto fit = fitSteps (inside, steps, periodCents);
        if (fit.meanErrorCents < record - 1e-9)
        {
            record = fit.meanErrorCents;
            if (fit.relativeError < 0.16)
                best.push_back (fit);
        }
    }
    return best;
}

//==============================================================================
std::optional<MeasuredSpectrum> measureSpectrum (std::span<const float> samples, double sampleRate, std::size_t maxPartials)
{
    if (samples.size() < 1024 || sampleRate <= 0.0)
        return std::nullopt;

    // Loudest 10 ms block, then the window starts 30 ms later, once the attack noise is over.
    const auto block = std::max<std::size_t> (1, static_cast<std::size_t> (0.01 * sampleRate));
    std::size_t loudest = 0;
    double loudestEnergy = 0.0;
    for (std::size_t start = 0; start + block <= samples.size(); start += block)
    {
        double energy = 0.0;
        for (std::size_t i = start; i < start + block; ++i)
            energy += static_cast<double> (samples[i]) * samples[i];
        if (energy > loudestEnergy)
        {
            loudestEnergy = energy;
            loudest = start;
        }
    }
    if (loudestEnergy / static_cast<double> (block) < 1e-9) // under -90 dBFS
        return std::nullopt;

    const auto wanted = std::min (samples.size(), static_cast<std::size_t> (0.7 * sampleRate));
    std::size_t start = loudest + 3 * block;
    start = std::min (start, samples.size() - std::min (samples.size(), wanted)); // a late peak: the end of the recording
    const std::size_t length = std::min (wanted, samples.size() - start);

    // Zero padding (at least x2) for the precision of the peaks. Blackman-Harris:
    // its side lobes (-92 dB) are never taken for partials.
    std::size_t size = 1;
    while (size < 2 * length)
        size *= 2;
    std::vector<double> re (size, 0.0), im (size, 0.0);
    for (std::size_t i = 0; i < length; ++i)
    {
        const double x = 2.0 * kPi * static_cast<double> (i) / static_cast<double> (length - 1);
        const double w = 0.35875 - 0.48829 * std::cos (x) + 0.14128 * std::cos (2.0 * x) - 0.01168 * std::cos (3.0 * x);
        re[i] = w * samples[start + i];
    }
    fft (re, im);

    const double binWidth = sampleRate / static_cast<double> (size);
    const auto bins = std::min (size / 2, static_cast<std::size_t> (kMaxFrequency / binWidth));
    std::vector<float> db (bins);
    float loudestBin = -300.0f;
    const auto firstBin = static_cast<std::size_t> (25.0 / binWidth); // rumble
    for (std::size_t k = 0; k < bins; ++k)
    {
        db[k] = k < firstBin ? -300.0f : static_cast<float> (20.0 * std::log10 (std::hypot (re[k], im[k]) + 1e-15));
        loudestBin = std::max (loudestBin, db[k]);
    }

    // Strongest first; two peaks closer than 30 cents are one partial (unison strings, vibrato).
    std::vector<SpectralPeak> peaks;
    for (const auto& p : findPeaks (db, binWidth, loudestBin - 45.0f, 400))
    {
        const bool isNew = p.frequency > 0.0 && std::none_of (peaks.begin(), peaks.end(), [&] (const auto& q)
                                                              { return std::abs (centsBetween (p.frequency, q.frequency)) < 30.0; });
        if (isNew)
            peaks.push_back (p);
        if (peaks.size() >= std::min (maxPartials, kMaxSpectrumPartials))
            break;
    }
    if (peaks.empty())
        return std::nullopt;

    MeasuredSpectrum measured;
    measured.fundamentalHz = std::numeric_limits<double>::max();
    for (const auto& p : peaks)
        if (p.magnitude > peaks.front().magnitude - 30.0)
            measured.fundamentalHz = std::min (measured.fundamentalHz, p.frequency);
    for (const auto& p : peaks)
        measured.spectrum.push_back ({ p.frequency / measured.fundamentalHz, std::pow (10.0, (p.magnitude - peaks.front().magnitude) / 20.0) });
    measured.spectrum = normaliseSpectrum (std::move (measured.spectrum));
    return measured;
}

//==============================================================================
std::vector<float> renderSpectrumNotes (std::span<const SpectrumNote> notes, double sampleRate, double noteSeconds)
{
    if (notes.empty() || sampleRate <= 0.0 || noteSeconds <= 0.0)
        return {};

    double end = 0.0;
    for (const auto& n : notes)
        end = std::max (end, std::max (0.0, n.startSeconds) + noteSeconds);
    std::vector<double> mix (static_cast<std::size_t> (std::ceil (end * sampleRate)) + 1, 0.0);

    const auto length = static_cast<std::size_t> (noteSeconds * sampleRate);
    const double attack = 0.008 * sampleRate, fade = 0.06 * sampleRate;
    for (const auto& note : notes)
    {
        const auto offset = static_cast<std::size_t> (std::max (0.0, note.startSeconds) * sampleRate);
        for (const auto& p : note.spectrum)
        {
            const double f = note.frequencyHz * p.ratio;
            if (f <= 0.0 || f >= std::min (kMaxFrequency, 0.45 * sampleRate))
                continue;
            // A decaying phasor: one complex multiplication per sample instead of a sine.
            const double w = 2.0 * kPi * f / sampleRate;
            const double decay = std::exp (-1.1 / sampleRate);
            const double turnRe = decay * std::cos (w), turnIm = decay * std::sin (w);
            double re = p.amplitude, im = 0.0;
            for (std::size_t i = 0; i < length && offset + i < mix.size(); ++i)
            {
                const double x = static_cast<double> (i);
                const double edges = std::min ({ 1.0, x / attack, (static_cast<double> (length) - x) / fade });
                mix[offset + i] += edges * im;
                const double next = re * turnRe - im * turnIm;
                im = re * turnIm + im * turnRe;
                re = next;
            }
        }
    }

    double peak = 0.0;
    for (const double v : mix)
        peak = std::max (peak, std::abs (v));
    std::vector<float> out (mix.size(), 0.0f);
    if (peak > 0.0)
        std::transform (mix.begin(), mix.end(), out.begin(), [g = 0.5 / peak] (double v) { return static_cast<float> (v * g); });
    return out;
}

} // namespace mbox::analysis
