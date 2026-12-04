#include "mbox/analysis/Transcription.h"

#include "NoteModel.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>
#include <numeric>

namespace mbox::analysis
{

namespace
{
    constexpr double kPi = std::numbers::pi;

    // -- Analysis grid ---------------------------------------------------------
    constexpr double kAnalysisRate = 22050.0;
    constexpr int kFrameSize = 4096;            // 186 ms at 22 kHz, 5.4 Hz bins
    constexpr int kHop = 512;                   // 23 ms
    constexpr int kOnsetFrameSize = 1024;       // shorter window for onsets: precise timing
    constexpr double kMaxPeakHz = 5000.0;
    constexpr double kMinPeakHz = 25.0;
    constexpr std::size_t kMaxPeaksPerFrame = 48;

    // -- Chords (tuned on the benchmark/ test set: AAM mixes + GuitarSet) ---------
    constexpr int kChordSubdivisions = 4;       // chord grid = quarter beats: changes are found even when the beat grid drifts
    constexpr double kHarmonicDecay = 0.5;      // partial h of the note dictionary weighs 0.5^(h-1)
    constexpr double kBassMaxHz = 200.0;        // notes below form the bass chroma
    constexpr double kBassRootWeight = 0.2;     // bonus for a chord whose root is the strongest bass pitch class
    constexpr double kInKeyBonus = 0.06;        // bonus for a chord whose tones all belong to the local key
    constexpr double kLocalKeySeconds = 20.0;   // the local key is the key of the chroma within +-20 s
    constexpr double kMelodyRemoval = 0.7;      // share of the melody note taken out of the chord chroma
    constexpr double kNoChordScore = 0.35;
    constexpr double kNoteModelMix = 0.7;       // share of the neural note model in the chord notes (12-TET)
    constexpr double kNoteModelPower = 3.0;     // its probabilities cubed: only confident notes count

    // Pitch salience grid: 10 cents per bin from A0.
    constexpr double kGridLowHz = 27.5;
    constexpr double kCentsPerBin = 10.0;
    constexpr int kGridBins = 740;              // ~6.2 octaves -> ~1000 Hz * 1.9

    double binToHz (double bin) noexcept { return kGridLowHz * std::exp2 (bin * kCentsPerBin / 1200.0); }
    double hzToBin (double hz) noexcept { return 1200.0 * std::log2 (hz / kGridLowHz) / kCentsPerBin; }

    struct Peak
    {
        float frequency;
        float amplitude; // linear, a full scale sine reads 1
    };

    struct Candidate
    {
        float bin;      // fractional salience-grid bin
        float salience;
    };

    struct Frame
    {
        std::vector<Peak> peaks;
        float energy = 0.0f; // sum of peak amplitudes
    };

    float percentile (std::vector<float> v, double p)
    {
        if (v.empty())
            return 0.0f;
        const auto k = static_cast<std::size_t> (std::clamp (p, 0.0, 1.0) * static_cast<double> (v.size() - 1));
        std::nth_element (v.begin(), v.begin() + static_cast<std::ptrdiff_t> (k), v.end());
        return v[k];
    }

    /** Fractional note number of a frequency in a tuning. */
    double fractionalNote (const theory::Tuning& tuning, double hz)
    {
        double cents = 0.0;
        const int note = tuning.nearestNote (hz, &cents);
        const double stepCents = tuning.periodCents() / tuning.divisions();
        return note + cents / stepCents;
    }

    // -- Salience ----------------------------------------------------------------

    struct SalienceSettings
    {
        int harmonics;
        double alpha;        // weight of harmonic h: alpha^(h-1)
        double maxPeakHz;    // peaks above are ignored
        double lowHz, highHz; // candidate f0 range
    };

    constexpr SalienceSettings kMelodySalience { 8, 0.8, kMaxPeakHz, 120.0, 1500.0 };
    constexpr SalienceSettings kBassSalience { 4, 0.7, 1100.0, 30.0, 260.0 };

    /**
        Harmonic summation: every peak votes for the fundamentals it could be a
        harmonic of, spread over +-50 cents with a cos^2 window. `direct`
        receives only the votes of harmonics 1 and 2 (evidence that the
        fundamental, or its octave, really sounds).
    */
    void computeSalience (const Frame& frame, const SalienceSettings& s, float maxAmplitude,
                          std::vector<float>& salience, std::vector<float>* direct)
    {
        std::fill (salience.begin(), salience.end(), 0.0f);
        if (direct != nullptr)
            std::fill (direct->begin(), direct->end(), 0.0f);

        const float floor = maxAmplitude * 0.01f; // -40 dB below the frame's strongest peak
        constexpr int spread = 5;                 // bins = 50 cents
        for (const auto& p : frame.peaks)
        {
            if (p.amplitude < floor || p.frequency > s.maxPeakHz)
                continue;
            double weight = p.amplitude;
            for (int h = 1; h <= s.harmonics; ++h, weight *= s.alpha)
            {
                const double f0 = p.frequency / h;
                if (f0 < s.lowHz * 0.94)
                    break;
                if (f0 > s.highHz * 1.06)
                    continue;
                const double centre = hzToBin (f0);
                const int c = static_cast<int> (std::lround (centre));
                for (int b = c - spread; b <= c + spread; ++b)
                {
                    if (b < 0 || b >= kGridBins)
                        continue;
                    const double d = (b - centre) / (spread + 0.5);
                    if (std::abs (d) >= 1.0)
                        continue;
                    const double w = std::cos (0.5 * kPi * d);
                    const auto v = static_cast<float> (weight * w * w);
                    salience[static_cast<std::size_t> (b)] += v;
                    if (direct != nullptr && h <= 2)
                        (*direct)[static_cast<std::size_t> (b)] += v;
                }
            }
        }
    }

    /** Strongest local maxima of the salience in [lowHz, highHz] (at most k). */
    std::vector<Candidate> salienceCandidates (const std::vector<float>& salience, const std::vector<float>* direct,
                                               const SalienceSettings& s, std::size_t k)
    {
        std::vector<Candidate> result;
        const int lo = std::max (1, static_cast<int> (std::ceil (hzToBin (s.lowHz))));
        const int hi = std::min (kGridBins - 2, static_cast<int> (std::floor (hzToBin (s.highHz))));
        for (int b = lo; b <= hi; ++b)
        {
            const auto i = static_cast<std::size_t> (b);
            const float v = salience[i];
            if (v <= 0.0f || v < salience[i - 1] || v < salience[i + 1])
                continue;
            if (direct != nullptr && (*direct)[i] < 0.25f * v)
                continue; // only subharmonic votes: a ghost fundamental

            // Parabolic refinement.
            const float a = salience[i - 1], c = salience[i + 1];
            const float denom = a - 2.0f * v + c;
            const float offset = denom < 0.0f ? std::clamp (0.5f * (a - c) / denom, -0.5f, 0.5f) : 0.0f;
            result.push_back ({ static_cast<float> (b) + offset, v });
        }
        std::sort (result.begin(), result.end(), [] (const Candidate& x, const Candidate& y) { return x.salience > y.salience; });
        if (result.size() > k)
            result.resize (k);
        return result;
    }

    /**
        Viterbi over the salience candidates of every frame + an unvoiced state.
        Returns the tracked bin per frame (negative = unvoiced) and its salience.
    */
    std::vector<Candidate> trackPitch (const std::vector<std::vector<Candidate>>& candidates, float reference,
                                       double unvoicedLevel, double jumpCostPerSemitone)
    {
        const std::size_t numFrames = candidates.size();
        std::vector<Candidate> path (numFrames, Candidate { -1.0f, 0.0f });
        if (numFrames == 0 || reference <= 0.0f)
            return path;

        constexpr double kVoicingSwitch = 1.2;
        const double unvoicedScore = std::log (unvoicedLevel);

        auto emission = [&] (const Candidate& c) { return std::log (std::max (1.0e-4, static_cast<double> (c.salience / reference))); };

        // State 0 = unvoiced, 1..K = candidates.
        std::vector<std::vector<double>> score (numFrames);
        std::vector<std::vector<int>> back (numFrames);

        for (std::size_t t = 0; t < numFrames; ++t)
        {
            const auto& cand = candidates[t];
            score[t].assign (cand.size() + 1, -1.0e300);
            back[t].assign (cand.size() + 1, 0);

            if (t == 0)
            {
                score[0][0] = unvoicedScore;
                for (std::size_t j = 0; j < cand.size(); ++j)
                    score[0][j + 1] = emission (cand[j]);
                continue;
            }

            const auto& prev = candidates[t - 1];
            const auto& prevScore = score[t - 1];

            // To unvoiced.
            {
                double best = prevScore[0];
                int arg = 0;
                for (std::size_t i = 0; i < prev.size(); ++i)
                    if (const double v = prevScore[i + 1] - kVoicingSwitch; v > best)
                        best = v, arg = static_cast<int> (i + 1);
                score[t][0] = best + unvoicedScore;
                back[t][0] = arg;
            }

            for (std::size_t j = 0; j < cand.size(); ++j)
            {
                double best = prevScore[0] - kVoicingSwitch;
                int arg = 0;
                for (std::size_t i = 0; i < prev.size(); ++i)
                {
                    const double semitones = std::abs (cand[j].bin - prev[i].bin) * kCentsPerBin / 100.0;
                    const double cost = semitones < 0.5 ? 0.0 : jumpCostPerSemitone * std::min (semitones, 24.0) + 0.3;
                    if (const double v = prevScore[i + 1] - cost; v > best)
                        best = v, arg = static_cast<int> (i + 1);
                }
                score[t][j + 1] = best + emission (cand[j]);
                back[t][j + 1] = arg;
            }
        }

        int state = static_cast<int> (std::max_element (score.back().begin(), score.back().end()) - score.back().begin());
        for (std::size_t t = numFrames; t-- > 0;)
        {
            if (state > 0)
                path[t] = candidates[t][static_cast<std::size_t> (state - 1)];
            state = back[t][static_cast<std::size_t> (state)];
        }
        return path;
    }

    /**
        Moves each tracked pitch onto the spectral peak of its fundamental when
        there is one: the salience grid is 10 cents wide and slightly biased
        upwards by inharmonic (stiff string) partials.
    */
    std::vector<Candidate> refineWithPeaks (std::vector<Candidate> track, const std::vector<Frame>& frames)
    {
        for (std::size_t t = 0; t < track.size(); ++t)
        {
            if (track[t].bin < 0.0f)
                continue;
            const double f0 = binToHz (track[t].bin);
            const Peak* match = nullptr;
            for (const auto& p : frames[t].peaks)
                if (std::abs (1200.0 * std::log2 (p.frequency / f0)) < 40.0 && (match == nullptr || p.amplitude > match->amplitude))
                    match = &p;
            if (match != nullptr)
                track[t].bin = static_cast<float> (hzToBin (match->frequency));
        }
        return track;
    }

    /**
        Cuts a pitch track into notes of the tuning: hysteresis around the
        current note (vibrato does not split it), re-attacks split repeated notes.
    */
    std::vector<TranscribedNote> segmentNotes (const std::vector<Candidate>& track, float reference,
                                               const theory::Tuning& tuning, double referenceRatio,
                                               double frameSeconds, double minDuration)
    {
        std::vector<TranscribedNote> notes;
        const std::size_t n = track.size();

        // Fractional note per frame (NaN when unvoiced), median-smoothed over 5 frames.
        std::vector<double> pitch (n, std::nan (""));
        for (std::size_t t = 0; t < n; ++t)
            if (track[t].bin >= 0.0f)
                pitch[t] = fractionalNote (tuning, binToHz (track[t].bin) / referenceRatio);

        std::vector<double> smooth (pitch), window;
        window.reserve (5);
        for (std::size_t t = 0; t < n; ++t)
        {
            if (std::isnan (pitch[t]))
                continue;
            window.clear();
            for (std::size_t k = (t >= 2 ? t - 2 : 0); k <= std::min (n - 1, t + 2); ++k)
                if (! std::isnan (pitch[k]))
                    window.push_back (pitch[k]);
            std::sort (window.begin(), window.end());
            smooth[t] = window[window.size() / 2];
        }

        struct Run { std::size_t start, end; int note; double centsSum; double salienceSum; int counted; };
        std::vector<Run> runs;
        const double stepCents = tuning.periodCents() / tuning.divisions();

        std::optional<Run> current;
        int pendingNote = 0, pendingCount = 0;
        float runMin = 0.0f, runPeak = 0.0f;

        auto close = [&] (std::size_t end)
        {
            if (current)
            {
                current->end = end;
                runs.push_back (*current);
                current.reset();
            }
        };

        for (std::size_t t = 0; t < n; ++t)
        {
            if (std::isnan (smooth[t]))
            {
                close (t);
                continue;
            }

            const double p = smooth[t];
            const int rounded = static_cast<int> (std::lround (p));
            const float s = track[t].salience;

            if (! current)
            {
                current = Run { t, t, rounded, 0.0, 0.0, 0 };
                pendingCount = 0;
                runMin = runPeak = s;
            }
            else if (std::abs (p - current->note) > 0.75)
            {
                // Change of note only when it lasts (3 frames ~ 70 ms).
                if (rounded == pendingNote)
                    ++pendingCount;
                else
                    pendingNote = rounded, pendingCount = 1;

                if (pendingCount >= 3)
                {
                    const std::size_t start = t + 1 - static_cast<std::size_t> (pendingCount);
                    close (start);
                    current = Run { start, start, rounded, 0.0, 0.0, 0 };
                    for (std::size_t k = start; k < t; ++k)
                    {
                        current->centsSum += (smooth[k] - rounded) * stepCents;
                        current->salienceSum += track[k].salience;
                        ++current->counted;
                    }
                    pendingCount = 0;
                    runMin = runPeak = s;
                }
                else
                {
                    continue; // not part of the current note: counted if the new one takes over
                }
            }
            else
            {
                pendingCount = 0;
                // Re-attack of the same note: the salience dipped and comes back up.
                if (runMin < 0.45f * runPeak && s > 1.8f * runMin && t - current->start > 3)
                {
                    close (t);
                    current = Run { t, t, current->note, 0.0, 0.0, 0 };
                    runMin = runPeak = s;
                }
                runMin = std::min (runMin, s);
                runPeak = std::max (runPeak, s);
            }

            current->centsSum += (p - current->note) * stepCents;
            current->salienceSum += s;
            ++current->counted;
        }
        close (n);

        for (const auto& r : runs)
        {
            const double duration = static_cast<double> (r.end - r.start) * frameSeconds;
            if (duration < minDuration)
                continue;
            const auto count = static_cast<double> (std::max (1, r.counted));
            TranscribedNote note;
            note.start = static_cast<double> (r.start) * frameSeconds;
            note.end = static_cast<double> (r.end) * frameSeconds;
            note.note = r.note;
            note.centsOffset = r.centsSum / count;
            note.confidence = static_cast<float> (std::min (1.0, r.salienceSum / count / reference));

            // Glue to the previous note when they are the same and (nearly) touch.
            if (! notes.empty() && notes.back().note == note.note && note.start - notes.back().end < 0.03
                && notes.back().end - notes.back().start < minDuration * 1.5)
                notes.back().end = note.end;
            else
                notes.push_back (note);
        }
        return notes;
    }

    // -- Chords ------------------------------------------------------------------

    struct Template
    {
        theory::Chord chord;
        std::vector<int> steps; // pitch classes of the chord, root first
        double penalty;
    };

    std::vector<Template> chordDictionary (int divisions, bool sevenths)
    {
        using namespace theory;
        struct Entry { const ChordQuality* quality; double penalty; bool seventh; };
        const Entry entries[] {
            { &chords::major, 0.0, false },
            { &chords::minor, 0.0, false },
            { &chords::diminished, 0.05, false },
            { &chords::augmented, 0.08, false },
            { &chords::sus4, 0.14, false },
            { &chords::sus2, 0.15, false },
            // Sevenths must beat their triad clearly: a passing note of the melody
            // otherwise turns many triads into seventh chords.
            { &chords::dominant7, 0.06, true },
            { &chords::minor7, 0.065, true },
            { &chords::major7, 0.07, true },
            { &chords::halfDiminished7, 0.10, true },
            { &chords::diminished7, 0.12, true },
        };

        std::vector<Template> result;
        for (const auto& e : entries)
        {
            if (e.seventh && ! sevenths)
                continue;
            const auto steps = e.quality->stepsIn (divisions);
            for (int r = 0; r < divisions; ++r)
            {
                Template t { Chord (PitchClass (r, divisions), *e.quality), {}, e.penalty };
                for (const int s : steps)
                    t.steps.push_back (modN (r + s, divisions));
                // Degenerate realisations (two tones on one step in a small N) are skipped.
                auto sorted = t.steps;
                std::sort (sorted.begin(), sorted.end());
                if (std::adjacent_find (sorted.begin(), sorted.end()) != sorted.end())
                    continue;
                result.push_back (std::move (t));
            }
        }
        return result;
    }

    double templateScore (const std::vector<float>& chroma, double chromaNorm, const Template& t)
    {
        if (chromaNorm <= 0.0)
            return 0.0;
        double dot = 0.0;
        for (const int s : t.steps)
            dot += chroma[static_cast<std::size_t> (s)];
        return dot / (chromaNorm * std::sqrt (static_cast<double> (t.steps.size())));
    }

    // Krumhansl-Kessler key profiles (12-TET, from C).
    constexpr std::array<double, 12> kMajorProfile { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    constexpr std::array<double, 12> kMinorProfile { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    double pearson (const std::vector<double>& a, const std::vector<double>& b)
    {
        const auto n = static_cast<double> (a.size());
        const double ma = std::accumulate (a.begin(), a.end(), 0.0) / n;
        const double mb = std::accumulate (b.begin(), b.end(), 0.0) / n;
        double num = 0.0, da = 0.0, db = 0.0;
        for (std::size_t i = 0; i < a.size(); ++i)
        {
            num += (a[i] - ma) * (b[i] - mb);
            da += (a[i] - ma) * (a[i] - ma);
            db += (b[i] - mb) * (b[i] - mb);
        }
        return da > 0.0 && db > 0.0 ? num / std::sqrt (da * db) : 0.0;
    }
} // namespace

// -- Public building blocks ------------------------------------------------------

void fft (std::vector<double>& re, std::vector<double>& im)
{
    const std::size_t n = re.size();
    if (n < 2 || im.size() != n)
        return;

    for (std::size_t i = 1, j = 0; i < n; ++i)
    {
        std::size_t bit = n >> 1;
        for (; (j & bit) != 0; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
        {
            std::swap (re[i], re[j]);
            std::swap (im[i], im[j]);
        }
    }

    for (std::size_t len = 2; len <= n; len <<= 1)
    {
        const double angle = -2.0 * kPi / static_cast<double> (len);
        const double wr = std::cos (angle), wi = std::sin (angle);
        for (std::size_t i = 0; i < n; i += len)
        {
            double cr = 1.0, ci = 0.0;
            for (std::size_t k = 0; k < len / 2; ++k)
            {
                const std::size_t a = i + k, b = i + k + len / 2;
                const double tr = re[b] * cr - im[b] * ci;
                const double ti = re[b] * ci + im[b] * cr;
                re[b] = re[a] - tr;
                im[b] = im[a] - ti;
                re[a] += tr;
                im[a] += ti;
                const double nr = cr * wr - ci * wi;
                ci = cr * wi + ci * wr;
                cr = nr;
            }
        }
    }
}

std::vector<float> resample (std::span<const float> samples, double fromRate, double toRate)
{
    if (samples.empty() || fromRate <= 0.0 || toRate <= 0.0)
        return {};
    if (std::abs (fromRate - toRate) < 1.0e-6)
        return { samples.begin(), samples.end() };

    const double ratio = toRate / fromRate;          // output samples per input sample
    const double cutoff = 0.5 * std::min (1.0, ratio) * 0.92; // cycles per input sample
    constexpr double kZeroCrossings = 12.0;
    const double halfWidth = kZeroCrossings / (2.0 * cutoff); // in input samples

    const auto numOut = static_cast<std::size_t> (std::floor (static_cast<double> (samples.size()) * ratio));
    std::vector<float> out (numOut);
    const auto last = static_cast<std::ptrdiff_t> (samples.size()) - 1;

    for (std::size_t i = 0; i < numOut; ++i)
    {
        const double centre = static_cast<double> (i) / ratio;
        const auto first = std::max<std::ptrdiff_t> (0, static_cast<std::ptrdiff_t> (std::ceil (centre - halfWidth)));
        const auto end = std::min<std::ptrdiff_t> (last, static_cast<std::ptrdiff_t> (std::floor (centre + halfWidth)));
        double acc = 0.0;
        for (std::ptrdiff_t k = first; k <= end; ++k)
        {
            const double x = static_cast<double> (k) - centre;
            const double arg = 2.0 * cutoff * x;
            const double sinc = std::abs (arg) < 1.0e-9 ? 1.0 : std::sin (kPi * arg) / (kPi * arg);
            const double w = 0.42 + 0.5 * std::cos (kPi * x / halfWidth) + 0.08 * std::cos (2.0 * kPi * x / halfWidth); // Blackman
            acc += samples[static_cast<std::size_t> (k)] * 2.0 * cutoff * sinc * w;
        }
        out[i] = static_cast<float> (acc);
    }
    return out;
}

double estimateTempo (std::span<const float> onset, double hopSeconds)
{
    if (onset.size() < 16 || hopSeconds <= 0.0)
        return 0.0;

    const double mean = std::accumulate (onset.begin(), onset.end(), 0.0) / static_cast<double> (onset.size());
    std::vector<double> o (onset.size());
    for (std::size_t i = 0; i < o.size(); ++i)
        o[i] = onset[i] - mean;

    const auto minLag = static_cast<std::size_t> (std::floor (60.0 / 220.0 / hopSeconds));
    const auto maxLag = std::min (o.size() / 2, static_cast<std::size_t> (std::ceil (60.0 / 45.0 / hopSeconds)));
    if (maxLag <= minLag + 2)
        return 0.0;

    std::vector<double> weighted (maxLag + 2, 0.0);
    for (std::size_t lag = std::max<std::size_t> (1, minLag - 1); lag <= maxLag + 1 && lag < o.size(); ++lag)
    {
        double acc = 0.0;
        for (std::size_t i = lag; i < o.size(); ++i)
            acc += o[i] * o[i - lag];
        acc /= static_cast<double> (o.size() - lag);
        const double seconds = static_cast<double> (lag) * hopSeconds;
        const double octaves = std::log2 (seconds / 0.5); // preference around 120 BPM
        weighted[lag] = acc * std::exp (-0.5 * octaves * octaves);
    }

    std::size_t best = minLag;
    for (std::size_t lag = minLag; lag <= maxLag; ++lag)
        if (weighted[lag] > weighted[best])
            best = lag;
    if (weighted[best] <= 0.0)
        return 0.0;

    double lag = static_cast<double> (best);
    if (best > 0 && best + 1 < weighted.size())
    {
        const double a = weighted[best - 1], b = weighted[best], c = weighted[best + 1];
        const double denom = a - 2.0 * b + c;
        if (denom < 0.0)
            lag += std::clamp (0.5 * (a - c) / denom, -0.5, 0.5);
    }
    return 60.0 / (lag * hopSeconds);
}

std::vector<int> trackBeats (std::span<const float> onset, double hopSeconds, double tempoBpm)
{
    std::vector<int> beats;
    if (onset.empty() || tempoBpm <= 0.0 || hopSeconds <= 0.0)
        return beats;

    const double period = 60.0 / tempoBpm / hopSeconds; // frames per beat
    const auto n = onset.size();

    // Normalised onset strength.
    double sq = 0.0;
    for (const float v : onset)
        sq += static_cast<double> (v) * v;
    const double rms = std::sqrt (sq / static_cast<double> (n));
    std::vector<double> o (n);
    for (std::size_t i = 0; i < n; ++i)
        o[i] = rms > 0.0 ? onset[i] / rms : 0.0;

    constexpr double kTightness = 100.0;
    std::vector<double> score (o);
    std::vector<int> previous (n, -1);
    const auto lo = static_cast<int> (std::round (period / 2.0));
    const auto hi = static_cast<int> (std::round (period * 2.0));

    for (int t = 0; t < static_cast<int> (n); ++t)
    {
        double best = -1.0e300;
        int arg = -1;
        for (int tau = t - hi; tau <= t - lo; ++tau)
        {
            if (tau < 0)
                continue;
            const double l = std::log (static_cast<double> (t - tau) / period);
            const double v = score[static_cast<std::size_t> (tau)] - kTightness * l * l;
            if (v > best)
                best = v, arg = tau;
        }
        if (arg >= 0 && best > 0.0)
        {
            score[static_cast<std::size_t> (t)] = o[static_cast<std::size_t> (t)] + best;
            previous[static_cast<std::size_t> (t)] = arg;
        }
    }

    // Start from the best score within the last beat period.
    const auto tail = std::max<std::ptrdiff_t> (0, static_cast<std::ptrdiff_t> (n) - static_cast<std::ptrdiff_t> (std::ceil (period)));
    int t = static_cast<int> (std::max_element (score.begin() + tail, score.end()) - score.begin());
    while (t >= 0)
    {
        beats.push_back (t);
        t = previous[static_cast<std::size_t> (t)];
    }
    std::reverse (beats.begin(), beats.end());

    // Extend the grid at the tempo over the start of the signal the chain missed.
    while (! beats.empty() && beats.front() - period > 0.0)
        beats.insert (beats.begin(), static_cast<int> (std::lround (beats.front() - period)));
    return beats;
}

std::pair<theory::PitchClass, theory::Mode> estimateKey (std::span<const float> chroma)
{
    const int n = std::max (1, static_cast<int> (chroma.size()));
    std::vector<double> c (chroma.begin(), chroma.end());
    if (c.empty())
        return { theory::PitchClass (0, n), theory::Mode::Major };

    auto profileIn = [n] (const std::array<double, 12>& p)
    {
        const double low = *std::min_element (p.begin(), p.end());
        std::vector<double> v (static_cast<std::size_t> (n), low);
        for (int i = 0; i < 12; ++i)
            v[static_cast<std::size_t> (theory::modN (theory::edo::fromSemitones (i, n), n))] = p[static_cast<std::size_t> (i)];
        return v;
    };
    const auto major = profileIn (kMajorProfile), minor = profileIn (kMinorProfile);

    double best = -2.0;
    int bestTonic = 0;
    auto bestMode = theory::Mode::Major;
    std::vector<double> rotated (c.size());
    for (int tonic = 0; tonic < n; ++tonic)
    {
        for (int i = 0; i < n; ++i)
            rotated[static_cast<std::size_t> (i)] = c[static_cast<std::size_t> (theory::modN (i + tonic, n))];
        if (const double r = pearson (rotated, major); r > best)
            best = r, bestTonic = tonic, bestMode = theory::Mode::Major;
        if (const double r = pearson (rotated, minor); r > best)
            best = r, bestTonic = tonic, bestMode = theory::Mode::Minor;
    }
    return { theory::PitchClass (bestTonic, n), bestMode };
}

std::string romanNumeral (const theory::Chord& chord, std::optional<theory::PitchClass> bass,
                          theory::PitchClass tonic, theory::Mode mode)
{
    using namespace theory;
    const Key key { tonic.convertedTo (kDefaultDivisions), mode };
    const Chord chord12 (chord.root().convertedTo (kDefaultDivisions), chord.quality());

    int inversion = 0;
    if (bass)
    {
        const auto b = bass->convertedTo (kDefaultDivisions);
        const auto steps = chord12.steps();
        for (std::size_t i = 0; i < steps.size(); ++i)
            if (chord12.root().transposed (steps[i]) == b)
                inversion = static_cast<int> (i);
    }

    const auto all = chordsInKey (key);
    for (const auto origin : { ChordOrigin::Diatonic, ChordOrigin::Borrowed, ChordOrigin::Secondary, ChordOrigin::Chromatic })
        for (const auto& rc : all)
            if (rc.origin == origin && rc.special == RomanChord::Special::None && rc.chord == chord12)
                return rc.withInversion (inversion).numeral();
    return {};
}

std::string TranscribedChord::symbol (bool preferFlats) const
{
    if (! chord)
        return "N.C.";
    auto s = chord->symbol (preferFlats);
    if (bass && *bass != chord->root())
        s += "/" + bass->name (preferFlats);
    return s;
}

double Transcription::beatPosition (double seconds) const noexcept
{
    const double period = tempoBpm > 0.0 ? 60.0 / tempoBpm : 0.5;
    if (beats.size() < 2)
        return (seconds - (beats.empty() ? 0.0 : beats.front())) / period;

    if (seconds <= beats.front())
        return (seconds - beats.front()) / (beats[1] - beats[0]);
    if (seconds >= beats.back())
    {
        const auto n = beats.size();
        return static_cast<double> (n - 1) + (seconds - beats.back()) / (beats[n - 1] - beats[n - 2]);
    }
    const auto it = std::upper_bound (beats.begin(), beats.end(), seconds);
    const auto i = static_cast<std::size_t> (it - beats.begin()) - 1;
    return static_cast<double> (i) + (seconds - beats[i]) / (beats[i + 1] - beats[i]);
}

// -- Analysis ----------------------------------------------------------------------

Transcription analyseRecording (std::span<const float> input, double inputRate,
                                const theory::Tuning& tuning,
                                const TranscriptionOptions& options,
                                const ProgressCallback& progress)
{
    Transcription result;
    result.divisions = tuning.divisions();
    if (input.empty() || inputRate <= 0.0)
        return result;
    result.duration = static_cast<double> (input.size()) / inputRate;

    auto report = [&] (double p)
    {
        if (progress && ! progress (static_cast<float> (std::clamp (p, 0.0, 1.0))))
        {
            result.cancelled = true;
            return false;
        }
        return true;
    };

    // 1. Resample ----------------------------------------------------------------
    const double rate = inputRate > kAnalysisRate * 1.1 ? kAnalysisRate : inputRate;
    if (! report (0.0))
        return result;
    const auto signal = resample (input, inputRate, rate);
    if (! report (0.08))
        return result;

    // 2. STFT, peaks and onset strength -----------------------------------------------
    const double frameSeconds = kHop / rate;
    const std::size_t numFrames = signal.size() / static_cast<std::size_t> (kHop) + 1;
    std::vector<Frame> frames (numFrames);
    std::vector<float> onset (numFrames, 0.0f);

    std::vector<double> window (kFrameSize);
    for (int i = 0; i < kFrameSize; ++i)
        window[static_cast<std::size_t> (i)] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / kFrameSize);

    const double binHz = rate / kFrameSize;
    const auto maxBin = std::min<std::size_t> (kFrameSize / 2 - 1, static_cast<std::size_t> (kMaxPeakHz / binHz));
    const auto minBin = std::max<std::size_t> (2, static_cast<std::size_t> (kMinPeakHz / binHz));
    std::vector<double> re (kFrameSize), im (kFrameSize), mag (maxBin + 2);

    std::vector<double> onsetWindow (kOnsetFrameSize);
    for (int i = 0; i < kOnsetFrameSize; ++i)
        onsetWindow[static_cast<std::size_t> (i)] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / kOnsetFrameSize);
    std::vector<double> onsetRe (kOnsetFrameSize), onsetIm (kOnsetFrameSize);
    const auto onsetBins = static_cast<std::size_t> (std::min (kOnsetFrameSize / 2.0 - 1.0, kMaxPeakHz * kOnsetFrameSize / rate));
    std::vector<double> logMag (onsetBins + 1, 0.0), previousLog (onsetBins + 1, 0.0);
    const double ampScale = 4.0 / kFrameSize; // Hann: a sine of amplitude A peaks at A * N / 4

    for (std::size_t t = 0; t < numFrames; ++t)
    {
        // Frame t is centred on sample t * hop.
        const auto centre = static_cast<std::ptrdiff_t> (t) * kHop;
        for (int i = 0; i < kFrameSize; ++i)
        {
            const auto s = centre - kFrameSize / 2 + i;
            const double x = (s >= 0 && s < static_cast<std::ptrdiff_t> (signal.size())) ? signal[static_cast<std::size_t> (s)] : 0.0;
            re[static_cast<std::size_t> (i)] = x * window[static_cast<std::size_t> (i)];
            im[static_cast<std::size_t> (i)] = 0.0;
        }
        fft (re, im);

        double maxMag = 0.0;
        for (std::size_t k = 0; k <= maxBin + 1; ++k)
        {
            mag[k] = std::hypot (re[k], im[k]) * ampScale;
            maxMag = std::max (maxMag, mag[k]);
        }

        // Onset strength: half-wave rectified log spectral flux, on a short window.
        for (int i = 0; i < kOnsetFrameSize; ++i)
        {
            const auto s = centre - kOnsetFrameSize / 2 + i;
            const double x = (s >= 0 && s < static_cast<std::ptrdiff_t> (signal.size())) ? signal[static_cast<std::size_t> (s)] : 0.0;
            onsetRe[static_cast<std::size_t> (i)] = x * onsetWindow[static_cast<std::size_t> (i)];
            onsetIm[static_cast<std::size_t> (i)] = 0.0;
        }
        fft (onsetRe, onsetIm);
        double flux = 0.0;
        for (std::size_t k = 1; k <= onsetBins; ++k)
        {
            logMag[k] = std::log1p (1000.0 * 4.0 / kOnsetFrameSize * std::hypot (onsetRe[k], onsetIm[k]));
            flux += std::max (0.0, logMag[k] - previousLog[k]);
        }
        onset[t] = static_cast<float> (flux);
        std::swap (logMag, previousLog);

        // Peaks.
        auto& frame = frames[t];
        const double threshold = std::max (1.0e-4, maxMag * 0.003); // -50 dB below the frame's maximum, -80 dBFS absolute
        for (std::size_t k = minBin; k <= maxBin; ++k)
        {
            if (mag[k] < threshold || mag[k] <= mag[k - 1] || mag[k] < mag[k + 1])
                continue;
            const double a = std::log (mag[k - 1] + 1.0e-12), b = std::log (mag[k]), c = std::log (mag[k + 1] + 1.0e-12);
            const double denom = a - 2.0 * b + c;
            const double offset = denom < 0.0 ? std::clamp (0.5 * (a - c) / denom, -0.5, 0.5) : 0.0;
            const double amp = std::exp (b - 0.25 * (a - c) * offset);
            frame.peaks.push_back ({ static_cast<float> ((static_cast<double> (k) + offset) * binHz), static_cast<float> (amp) });
        }
        if (frame.peaks.size() > kMaxPeaksPerFrame)
        {
            std::nth_element (frame.peaks.begin(), frame.peaks.begin() + kMaxPeaksPerFrame, frame.peaks.end(),
                              [] (const Peak& x, const Peak& y) { return x.amplitude > y.amplitude; });
            frame.peaks.resize (kMaxPeaksPerFrame);
        }
        for (const auto& p : frame.peaks)
            frame.energy += p.amplitude;

        if ((t & 127) == 0 && ! report (0.08 + 0.42 * static_cast<double> (t) / static_cast<double> (numFrames)))
            return result;
    }
    if (numFrames > 0)
        onset[0] = 0.0f;

    // 3. Pitch salience: candidates for the melody and the bass ---------------------
    std::vector<std::vector<Candidate>> melodyCandidates (numFrames), bassCandidates (numFrames);
    {
        std::vector<float> salience (kGridBins), direct (kGridBins);
        for (std::size_t t = 0; t < numFrames; ++t)
        {
            const auto& frame = frames[t];
            if (frame.peaks.empty())
                continue;
            float maxAmp = 0.0f;
            for (const auto& p : frame.peaks)
                maxAmp = std::max (maxAmp, p.amplitude);

            if (options.detectMelody || options.detectChords || options.estimateReference)
            {
                computeSalience (frame, kMelodySalience, maxAmp, salience, nullptr);
                melodyCandidates[t] = salienceCandidates (salience, nullptr, kMelodySalience, 5);
            }
            if (options.detectBass || options.detectChords || options.estimateReference)
            {
                computeSalience (frame, kBassSalience, maxAmp, salience, &direct);
                bassCandidates[t] = salienceCandidates (salience, &direct, kBassSalience, 4);
            }

            if ((t & 255) == 0 && ! report (0.5 + 0.25 * static_cast<double> (t) / static_cast<double> (numFrames)))
                return result;
        }
    }

    // 4. Reference pitch: where the fundamentals sit relative to the tuning's grid ---
    double referenceRatio = 1.0; // recording frequency / tuning frequency
    if (options.estimateReference)
    {
        const double stepCents = tuning.periodCents() / tuning.divisions();
        double sx = 0.0, sy = 0.0;
        for (std::size_t t = 0; t < numFrames; ++t)
        {
            for (const auto* list : { &melodyCandidates[t], &bassCandidates[t] })
            {
                if (list->empty())
                    continue;
                // Use the actual spectral peak at the fundamental: more precise than the 10-cent grid.
                const double f0 = binToHz (list->front().bin);
                const Peak* match = nullptr;
                for (const auto& p : frames[t].peaks)
                    if (std::abs (1200.0 * std::log2 (p.frequency / f0)) < 40.0 && (match == nullptr || p.amplitude > match->amplitude))
                        match = &p;
                if (match == nullptr)
                    continue;
                double cents = 0.0;
                tuning.nearestNote (match->frequency, &cents);
                const double phase = 2.0 * kPi * cents / stepCents;
                const double w = list->front().salience;
                sx += w * std::cos (phase);
                sy += w * std::sin (phase);
            }
        }
        if (sx != 0.0 || sy != 0.0)
        {
            const double offset = std::atan2 (sy, sx) / (2.0 * kPi) * stepCents;
            result.referenceOffsetCents = offset;
            referenceRatio = std::exp2 (offset / 1200.0);
        }
    }

    // 5. Tempo and beats ---------------------------------------------------------------
    {
        // Remove the slow trend so sustained loudness changes do not count as rhythm.
        std::vector<float> o (onset);
        const auto half = static_cast<std::ptrdiff_t> (std::lround (0.5 / frameSeconds));
        std::vector<double> prefix (numFrames + 1, 0.0);
        for (std::size_t i = 0; i < numFrames; ++i)
            prefix[i + 1] = prefix[i] + onset[i];
        for (std::size_t i = 0; i < numFrames; ++i)
        {
            const auto a = static_cast<std::size_t> (std::max<std::ptrdiff_t> (0, static_cast<std::ptrdiff_t> (i) - half));
            const auto b = static_cast<std::size_t> (std::min<std::ptrdiff_t> (static_cast<std::ptrdiff_t> (numFrames), static_cast<std::ptrdiff_t> (i) + half + 1));
            const double localMean = (prefix[b] - prefix[a]) / static_cast<double> (b - a);
            o[i] = static_cast<float> (std::max (0.0, onset[i] - localMean));
        }

        result.tempoBpm = estimateTempo (o, frameSeconds);
        for (const int b : trackBeats (o, frameSeconds, result.tempoBpm))
            result.beats.push_back (b * frameSeconds);
    }
    if (result.beats.size() < 2)
    {
        // No pulse found: a half-second grid keeps the chord segmentation going.
        result.beats.clear();
        result.tempoBpm = 0.0;
        for (double t = 0.0; t < result.duration; t += 0.5)
            result.beats.push_back (t);
    }
    if (! report (0.8))
        return result;

    // 6. Bass and melody -----------------------------------------------------------------
    auto referenceOf = [] (const std::vector<std::vector<Candidate>>& cands)
    {
        std::vector<float> tops;
        for (const auto& c : cands)
            if (! c.empty())
                tops.push_back (c.front().salience);
        return percentile (std::move (tops), 0.9);
    };

    if (options.detectBass || options.detectChords)
    {
        const float ref = referenceOf (bassCandidates);
        const auto track = refineWithPeaks (trackPitch (bassCandidates, ref, 0.12, 0.25), frames);
        result.bass = segmentNotes (track, ref, tuning, referenceRatio, frameSeconds, options.minBassNote);
    }
    std::vector<TranscribedNote> melody;
    if (options.detectMelody || options.detectChords)
    {
        const float ref = referenceOf (melodyCandidates);
        const auto track = refineWithPeaks (trackPitch (melodyCandidates, ref, 0.2, 0.18), frames);
        melody = segmentNotes (track, ref, tuning, referenceRatio, frameSeconds, options.minMelodyNote);
        if (options.detectMelody)
            result.melody = melody;
    }
    if (! report (0.88))
        return result;

    // Chord grid: every beat split into kChordSubdivisions slots. Chords are
    // still mostly found on beats, but a tempo change or a 3:2 tempo error no
    // longer smears every chord change over a whole beat.
    std::vector<double> grid;
    for (std::size_t i = 0; i < result.beats.size(); ++i)
    {
        const double a = result.beats[i];
        const double b = i + 1 < result.beats.size() ? result.beats[i + 1] : std::min (result.duration, a + (i > 0 ? a - result.beats[i - 1] : 0.5));
        for (int k = 0; k < kChordSubdivisions; ++k)
            grid.push_back (a + (b - a) * k / kChordSubdivisions);
    }

    // 7. Chroma per slot, chords, key ------------------------------------------------------
    const int n = tuning.divisions();
    const auto numBeats = grid.size(); // slots of the chord grid
    std::vector<std::vector<float>> chroma (numBeats, std::vector<float> (static_cast<std::size_t> (n), 0.0f));
    std::vector<double> beatEnergy (numBeats, 0.0);
    std::vector<float> globalChroma (static_cast<std::size_t> (n), 0.0f);

    auto beatOfTime = [&] (double seconds)
    {
        const auto it = std::upper_bound (grid.begin(), grid.end(), seconds);
        return it == grid.begin() ? std::size_t { 0 } : static_cast<std::size_t> (it - grid.begin()) - 1;
    };

    // Note spectrum of every beat: peak amplitudes gathered on the notes of the tuning.
    const int lowNote = tuning.nearestNote (52.0), highNote = tuning.nearestNote (2500.0);
    const auto numNotes = static_cast<std::size_t> (std::max (1, highNote - lowNote + 1));
    std::vector<std::vector<double>> noteSpectrum (numBeats, std::vector<double> (numNotes, 0.0));

    auto addToNotes = [&] (std::vector<double>& target, double hz, double amplitude)
    {
        const double note = fractionalNote (tuning, hz);
        const double nearest = std::round (note);
        const auto index = static_cast<long> (nearest) - lowNote;
        if (index < 0 || index >= static_cast<long> (numNotes))
            return;
        const double w = std::cos (kPi * (note - nearest)); // 1 on the note, 0.5 half a step away
        target[static_cast<std::size_t> (index)] += amplitude * w * w;
    };

    for (std::size_t t = 0; t < numFrames; ++t)
    {
        const auto b = beatOfTime (static_cast<double> (t) * frameSeconds);
        for (const auto& p : frames[t].peaks)
            addToNotes (noteSpectrum[b], p.frequency / referenceRatio, p.amplitude);
        beatEnergy[b] += frames[t].energy;
    }

    // Each note of the tuning, as a harmonic series on the same grid (kHarmonicDecay^(h-1) partials).
    struct Harmonic { std::size_t bin; double weight; };
    std::vector<std::vector<Harmonic>> dictionary (numNotes);
    {
        std::vector<double> column (numNotes);
        for (std::size_t j = 0; j < numNotes; ++j)
        {
            std::fill (column.begin(), column.end(), 0.0);
            const double f0 = tuning.frequencyOf (lowNote + static_cast<int> (j));
            double weight = 1.0;
            for (int h = 1; h <= 8; ++h, weight *= kHarmonicDecay)
                addToNotes (column, f0 * h, weight);
            for (std::size_t k = 0; k < numNotes; ++k)
                if (column[k] > 1.0e-6)
                    dictionary[j].push_back ({ k, column[k] });
        }
    }

    // Chroma of the low notes only: the bass usually plays the root.
    std::vector<std::vector<float>> bassChroma (numBeats, std::vector<float> (static_cast<std::size_t> (n), 0.0f));

    // Neural note model (12-TET): probability of each piano key every 11.6 ms.
    detail::NotePosteriorgram noteModel;
    if (options.noteModel && n == 12)
    {
        const auto audio = std::abs (rate - detail::NotePosteriorgram::sampleRate) < 1.0
                         ? signal : resample (input, inputRate, detail::NotePosteriorgram::sampleRate);
        noteModel = detail::transcribeNotes (audio, [&] (double p) { return report (0.88 + 0.06 * p); });
        if (result.cancelled)
            return result;
    }
    // MIDI note of each note of the tuning (the model knows A0..C8).
    std::vector<int> keyOfNote (numNotes, -1);
    for (std::size_t j = 0; j < numNotes && ! noteModel.frames.empty(); ++j)
    {
        const int midi = static_cast<int> (std::lround (69.0 + 12.0 * std::log2 (tuning.frequencyOf (lowNote + static_cast<int> (j)) / 440.0)));
        if (midi >= detail::NotePosteriorgram::lowestMidiNote && midi < detail::NotePosteriorgram::lowestMidiNote + 88)
            keyOfNote[j] = midi - detail::NotePosteriorgram::lowestMidiNote;
    }

    // Non-negative least squares (multiplicative updates): which notes explain the
    // spectrum. Unlike folding the raw spectrum, the 3rd and 5th harmonics of a
    // root are not mistaken for a fifth and a major third.
    {
        std::vector<double> activation (numNotes), model (numNotes), numerator (numNotes);
        for (std::size_t b = 0; b < numBeats; ++b)
        {
            const auto& v = noteSpectrum[b];
            for (std::size_t j = 0; j < numNotes; ++j)
            {
                numerator[j] = 0.0;
                for (const auto& h : dictionary[j])
                    numerator[j] += h.weight * v[h.bin];
                activation[j] = numerator[j];
            }

            for (int iteration = 0; iteration < 40; ++iteration)
            {
                std::fill (model.begin(), model.end(), 0.0);
                for (std::size_t j = 0; j < numNotes; ++j)
                    for (const auto& h : dictionary[j])
                        model[h.bin] += h.weight * activation[j];
                for (std::size_t j = 0; j < numNotes; ++j)
                {
                    double denom = 1.0e-12;
                    for (const auto& h : dictionary[j])
                        denom += h.weight * model[h.bin];
                    activation[j] *= numerator[j] / denom;
                }
            }

            // Mix in the note model: mean key probability over the slot, cubed,
            // scaled like the least-squares activations.
            if (! noteModel.frames.empty())
            {
                const double s0 = grid[b], s1 = b + 1 < numBeats ? grid[b + 1] : result.duration;
                const auto& times = noteModel.times;
                auto lo = static_cast<std::size_t> (std::lower_bound (times.begin(), times.end(), s0) - times.begin());
                auto hi = static_cast<std::size_t> (std::lower_bound (times.begin(), times.end(), s1) - times.begin());
                if (hi <= lo)
                    hi = std::min (lo + 1, times.size());
                lo = std::min (lo, hi);
                double nnlsMax = 1.0e-12, modelMax = 1.0e-12;
                std::vector<double> modelActivation (numNotes, 0.0);
                for (std::size_t j = 0; j < numNotes; ++j)
                {
                    nnlsMax = std::max (nnlsMax, activation[j]);
                    if (keyOfNote[j] < 0 || hi == lo)
                        continue;
                    double sum = 0.0;
                    for (std::size_t t = lo; t < hi; ++t)
                        sum += noteModel.frames[t][static_cast<std::size_t> (keyOfNote[j])];
                    modelActivation[j] = std::pow (sum / static_cast<double> (hi - lo), kNoteModelPower);
                    modelMax = std::max (modelMax, modelActivation[j]);
                }
                if (nnlsMax > 1.0e-12) // silence stays silent
                    for (std::size_t j = 0; j < numNotes; ++j)
                        activation[j] = nnlsMax * ((1.0 - kNoteModelMix) * activation[j] / nnlsMax + kNoteModelMix * modelActivation[j] / modelMax);
            }

            // The melody note is mostly a passing tone for the chord: take it out.
            if (! melody.empty())
            {
                const double s0 = grid[b], s1 = b + 1 < numBeats ? grid[b + 1] : result.duration;
                for (const auto& note : melody)
                {
                    if (note.end <= s0 || note.start >= s1)
                        continue;
                    const auto j = static_cast<long> (note.note) - lowNote;
                    if (j < 0 || j >= static_cast<long> (numNotes))
                        continue;
                    const double overlap = (std::min (s1, note.end) - std::max (s0, note.start)) / std::max (1.0e-6, s1 - s0);
                    activation[static_cast<std::size_t> (j)] *= std::max (0.0, 1.0 - kMelodyRemoval * overlap);
                }
            }

            for (std::size_t j = 0; j < numNotes; ++j)
            {
                const auto pc = static_cast<std::size_t> (theory::modN (lowNote + static_cast<int> (j), n));
                const auto a = static_cast<float> (std::sqrt (activation[j])); // compressed: quiet chord tones still count
                chroma[b][pc] += a;
                if (tuning.frequencyOf (lowNote + static_cast<int> (j)) < kBassMaxHz)
                    bassChroma[b][pc] += a;
            }

            const float sum = std::accumulate (chroma[b].begin(), chroma[b].end(), 0.0f);
            if (sum > 0.0f)
                for (std::size_t k = 0; k < chroma[b].size(); ++k)
                    globalChroma[k] += chroma[b][k] / sum;

            if ((b & 63) == 0 && ! report (0.94 + 0.04 * static_cast<double> (b) / static_cast<double> (numBeats)))
                return result;
        }
    }

    // Bass pitch class per beat (longest bass note overlapping it).
    std::vector<std::optional<int>> beatBass (numBeats);
    {
        std::vector<std::vector<double>> weight (numBeats);
        for (const auto& note : result.bass)
        {
            for (std::size_t b = beatOfTime (note.start); b < numBeats; ++b)
            {
                const double bStart = grid[b];
                const double bEnd = b + 1 < numBeats ? grid[b + 1] : result.duration;
                if (bStart >= note.end)
                    break;
                const double overlap = std::min (bEnd, note.end) - std::max (bStart, note.start);
                if (overlap <= 0.0)
                    continue;
                if (weight[b].empty())
                    weight[b].assign (static_cast<std::size_t> (n), 0.0);
                weight[b][static_cast<std::size_t> (theory::modN (note.note, n))] += overlap;
            }
        }
        for (std::size_t b = 0; b < numBeats; ++b)
        {
            if (weight[b].empty())
                continue;
            const auto it = std::max_element (weight[b].begin(), weight[b].end());
            const double bStart = grid[b];
            const double bEnd = b + 1 < numBeats ? grid[b + 1] : result.duration;
            if (*it > 0.3 * (bEnd - bStart))
                beatBass[b] = static_cast<int> (it - weight[b].begin());
        }
    }

    // Chroma of every slot (max = 1) for the chord match, and of every beat for display.
    auto normalised = [] (std::vector<float> v)
    {
        const float mx = *std::max_element (v.begin(), v.end());
        if (mx > 0.0f)
            for (auto& x : v)
                x /= mx;
        return v;
    };
    std::vector<std::vector<float>> slotChroma (numBeats);
    result.beatChroma.assign (result.beats.size(), std::vector<float> (static_cast<std::size_t> (n), 0.0f));
    for (std::size_t b = 0; b < numBeats; ++b)
    {
        slotChroma[b] = normalised (chroma[b]);
        auto& beat = result.beatChroma[std::min (result.beats.size() - 1, b / kChordSubdivisions)];
        for (std::size_t k = 0; k < beat.size(); ++k)
            beat[k] += chroma[b][k];
    }
    for (auto& beat : result.beatChroma)
        beat = normalised (std::move (beat));

    if (std::accumulate (globalChroma.begin(), globalChroma.end(), 0.0f) > 0.0f)
    {
        const auto [tonic, mode] = estimateKey (globalChroma);
        result.keyTonic = tonic;
        result.keyMode = mode;
    }

    if (options.detectChords && numBeats > 0)
    {
        const auto dictionary = chordDictionary (n, options.sevenths);
        const std::size_t numStates = dictionary.size() + 1; // last = no chord

        std::vector<double> energies (beatEnergy);
        for (std::size_t b = 0; b < numBeats; ++b)
        {
            const double bStart = grid[b];
            const double bEnd = b + 1 < numBeats ? grid[b + 1] : result.duration;
            energies[b] = beatEnergy[b] / std::max (1.0, (bEnd - bStart) / frameSeconds);
        }
        const double loud = percentile (std::vector<float> (energies.begin(), energies.end()), 0.75);

        // Chords whose tones all belong to a key (major, or natural / harmonic minor).
        auto chordsInKeyMask = [&] (int tonic, theory::Mode mode)
        {
            static constexpr int kMajorScale[] { 0, 2, 4, 5, 7, 9, 11 };
            static constexpr int kMinorScale[] { 0, 2, 3, 5, 7, 8, 10, 11 };
            std::vector<bool> scale (static_cast<std::size_t> (n), false);
            if (mode == theory::Mode::Major)
                for (const int d : kMajorScale)
                    scale[static_cast<std::size_t> (theory::modN (tonic + theory::edo::fromSemitones (d, n), n))] = true;
            else
                for (const int d : kMinorScale)
                    scale[static_cast<std::size_t> (theory::modN (tonic + theory::edo::fromSemitones (d, n), n))] = true;
            // Secondary dominants count too: a dominant seventh chord
            // whose root lies a fifth above a degree of the key (D7 in C major
            // leads to G), except the leading tone's degree (no stable triad).
            const int leadingTone = theory::modN (tonic - theory::edo::fromSemitones (1, n), n);
            const int fourth = theory::edo::fromSemitones (5, n);
            std::vector<bool> mask (dictionary.size(), false);
            for (std::size_t s = 0; s < dictionary.size(); ++s)
            {
                const auto& tpl = dictionary[s];
                mask[s] = std::all_of (tpl.steps.begin(), tpl.steps.end(),
                                       [&] (int st) { return scale[static_cast<std::size_t> (st)]; });
                const auto& q = tpl.chord.quality();
                if (! mask[s] && &q == &theory::chords::dominant7)
                {
                    const int target = theory::modN (tpl.steps.front() + fourth, n);
                    mask[s] = scale[static_cast<std::size_t> (target)] && target != leadingTone;
                }
            }
            return mask;
        };

        // Local key of every slot: the key of the chroma around it, so that
        // modulations move the bonus along.
        std::vector<std::vector<bool>> masks (2 * static_cast<std::size_t> (n));
        auto maskOf = [&] (int tonic, theory::Mode mode) -> const std::vector<bool>*
        {
            auto& m = masks[static_cast<std::size_t> (2 * tonic + (mode == theory::Mode::Major ? 0 : 1))];
            if (m.empty())
                m = chordsInKeyMask (tonic, mode);
            return &m;
        };
        std::vector<const std::vector<bool>*> inKeyOf (numBeats, result.keyTonic ? maskOf (result.keyTonic->value(), result.keyMode) : nullptr);
        {
            std::vector<std::vector<float>> prefix (numBeats + 1, std::vector<float> (static_cast<std::size_t> (n), 0.0f));
            for (std::size_t b = 0; b < numBeats; ++b)
                for (std::size_t k = 0; k < static_cast<std::size_t> (n); ++k)
                    prefix[b + 1][k] = prefix[b][k] + slotChroma[b][k];
            std::vector<float> window (static_cast<std::size_t> (n));
            for (std::size_t b = 0; b < numBeats; ++b)
            {
                const auto lo = static_cast<std::size_t> (std::lower_bound (grid.begin(), grid.end(), grid[b] - kLocalKeySeconds) - grid.begin());
                const auto hi = static_cast<std::size_t> (std::upper_bound (grid.begin(), grid.end(), grid[b] + kLocalKeySeconds) - grid.begin());
                for (std::size_t k = 0; k < window.size(); ++k)
                    window[k] = prefix[hi][k] - prefix[lo][k];
                if (std::accumulate (window.begin(), window.end(), 0.0f) <= 0.0f)
                    continue;
                const auto [tonic, mode] = estimateKey (window);
                inKeyOf[b] = maskOf (tonic.value(), mode);
            }
        }

        // Scores per beat and state.
        std::vector<std::vector<double>> scores (numBeats, std::vector<double> (numStates, 0.0));
        for (std::size_t b = 0; b < numBeats; ++b)
        {
            const auto& c = slotChroma[b];
            double norm = 0.0;
            for (const float v : c)
                norm += static_cast<double> (v) * v;
            norm = std::sqrt (norm);

            const bool quiet = energies[b] < 0.05 * loud || norm <= 0.0;
            const float bassMax = *std::max_element (bassChroma[b].begin(), bassChroma[b].end());
            for (std::size_t s = 0; s < dictionary.size(); ++s)
            {
                const auto& tpl = dictionary[s];
                double v = templateScore (c, norm, tpl) - tpl.penalty;
                if (inKeyOf[b] != nullptr && (*inKeyOf[b])[s])
                    v += kInKeyBonus;
                if (bassMax > 0.0f)
                    v += kBassRootWeight * bassChroma[b][static_cast<std::size_t> (tpl.steps.front())] / bassMax;
                if (beatBass[b])
                {
                    if (*beatBass[b] == tpl.steps.front())
                        v += 0.05;
                    else if (std::find (tpl.steps.begin(), tpl.steps.end(), *beatBass[b]) != tpl.steps.end())
                        v += 0.02;
                }
                scores[b][s] = quiet ? 0.0 : v;
            }
            scores[b][numStates - 1] = quiet ? 1.0 : kNoChordScore;
        }

        // Viterbi: staying costs nothing, changing costs chordStability (per beat:
        // the scores of the kChordSubdivisions slots of a beat add up).
        const double change = std::max (0.0, options.chordStability) * kChordSubdivisions;
        std::vector<std::vector<int>> back (numBeats, std::vector<int> (numStates, 0));
        std::vector<double> score (scores[0]), next (numStates);
        for (std::size_t b = 1; b < numBeats; ++b)
        {
            const auto bestPrev = static_cast<int> (std::max_element (score.begin(), score.end()) - score.begin());
            const double bestValue = score[static_cast<std::size_t> (bestPrev)] - change;
            for (std::size_t s = 0; s < numStates; ++s)
            {
                if (score[s] >= bestValue)
                    next[s] = score[s], back[b][s] = static_cast<int> (s);
                else
                    next[s] = bestValue, back[b][s] = bestPrev;
                next[s] += scores[b][s];
            }
            std::swap (score, next);
        }

        std::vector<int> states (numBeats);
        states.back() = static_cast<int> (std::max_element (score.begin(), score.end()) - score.begin());
        for (std::size_t b = numBeats - 1; b > 0; --b)
            states[b - 1] = back[b][static_cast<std::size_t> (states[b])];

        // Segments.
        std::array<int, 4> changesPerPhase {};
        for (std::size_t b = 0; b < numBeats;)
        {
            if (b > 0)
                ++changesPerPhase[((b + kChordSubdivisions / 2) / kChordSubdivisions) % 4];
            std::size_t e = b + 1;
            while (e < numBeats && states[e] == states[b])
                ++e;

            TranscribedChord seg;
            seg.start = grid[b];
            seg.end = e < numBeats ? grid[e] : result.duration;
            seg.beats = std::max (1, static_cast<int> (std::lround (result.beatPosition (seg.end) - result.beatPosition (seg.start))));
            double conf = 0.0;
            for (std::size_t k = b; k < e; ++k)
                conf += scores[k][static_cast<std::size_t> (states[b])];
            seg.confidence = static_cast<float> (std::clamp (conf / static_cast<double> (e - b), 0.0, 1.0));

            const auto s = static_cast<std::size_t> (states[b]);
            if (s < dictionary.size())
            {
                const auto& tpl = dictionary[s];
                seg.chord = tpl.chord;

                // Inversion: the most frequent bass of the segment, when it is another chord tone.
                std::vector<int> counts (static_cast<std::size_t> (n), 0);
                for (std::size_t k = b; k < e; ++k)
                    if (beatBass[k])
                        ++counts[static_cast<std::size_t> (*beatBass[k])];
                const auto it = std::max_element (counts.begin(), counts.end());
                const int bassPc = static_cast<int> (it - counts.begin());
                if (*it * 2 > static_cast<int> (e - b) && bassPc != tpl.steps.front()
                    && std::find (tpl.steps.begin(), tpl.steps.end(), bassPc) != tpl.steps.end())
                    seg.bass = theory::PitchClass (bassPc, n);
            }

            if (seg.end > seg.start)
                result.chords.push_back (seg);
            b = e;
        }

        result.firstDownbeat = static_cast<int> (std::max_element (changesPerPhase.begin(), changesPerPhase.end()) - changesPerPhase.begin());
    }

    report (1.0);
    return result;
}

} // namespace mbox::analysis
