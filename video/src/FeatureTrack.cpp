#include "mbox/video/FeatureTrack.h"

#include <mbox/analysis/Transcription.h> // fft, resample
#include <mbox/theory/Chord.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <functional>
#include <limits>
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

    /**
        Cuts the music where the notes heard after an instant differ most from
        those heard before it, then keeps the notes that stand out in each part:
        an arpeggio is one chord, passing notes disappear.
    */
    std::vector<HeldChord> findChords (const std::vector<float>& chroma, const std::vector<float>& bass, const theory::Tuning& tuning)
    {
        constexpr std::size_t kReach = 48;  // 0.8 s compared on each side
        constexpr std::size_t kAround = 36; // no two changes closer than this
        constexpr std::size_t kShortest = 15;
        constexpr double kChange = 0.16;    // 0 = same notes, 1 = none in common
        constexpr std::size_t kMostNotes = 5;
        constexpr float kStandsOut = 0.38f, kSilence = 0.1f;

        const auto n = static_cast<std::size_t> (tuning.divisions());
        const std::size_t frames = chroma.size() / n;
        auto row = [&] (std::size_t f) { return chroma.data() + f * n; };

        std::vector<double> novelty (frames), before (n), after (n);
        for (std::size_t f = 0; f < std::min (kReach, frames); ++f)
            for (std::size_t s = 0; s < n; ++s)
                after[s] += static_cast<double> (row (f)[s]);
        for (std::size_t f = 0; f < frames; ++f)
        {
            double both = 0.0, b = 0.0, a = 0.0;
            for (std::size_t s = 0; s < n; ++s)
            {
                both += before[s] * after[s];
                b += before[s] * before[s];
                a += after[s] * after[s];
            }
            if (b > 1.0e-3 && a > 1.0e-3)
                novelty[f] = 1.0 - both / std::sqrt (a * b);
            for (std::size_t s = 0; s < n; ++s) // moves on by one frame
            {
                const auto now = static_cast<double> (row (f)[s]);
                before[s] += now - (f >= kReach ? static_cast<double> (row (f - kReach)[s]) : 0.0);
                after[s] += (f + kReach < frames ? static_cast<double> (row (f + kReach)[s]) : 0.0) - now;
            }
        }

        std::vector<std::size_t> cuts { 0 };
        for (std::size_t f = 1; f + 1 < frames; ++f)
        {
            if (novelty[f] < kChange || f - cuts.back() < kAround)
                continue;
            const auto from = novelty.begin() + static_cast<std::ptrdiff_t> (f - std::min (f, kAround));
            const auto to = novelty.begin() + static_cast<std::ptrdiff_t> (std::min (frames, f + kAround + 1));
            if (std::max_element (from, to) == novelty.begin() + static_cast<std::ptrdiff_t> (f))
                cuts.push_back (f);
        }
        cuts.push_back (frames);

        std::vector<HeldChord> found;
        std::vector<float> sum (n), low (n);
        for (std::size_t c = 0; c + 1 < cuts.size(); ++c)
        {
            std::size_t first = cuts[c], last = cuts[c + 1];
            auto silent = [&] (std::size_t f) { return *std::max_element (row (f), row (f) + n) < kSilence; };
            while (first < last && silent (first))
                ++first;
            while (first < last && silent (last - 1))
                --last;
            if (last - first < kShortest)
                continue; // a remainder of sound: the previous chord stays

            std::fill (sum.begin(), sum.end(), 0.0f);
            std::fill (low.begin(), low.end(), 0.0f);
            for (std::size_t f = first; f < last; ++f)
                for (std::size_t s = 0; s < n; ++s)
                {
                    sum[s] += row (f)[s];
                    low[s] += bass[f * n + s];
                }
            // In a fine tuning, a note a little off its step spreads over the next one: counted together.
            const auto alone = sum;
            for (std::size_t i = 0; i < n; ++i)
                for (std::size_t j = 0; j < n; ++j)
                {
                    const double apart = std::abs (tuning.stepCents (static_cast<int> (i)) - tuning.stepCents (static_cast<int> (j)));
                    if (i == j || std::min (apart, tuning.periodCents() - apart) > 45.0)
                        continue;
                    if (alone[j] > alone[i] || (alone[j] == alone[i] && j < i))
                        sum[i] = -std::numeric_limits<float>::infinity();
                    else
                        sum[i] += alone[j];
                }
            auto sorted = sum;
            std::sort (sorted.begin(), sorted.end(), std::greater<>());
            float floor = kStandsOut * sorted.front();
            if (n > kMostNotes)
                floor = std::max (floor, sorted[kMostNotes]);

            HeldChord chord { static_cast<double> (first) / FeatureTrack::kRate, static_cast<double> (last) / FeatureTrack::kRate, {}, 0, {}, {} };
            auto set = theory::PitchClassSet::withDivisions (tuning.divisions());
            for (std::size_t s = 0; s < n; ++s)
                if (sum[s] > floor || sum[s] == sorted.front())
                {
                    chord.steps.push_back (static_cast<int> (s));
                    set.insert (theory::PitchClass (static_cast<int> (s), tuning.divisions()));
                }
            chord.root = *std::max_element (chord.steps.begin(), chord.steps.end(), [&] (int x, int y)
                                            { return low[static_cast<std::size_t> (x)] < low[static_cast<std::size_t> (y)]; });
            if (tuning.isEqual())
                if (const auto named = theory::identifyChords (set, theory::PitchClass (chord.root, tuning.divisions())); ! named.empty())
                    chord.root = named.front().root().value();

            // The same chord struck again goes on.
            if (! found.empty() && found.back().steps == chord.steps && chord.start - found.back().end < 0.5)
                found.back().end = chord.end;
            else
                found.push_back (std::move (chord));
        }
        return found;
    }

    /** Leads every note of a chord to the next chord, all its notes reached, with the least motion overall. */
    std::vector<VoiceMove> leadVoices (const std::vector<int>& from, const std::vector<int>& to, const theory::Tuning& tuning)
    {
        const double period = tuning.periodCents();
        auto motion = [&] (int a, int b)
        {
            const double up = tuning.stepCents (b) - tuning.stepCents (a);
            return up - period * std::round (up / period);
        };
        // Each note of the larger chord chooses one of the smaller: at most 5^5 ways.
        const bool parting = from.size() < to.size();
        const auto& many = parting ? to : from;
        const auto& few = parting ? from : to;
        std::vector<std::size_t> choice (many.size()), best;
        double least = std::numeric_limits<double>::infinity();
        for (;;)
        {
            double cost = 0.0;
            unsigned reached = 0;
            for (std::size_t i = 0; i < many.size(); ++i)
            {
                const double d = std::abs (motion (many[i], few[choice[i]]));
                cost += d + d * d / 1200.0; // two small steps rather than one leap
                reached |= 1u << choice[i];
            }
            if (reached == (1u << few.size()) - 1u && cost < least)
            {
                least = cost;
                best = choice;
            }
            std::size_t digit = 0;
            while (digit < choice.size() && ++choice[digit] == few.size())
                choice[digit++] = 0;
            if (digit == choice.size())
                break;
        }
        std::vector<VoiceMove> moves;
        for (std::size_t i = 0; i < many.size(); ++i)
        {
            const auto a = static_cast<int> (parting ? best[i] : i), b = static_cast<int> (parting ? i : best[i]);
            moves.push_back ({ a, b, static_cast<float> (motion (from[static_cast<std::size_t> (a)], to[static_cast<std::size_t> (b)])) });
        }
        return moves;
    }

    void linkChords (std::vector<HeldChord>& chords, const theory::Tuning& tuning)
    {
        for (std::size_t c = 0; c < chords.size(); ++c)
        {
            auto& chord = chords[c];
            if (c == 0) // piled up from the root
            {
                for (const int s : chord.steps)
                    chord.heights.push_back (static_cast<float> (tuning.stepCents (s) + (s < chord.root ? tuning.periodCents() : 0.0)));
                continue;
            }
            const auto& before = chords[c - 1];
            chord.moves = leadVoices (before.steps, chord.steps, tuning);
            chord.heights.resize (chord.steps.size());
            // Where voices meet, the one that moves least gives the height.
            std::vector<float> least (chord.steps.size(), std::numeric_limits<float>::infinity());
            for (const auto& m : chord.moves)
                if (const auto to = static_cast<std::size_t> (m.to); std::abs (m.cents) < least[to])
                {
                    least[to] = std::abs (m.cents);
                    chord.heights[to] = before.heights[static_cast<std::size_t> (m.from)] + m.cents;
                }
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
    }
    track.harmony = findChords (chroma, bassNotes, tuning);
    linkChords (track.harmony, tuning);
    for (auto* notes : { &chroma, &bassNotes })
    {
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
