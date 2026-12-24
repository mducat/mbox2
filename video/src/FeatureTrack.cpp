#include "mbox/video/FeatureTrack.h"

#include <mbox/analysis/Transcription.h> // fft, resample

#include <algorithm>
#include <atomic>
#include <cmath>
#include <numbers>
#include <thread>

namespace mbox::video
{

namespace
{
    constexpr double kPi = std::numbers::pi;
    constexpr std::size_t kFft = 8192;
    constexpr std::size_t kLongWindow = 8192;  // fine pitch: bass, chroma
    constexpr std::size_t kShortWindow = 2048; // sharp in time: attacks, treble
    constexpr double kSplitHz = 900.0;         // short window above
    constexpr float kRangeDb = 54.0f;
    constexpr double kTiltDbPerOctave = 3.0;   // music falls by about this much per octave

    std::uint8_t toByte (float v) { return static_cast<std::uint8_t> (std::lround (std::clamp (v, 0.0f, 1.0f) * 255.0f)); }

    /** Instant attack, exponential release. */
    void release (std::vector<float>& data, std::size_t stride, double seconds)
    {
        const auto keep = static_cast<float> (std::exp (-1.0 / (seconds * FeatureTrack::kRate)));
        for (std::size_t i = stride; i < data.size(); ++i)
            data[i] = std::max (data[i], data[i - stride] * keep);
    }

    /** Rounds the corners left by an instant attack (centred, so nothing is late). */
    void soften (std::vector<float>& data, std::size_t stride)
    {
        if (data.size() < 3 * stride)
            return;
        std::vector<float> previous (data.begin(), data.begin() + static_cast<std::ptrdiff_t> (stride));
        for (std::size_t i = stride; i + stride < data.size(); ++i)
        {
            const float current = data[i];
            data[i] = 0.25f * previous[i % stride] + 0.5f * current + 0.25f * data[i + stride];
            previous[i % stride] = current;
        }
    }

    float highest (const std::vector<float>& v) { return v.empty() ? 0.0f : *std::max_element (v.begin(), v.end()); }
}

FeatureTrack FeatureTrack::analyse (std::span<const float> input, double sampleRate, const theory::Tuning& tuning, const Progress& progress)
{
    FeatureTrack track;
    track.tuning = tuning;
    if (input.empty() || sampleRate <= 0.0)
        return track;

    std::vector<float> converted;
    if (sampleRate > 50000.0) // nothing to see above 20 kHz
    {
        converted = analysis::resample (input, sampleRate, 44100.0);
        input = converted;
        sampleRate = 44100.0;
    }

    const auto numFrames = static_cast<std::size_t> (std::ceil (static_cast<double> (input.size()) / sampleRate * kRate)) + 1;
    const auto n = static_cast<std::size_t> (tuning.divisions());
    const double middleC = tuning.frequencyOf (tuning.middleC());
    const double binHz = sampleRate / static_cast<double> (kFft);
    const std::size_t numBins = kFft / 2;

    std::vector<double> longWindow (kLongWindow), shortWindow (kShortWindow);
    for (std::size_t i = 0; i < kLongWindow; ++i)
        longWindow[i] = (0.5 - 0.5 * std::cos (2.0 * kPi * (static_cast<double> (i) + 0.5) / kLongWindow)) * 4.0 / kLongWindow;
    for (std::size_t i = 0; i < kShortWindow; ++i)
        shortWindow[i] = (0.5 - 0.5 * std::cos (2.0 * kPi * (static_cast<double> (i) + 0.5) / kShortWindow)) * 4.0 / kShortWindow;

    // Bins of each band, and the step of the tuning closest to each frequency.
    std::array<double, kBands + 1> edges {};
    for (int b = 0; b <= kBands; ++b)
        edges[static_cast<std::size_t> (b)] = middleC / 8.0 * std::exp2 ((b - 0.5) / kBandsPerOctave);

    std::vector<float> bandDb (numFrames * kBands), chroma (numFrames * n), bassNotes (numFrames * n), flux (numFrames);
    std::vector<float> level (numFrames), low (numFrames), mid (numFrames), high (numFrames);

    std::atomic<std::size_t> nextBlock { 0 }, done { 0 };
    std::atomic<bool> cancelled { false };
    constexpr std::size_t kBlock = 64;

    auto work = [&] (bool reports)
    {
        std::vector<double> re (kFft), im (kFft);
        std::vector<float> longMag (numBins + 1), shortMag (numBins + 1), before (numBins + 1);

        // One transform for both windows: the long one in the real part, the short one in the imaginary part.
        auto transform = [&] (std::size_t frame)
        {
            const auto centre = static_cast<std::ptrdiff_t> (std::llround (static_cast<double> (frame) / kRate * sampleRate));
            auto sample = [&] (std::ptrdiff_t i) { return i >= 0 && i < static_cast<std::ptrdiff_t> (input.size()) ? static_cast<double> (input[static_cast<std::size_t> (i)]) : 0.0; };
            for (std::size_t i = 0; i < kFft; ++i)
                re[i] = sample (centre - static_cast<std::ptrdiff_t> (kLongWindow / 2) + static_cast<std::ptrdiff_t> (i)) * longWindow[i];
            std::fill (im.begin(), im.end(), 0.0);
            for (std::size_t i = 0; i < kShortWindow; ++i)
                im[i] = sample (centre - static_cast<std::ptrdiff_t> (kShortWindow / 2) + static_cast<std::ptrdiff_t> (i)) * shortWindow[i];
            analysis::fft (re, im);
            for (std::size_t k = 1; k < numBins; ++k)
            {
                const double ar = 0.5 * (re[k] + re[kFft - k]), ai = 0.5 * (im[k] - im[kFft - k]);
                const double br = 0.5 * (im[k] + im[kFft - k]), bi = -0.5 * (re[k] - re[kFft - k]);
                longMag[k] = static_cast<float> (std::sqrt (ar * ar + ai * ai));
                shortMag[k] = static_cast<float> (std::sqrt (br * br + bi * bi));
            }
        };

        for (;;)
        {
            const std::size_t first = nextBlock.fetch_add (kBlock);
            if (first >= numFrames || cancelled.load())
                return;
            const std::size_t last = std::min (numFrames, first + kBlock);

            if (first > 0)
            {
                transform (first - 1);
                before = shortMag;
            }
            else
                std::fill (before.begin(), before.end(), 0.0f);

            for (std::size_t f = first; f < last; ++f)
            {
                transform (f);

                double rise = 0.0, sumLow = 0.0, sumMid = 0.0, sumHigh = 0.0;
                for (std::size_t k = 4; k < numBins; ++k)
                {
                    const double hz = static_cast<double> (k) * binHz;
                    const double now = std::sqrt (shortMag[k]), then = std::sqrt (before[k]);
                    rise += std::max (0.0, now - then);
                    const double e = static_cast<double> (shortMag[k]) * shortMag[k];
                    (hz < 250.0 ? sumLow : hz < 2500.0 ? sumMid : sumHigh) += e;
                }
                before = shortMag;
                flux[f] = static_cast<float> (rise);
                low[f] = static_cast<float> (std::sqrt (sumLow));
                mid[f] = static_cast<float> (std::sqrt (sumMid));
                high[f] = static_cast<float> (std::sqrt (sumHigh));
                level[f] = static_cast<float> (std::sqrt (sumLow + sumMid + sumHigh));

                for (std::size_t b = 0; b < kBands; ++b)
                {
                    const double from = edges[b] / binHz, to = edges[b + 1] / binHz;
                    const auto& mag = edges[b] < kSplitHz ? longMag : shortMag;
                    float peak = 0.0f;
                    if (to < static_cast<double> (numBins - 1))
                    {
                        // Narrower than a bin in the bass: interpolated at the centre; else the strongest bin.
                        const double c = 0.5 * (from + to);
                        const auto k = static_cast<std::size_t> (c);
                        const auto frac = static_cast<float> (c - static_cast<double> (k));
                        peak = mag[k] + frac * (mag[k + 1] - mag[k]);
                        for (auto i = static_cast<std::size_t> (std::ceil (from)); static_cast<double> (i) < to; ++i)
                            peak = std::max (peak, mag[i]);
                    }
                    const double tilt = kTiltDbPerOctave * (static_cast<double> (b) / kBandsPerOctave - 4.0);
                    bandDb[f * kBands + b] = static_cast<float> (20.0 * std::log10 (static_cast<double> (peak) + 1.0e-9) + tilt);
                }

                // Notes: spectral peaks only, so that a note does not leak on its neighbours.
                const auto lastPeak = std::min (numBins - 2, static_cast<std::size_t> (2100.0 / binHz));
                for (auto k = static_cast<std::size_t> (std::max (2.0, 50.0 / binHz)); k <= lastPeak; ++k)
                {
                    const float m = longMag[k];
                    if (m <= longMag[k - 1] || m < longMag[k + 1] || m < 1.0e-6f)
                        continue;
                    const double l = std::log (longMag[k - 1] + 1.0e-12), c = std::log (m + 1.0e-12), r = std::log (longMag[k + 1] + 1.0e-12);
                    const double curve = l - 2.0 * c + r;
                    const double offset = curve < -1.0e-9 ? std::clamp (0.5 * (l - r) / curve, -0.5, 0.5) : 0.0;
                    const double hz = (static_cast<double> (k) + offset) * binHz;
                    const auto step = static_cast<std::size_t> (tuning.pitchClassOf (tuning.nearestNote (hz)).value());
                    // Upper partials say less about the notes played.
                    const auto weight = static_cast<float> (hz < 700.0 ? 1.0 : 700.0 / hz);
                    chroma[f * n + step] += m * weight;
                    if (hz < middleC)
                        bassNotes[f * n + step] += m;
                }
            }

            const auto count = done.fetch_add (last - first) + (last - first);
            if (reports && progress && ! progress (static_cast<float> (count) / static_cast<float> (numFrames)))
                cancelled.store (true);
        }
    };

    {
        std::vector<std::thread> helpers;
        const unsigned threads = std::max (1u, std::thread::hardware_concurrency());
        for (unsigned i = 1; i < threads; ++i)
            helpers.emplace_back (work, false);
        work (true);
        for (auto& h : helpers)
            h.join();
    }
    // On a short recording the helpers may have done it all: the caller is still asked once.
    if (cancelled.load() || (progress && ! progress (1.0f)))
        return track;

    // -- Levels relative to the loudest moment -------------------------------
    const float loudest = highest (bandDb);
    for (auto& v : bandDb)
        v = std::clamp (1.0f + (v - loudest) / kRangeDb, 0.0f, 1.0f);
    release (bandDb, kBands, 0.16);
    soften (bandDb, kBands);

    // Notes: relative to the strongest of the moment (a soft chord is as readable
    // as a loud one), fading out with the sound.
    const float loudestLevel = std::max (1.0e-6f, highest (level));
    for (auto* notes : { &chroma, &bassNotes })
    {
        for (std::size_t f = 0; f < numFrames; ++f)
        {
            float* row = notes->data() + f * n;
            const float strongest = *std::max_element (row, row + n);
            const float presence = std::min (1.0f, 12.0f * level[f] / loudestLevel);
            for (std::size_t s = 0; s < n; ++s)
                row[s] = strongest > 0.0f ? presence * std::pow (row[s] / strongest, 0.7f) : 0.0f;
        }
        // Slower than the bands: chords should morph, not flicker.
        for (int pass = 0; pass < 4; ++pass)
            soften (*notes, n);
        release (*notes, n, 0.25);
        soften (*notes, n);
    }

    for (auto* v : { &level, &low, &mid, &high })
    {
        const float top = std::max (1.0e-6f, highest (*v));
        for (auto& x : *v)
            x = std::sqrt (x / top);
        release (*v, 1, 0.18);
        soften (*v, 1);
    }

    // -- Attacks: peaks of the flux above its surroundings ---------------------
    const float fluxTop = std::max (1.0e-6f, highest (flux));
    std::vector<float> pulse (numFrames);
    std::size_t lastAttack = 0;
    constexpr std::size_t kReach = 12; // 0.2 s
    // A recording cut short ends with a click that is not an attack.
    const auto lastFull = static_cast<std::size_t> (std::max (0.0, (static_cast<double> (input.size()) - kShortWindow / 2.0) / sampleRate * kRate));
    for (std::size_t f = 0; f < std::min (numFrames, lastFull); ++f)
    {
        const std::size_t from = f > kReach ? f - kReach : 0, to = std::min (numFrames - 1, f + kReach);
        double sum = 0.0;
        bool highestAround = true;
        for (std::size_t k = from; k <= to; ++k)
        {
            sum += flux[k];
            if ((k + 3 >= f && k <= f + 3) && (flux[k] > flux[f] || (flux[k] == flux[f] && k < f)))
                highestAround = false;
        }
        const double mean = sum / static_cast<double> (to - from + 1);
        if (highestAround && flux[f] > 1.5 * mean && flux[f] > 0.08f * fluxTop && (track.attacks.empty() || f - lastAttack >= 5))
        {
            const float strength = std::sqrt (flux[f] / fluxTop);
            track.attacks.push_back ({ static_cast<double> (f) / kRate, strength });
            pulse[f] = strength;
            lastAttack = f;
        }
    }
    release (pulse, 1, 0.12);

    track.moments.resize (numFrames);
    for (std::size_t f = 0; f < numFrames; ++f)
        track.moments[f] = { level[f], low[f], mid[f], high[f], pulse[f] };

    auto pack = [] (const std::vector<float>& from, std::vector<std::uint8_t>& to)
    {
        to.resize (from.size());
        std::transform (from.begin(), from.end(), to.begin(), toByte);
    };
    pack (bandDb, track.bandData);
    pack (chroma, track.chromaData);
    pack (bassNotes, track.bassData);
    track.frames = numFrames;
    track.seconds = static_cast<double> (input.size()) / sampleRate;
    return track;
}

FeatureTrack::Position FeatureTrack::locate (double time) const noexcept
{
    const double p = time * kRate;
    if (frames == 0 || ! (p >= 0.0) || p > static_cast<double> (frames - 1))
        return { 0, 0, 0.0f, false };
    const auto a = static_cast<std::size_t> (p);
    return { a, std::min (a + 1, frames - 1), static_cast<float> (p - static_cast<double> (a)), true };
}

Moment FeatureTrack::at (double time) const noexcept
{
    const auto p = locate (time);
    if (! p.valid)
        return {};
    const auto &a = moments[p.a], &b = moments[p.b];
    auto mix = [&] (float x, float y) { return x + p.mix * (y - x); };
    return { mix (a.level, b.level), mix (a.bass, b.bass), mix (a.mid, b.mid), mix (a.treble, b.treble), mix (a.onset, b.onset) };
}

float FeatureTrack::band (double time, float position) const noexcept
{
    const auto p = locate (time);
    if (! p.valid)
        return 0.0f;
    position = std::clamp (position, 0.0f, static_cast<float> (kBands - 1));
    const auto i = static_cast<std::size_t> (position);
    const auto j = std::min (i + 1, static_cast<std::size_t> (kBands - 1));
    const float frac = position - static_cast<float> (i);
    auto row = [&] (std::size_t f)
    {
        const auto* d = bandData.data() + f * kBands;
        return static_cast<float> (d[i]) + frac * (static_cast<float> (d[j]) - static_cast<float> (d[i]));
    };
    const float a = row (p.a), b = row (p.b);
    return (a + p.mix * (b - a)) / 255.0f;
}

void FeatureTrack::read (const std::vector<std::uint8_t>& data, std::size_t stride, double time, std::span<float> out) const noexcept
{
    const auto p = locate (time);
    if (! p.valid || out.size() < stride)
    {
        std::fill (out.begin(), out.end(), 0.0f);
        return;
    }
    const auto *a = data.data() + p.a * stride, *b = data.data() + p.b * stride;
    for (std::size_t i = 0; i < stride; ++i)
        out[i] = (static_cast<float> (a[i]) + p.mix * (static_cast<float> (b[i]) - static_cast<float> (a[i]))) / 255.0f;
}

void FeatureTrack::bands (double time, std::span<float> out) const noexcept { read (bandData, kBands, time, out); }
void FeatureTrack::chroma (double time, std::span<float> out) const noexcept { read (chromaData, static_cast<std::size_t> (divisions()), time, out); }
void FeatureTrack::bassChroma (double time, std::span<float> out) const noexcept { read (bassData, static_cast<std::size_t> (divisions()), time, out); }

} // namespace mbox::video
