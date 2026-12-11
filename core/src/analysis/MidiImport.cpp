#include "mbox/analysis/MidiImport.h"

#include "mbox/analysis/Transcription.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>

namespace mbox::analysis
{

namespace
{
    constexpr double kEpsilon = 1e-6;

    // -- Chord scoring (score units: 1 = every note of the window is a chord tone) --
    constexpr double kOutsidePenalty = 0.8;      // weight of the notes outside the chord
    constexpr double kMissingTone = 0.18;        // a chord tone that is not heard (third, seventh...)
    constexpr double kMissingFifth = 0.05;       // the fifth is often left out
    constexpr double kBassRootBonus = 0.12;      // the bass plays the root
    constexpr double kBassChordToneBonus = 0.04; // the bass plays another chord tone (inversion)
    constexpr double kBassForeignPenalty = 0.06; // the bass plays a note outside the chord
    constexpr double kInKeyBonus = 0.05;         // every tone belongs to the key
    constexpr double kSyncopationCost = 0.08;    // a chord starting on a weak beat (2 and 4 in 4/4)
    constexpr double kMelodyWeight = 0.5;        // melody notes carry passing notes: they count half
    constexpr double kPresent = 0.2;             // a tone weighing less than this share of the strongest one is missing
    constexpr double kOffBeatWeight = 0.5;       // a short note starting between two beats
    constexpr double kFullBeatWeight = 1.5;      // note-beats in a beat for it to count fully

    struct Candidate
    {
        theory::Chord chord;
        std::vector<int> tones; // pitch classes, root first
        double prior = 0.0;     // simpler chords first
    };

    double priorOf (const theory::ChordQuality& q)
    {
        using namespace theory::chords;
        if (&q == &major || &q == &minor) return 0.0;
        // Sevenths only when the seventh is really there: passing notes often make one.
        if (&q == &dominant7) return -0.03;
        if (&q == &minor7) return -0.07;
        if (&q == &halfDiminished7) return -0.07;
        if (&q == &major7) return -0.1;
        if (&q == &diminished || &q == &diminished7) return -0.05;
        if (&q == &sus4) return -0.07;
        return -0.1; // augmented
    }

    std::vector<Candidate> candidates (int divisions, bool sevenths)
    {
        using namespace theory::chords;
        std::vector<const theory::ChordQuality*> qualities { &major, &minor, &diminished, &augmented, &sus4 };
        if (sevenths)
            qualities.insert (qualities.end(), { &dominant7, &major7, &minor7, &halfDiminished7, &diminished7 });

        std::vector<Candidate> all;
        for (int root = 0; root < divisions; ++root)
            for (const auto* q : qualities)
            {
                const theory::Chord chord (theory::PitchClass (root, divisions), *q);
                Candidate c { chord, {}, priorOf (*q) };
                for (const int s : chord.steps())
                    c.tones.push_back (theory::modN (root + s, divisions));
                all.push_back (std::move (c));
            }
        return all;
    }

    /** Pitch classes of the key (major, or natural + harmonic minor). */
    std::vector<bool> keyPitchClasses (theory::PitchClass tonic, theory::Mode mode, int divisions)
    {
        static constexpr std::array<int, 7> majorSteps { 0, 2, 4, 5, 7, 9, 11 };
        static constexpr std::array<int, 8> minorSteps { 0, 2, 3, 5, 7, 8, 10, 11 };
        std::vector<bool> in (static_cast<std::size_t> (divisions), false);
        auto add = [&] (int semis)
        {
            in[static_cast<std::size_t> (theory::modN (tonic.value() + theory::edo::fromSemitones (semis, divisions), divisions))] = true;
        };
        if (mode == theory::Mode::Major)
            for (const int s : majorSteps) add (s);
        else
            for (const int s : minorSteps) add (s);
        return in;
    }

    double overlap (double a0, double a1, double b0, double b1)
    {
        return std::max (0.0, std::min (a1, b1) - std::max (a0, b0));
    }

    /** Mean number of notes sounding while the part plays (1 = monophonic). */
    double polyphony (const std::vector<const ScoreNote*>& notes)
    {
        double total = 0.0;
        std::vector<std::pair<double, double>> spans;
        for (const auto* n : notes)
        {
            total += n->end - n->start;
            spans.emplace_back (n->start, n->end);
        }
        std::sort (spans.begin(), spans.end());
        double covered = 0.0, from = -1e9, to = -1e9;
        for (const auto& [s, e] : spans)
        {
            if (s > to)
            {
                covered += to - from;
                from = s, to = e;
            }
            else
                to = std::max (to, e);
        }
        covered += to - from;
        return covered > kEpsilon ? total / covered : 1.0;
    }

    std::vector<ScoreNote> extremeVoice (std::vector<ScoreNote> notes, bool top)
    {
        std::erase_if (notes, [] (const ScoreNote& n) { return n.end - n.start <= kEpsilon; });
        std::stable_sort (notes.begin(), notes.end(), [top] (const ScoreNote& a, const ScoreNote& b)
        {
            if (std::abs (a.start - b.start) > kEpsilon)
                return a.start < b.start;
            return top ? a.note > b.note : a.note < b.note;
        });

        std::vector<ScoreNote> line;
        for (const auto& n : notes)
        {
            if (! line.empty())
            {
                auto& last = line.back();
                if (std::abs (n.start - last.start) <= kEpsilon)
                    continue; // same onset: the extreme note is already in
                // A note starting under a held extreme note that is more extreme than it is hidden.
                if (n.start < last.end - kEpsilon && (top ? n.note < last.note : n.note > last.note))
                    continue;
                last.end = std::min (last.end, n.start);
            }
            line.push_back (n);
        }
        return line;
    }

    std::vector<ImportedLineNote> toLine (const std::vector<ScoreNote>& notes, double origin)
    {
        std::vector<ImportedLineNote> line;
        for (const auto& n : notes)
            if (n.end - n.start > kEpsilon)
                line.push_back ({ n.start - origin, n.end - origin, n.note });
        return line;
    }
} // namespace

std::vector<ScoreNote> topVoice (std::vector<ScoreNote> notes)    { return extremeVoice (std::move (notes), true); }
std::vector<ScoreNote> bottomVoice (std::vector<ScoreNote> notes) { return extremeVoice (std::move (notes), false); }

ScoreImport analyseScore (std::span<const ScoreNote> input, int divisions, const ScoreImportOptions& options)
{
    ScoreImport result;
    divisions = std::max (1, divisions);
    result.divisions = divisions;
    const int barBeats = std::max (1, options.beatsPerBar);
    result.beatsPerBar = barBeats;
    result.keyTonic = theory::PitchClass (0, divisions);

    std::vector<ScoreNote> notes;
    for (const auto& n : input)
        if (n.end - n.start > kEpsilon && n.start >= 0.0)
            notes.push_back (n);
    if (notes.empty())
        return result;

    std::sort (notes.begin(), notes.end(), [] (const ScoreNote& a, const ScoreNote& b)
    {
        return a.start != b.start ? a.start < b.start : a.note < b.note;
    });

    // -- 1. Origin and length ----------------------------------------------------------
    const double first = notes.front().start;
    result.origin = std::floor ((first + kEpsilon) / barBeats) * barBeats;
    double last = 0.0;
    for (const auto& n : notes)
        last = std::max (last, n.end);
    const int lengthBeats = std::max (1, static_cast<int> (std::ceil (last - result.origin - kEpsilon)));
    const int numBars = (lengthBeats + barBeats - 1) / barBeats;
    const int totalBeats = numBars * barBeats;
    result.totalBeats = totalBeats;

    // -- 2. Roles of the parts --------------------------------------------------------
    struct PartInfo
    {
        int id = 0;
        std::vector<const ScoreNote*> notes;
        double meanPitch = 0.0, poly = 1.0;
    };
    std::vector<PartInfo> parts;
    for (const auto& n : notes)
    {
        auto it = std::find_if (parts.begin(), parts.end(), [&] (const PartInfo& p) { return p.id == n.part; });
        if (it == parts.end())
        {
            parts.push_back ({ n.part, {}, 0.0, 1.0 });
            it = parts.end() - 1;
        }
        it->notes.push_back (&n);
    }
    for (auto& p : parts)
    {
        double sum = 0.0, weight = 0.0;
        for (const auto* n : p.notes)
        {
            sum += n->note * (n->end - n->start);
            weight += n->end - n->start;
        }
        p.meanPitch = weight > 0.0 ? sum / weight : 0.0;
        p.poly = polyphony (p.notes);
    }

    const int middleC = 5 * divisions;
    constexpr double kMonophonic = 1.25;
    auto partNotes = [&] (int id)
    {
        std::vector<ScoreNote> v;
        for (const auto& n : notes)
            if (n.part == id)
                v.push_back (n);
        return v;
    };
    auto hasPart = [&] (int id) { return std::any_of (parts.begin(), parts.end(), [id] (const PartInfo& p) { return p.id == id; }); };

    std::vector<ScoreNote> melody, bass;
    if (options.melody)
    {
        if (options.melodyPart && hasPart (*options.melodyPart))
        {
            result.melodyPart = *options.melodyPart;
            melody = topVoice (partNotes (result.melodyPart));
        }
        else if (! options.melodyPart)
        {
            if (parts.size() >= 2)
            {
                const PartInfo* best = nullptr;
                for (const auto& p : parts)
                    if (p.poly <= kMonophonic && p.id != options.bassPart.value_or (std::numeric_limits<int>::min())
                        && (best == nullptr || p.meanPitch > best->meanPitch))
                        best = &p;
                if (best == nullptr) // no monophonic part: the top voice of the highest one
                    best = &*std::max_element (parts.begin(), parts.end(), [] (const PartInfo& a, const PartInfo& b) { return a.meanPitch < b.meanPitch; });
                result.melodyPart = best->id;
                melody = topVoice (partNotes (best->id));
            }
            else
                melody = topVoice (notes);
        }
    }

    if (options.bass)
    {
        if (options.bassPart && hasPart (*options.bassPart))
        {
            result.bassPart = *options.bassPart;
            bass = bottomVoice (partNotes (result.bassPart));
        }
        else if (! options.bassPart)
        {
            if (parts.size() >= 2)
            {
                const PartInfo* best = nullptr;
                for (const auto& p : parts)
                    if (p.id != result.melodyPart && p.meanPitch < middleC
                        && (best == nullptr || p.meanPitch < best->meanPitch))
                        best = &p;
                if (best != nullptr)
                {
                    result.bassPart = best->id;
                    bass = bottomVoice (partNotes (best->id));
                }
            }
            if (result.bassPart < 0)
            {
                // Lowest voice of everything but the melody, when it is low enough to be a bass.
                std::vector<ScoreNote> rest;
                for (const auto& n : notes)
                {
                    const bool inMelody = std::any_of (melody.begin(), melody.end(), [&] (const ScoreNote& m)
                    {
                        return m.note == n.note && std::abs (m.start - n.start) <= kEpsilon && m.part == n.part;
                    });
                    if (! inMelody)
                        rest.push_back (n);
                }
                auto low = bottomVoice (std::move (rest));
                double sum = 0.0, weight = 0.0;
                for (const auto& n : low)
                {
                    sum += n.note * (n.end - n.start);
                    weight += n.end - n.start;
                }
                if (weight > 0.0 && sum / weight < middleC)
                    bass = std::move (low);
            }
        }
    }

    auto isMelodyNote = [&] (const ScoreNote& n)
    {
        if (result.melodyPart >= 0 && n.part == result.melodyPart)
            return true;
        return std::any_of (melody.begin(), melody.end(), [&] (const ScoreNote& m)
        {
            return m.note == n.note && m.part == n.part && std::abs (m.start - n.start) <= kEpsilon;
        });
    };

    // -- 3. Weights per beat ------------------------------------------------------------
    const auto N = static_cast<std::size_t> (divisions);
    std::vector<std::vector<double>> beatWeights (static_cast<std::size_t> (totalBeats), std::vector<double> (N, 0.0));
    std::vector<std::vector<double>> bassWeights = beatWeights;
    std::vector<double> chroma (N, 0.0);
    std::vector<bool> melodyFlag (notes.size(), false);

    for (std::size_t i = 0; i < notes.size(); ++i)
    {
        const auto& n = notes[i];
        melodyFlag[i] = isMelodyNote (n);
        // Short notes starting off the beat are mostly passing notes: they count less.
        const double frac = n.start - std::floor (n.start + kEpsilon);
        const bool offBeat = frac > kEpsilon && n.end - n.start < 1.0 - kEpsilon;
        const double w = (melodyFlag[i] ? kMelodyWeight : 1.0) * (offBeat ? kOffBeatWeight : 1.0);
        const auto pc = static_cast<std::size_t> (theory::modN (n.note, divisions));
        const double s = n.start - result.origin, e = n.end - result.origin;
        chroma[pc] += e - s;
        for (int b = std::max (0, static_cast<int> (std::floor (s))); b < totalBeats && b < e; ++b)
            beatWeights[static_cast<std::size_t> (b)][pc] += w * overlap (s, e, b, b + 1);
    }

    // Bass: the lowest note sounding, sampled every sixteenth (the bass line when there is one).
    {
        const auto& source = bass.empty() ? notes : bass;
        for (int b = 0; b < totalBeats; ++b)
            for (int q = 0; q < 4; ++q)
            {
                const double t = result.origin + b + (q + 0.5) / 4.0;
                int lowest = std::numeric_limits<int>::max();
                for (const auto& n : source)
                    if (n.start <= t && t < n.end)
                        lowest = std::min (lowest, n.note);
                if (lowest != std::numeric_limits<int>::max())
                    bassWeights[static_cast<std::size_t> (b)][static_cast<std::size_t> (theory::modN (lowest, divisions))] += 0.25;
            }
    }

    // -- 5. Key (needed by the chord scores) ---------------------------------------------
    {
        std::vector<float> c (N);
        const double peak = *std::max_element (chroma.begin(), chroma.end());
        for (std::size_t i = 0; i < N; ++i)
            c[i] = peak > 0.0 ? static_cast<float> (chroma[i] / peak) : 0.0f;
        const auto [tonic, mode] = estimateKey (c);
        result.keyTonic = tonic;
        result.keyMode = mode;
    }
    const auto inKey = keyPitchClasses (result.keyTonic, result.keyMode, divisions);

    // -- 4. Chords ---------------------------------------------------------------------
    const auto all = candidates (divisions, options.sevenths);
    const auto C = all.size();
    std::vector<double> keyBonus (C, 0.0);
    for (std::size_t c = 0; c < C; ++c)
        if (std::all_of (all[c].tones.begin(), all[c].tones.end(), [&] (int pc) { return inKey[static_cast<std::size_t> (pc)]; }))
            keyBonus[c] = kInKeyBonus;

    // Score of every chord for pitch-class weights w and bass weights bw (1 = everything explained).
    auto scoreWeights = [&] (const std::vector<double>& w, const std::vector<double>& bw, std::vector<double>& out)
    {
        out.assign (C, 0.0);
        const double total = std::accumulate (w.begin(), w.end(), 0.0);
        if (total <= kEpsilon)
            return 0.0;
        const double peak = *std::max_element (w.begin(), w.end());
        const double bassTotal = std::accumulate (bw.begin(), bw.end(), 0.0);

        for (std::size_t c = 0; c < C; ++c)
        {
            const auto& cand = all[c];
            double in = 0.0, missing = 0.0, bassIn = 0.0;
            for (std::size_t t = 0; t < cand.tones.size(); ++t)
            {
                const auto pc = static_cast<std::size_t> (cand.tones[t]);
                in += w[pc];
                if (w[pc] < kPresent * peak)
                    missing += (t == 2 && cand.tones.size() >= 3 && &cand.chord.quality() != &theory::chords::diminished
                                && &cand.chord.quality() != &theory::chords::augmented) ? kMissingFifth : kMissingTone;
                bassIn += bw[pc];
            }
            double s = (in - kOutsidePenalty * (total - in)) / total - missing + cand.prior + keyBonus[c];
            if (bassTotal > 0.0)
            {
                // Shares of the bass on the root, on the other chord tones and outside the chord.
                const double root = bw[static_cast<std::size_t> (cand.tones.front())] / bassTotal;
                const double other = bassIn / bassTotal - root;
                s += kBassRootBonus * root + kBassChordToneBonus * other - kBassForeignPenalty * (1.0 - root - other);
            }
            out[c] = s;
        }
        return total;
    };

    // Per beat: scores and weights (how much each beat counts: a beat with few notes counts less).
    std::vector<std::vector<double>> beatScores (static_cast<std::size_t> (totalBeats));
    std::vector<double> beatWeight (static_cast<std::size_t> (totalBeats), 0.0);
    for (std::size_t b = 0; b < static_cast<std::size_t> (totalBeats); ++b)
        beatWeight[b] = std::min (1.0, scoreWeights (beatWeights[b], bassWeights[b], beatScores[b]) / kFullBeatWeight);

    // Score of every chord over beats [from, from + len), times the window's weight in beats:
    // half the score of the whole window, half the scores of its beats (a seventh chord that is
    // really two triads in a row fits the window, not its beats).
    std::vector<double> w (N), bw (N), windowScores;
    auto scoreWindow = [&] (int from, int len, std::vector<double>& out)
    {
        std::fill (w.begin(), w.end(), 0.0);
        std::fill (bw.begin(), bw.end(), 0.0);
        double weight = 0.0;
        for (int b = from; b < from + len; ++b)
        {
            weight += beatWeight[static_cast<std::size_t> (b)];
            for (std::size_t i = 0; i < N; ++i)
            {
                w[i] += beatWeights[static_cast<std::size_t> (b)][i];
                bw[i] += bassWeights[static_cast<std::size_t> (b)][i];
            }
        }
        out.assign (C, 0.0);
        if (scoreWeights (w, bw, windowScores) <= kEpsilon)
            return 0.0;
        for (std::size_t c = 0; c < C; ++c)
        {
            double perBeat = 0.0;
            for (int b = from; b < from + len; ++b)
                if (const auto B = static_cast<std::size_t> (b); beatWeight[B] > 0.0)
                    perBeat += beatWeight[B] * beatScores[B][c];
            out[c] = 0.5 * windowScores[c] + 0.5 * perBeat / weight;
        }
        return weight;
    };

    // Allowed windows: inside a bar, starting where the rhythm allows.
    auto allowed = [&] (int beatInBar, int len)
    {
        if (beatInBar + len > barBeats)
            return false;
        switch (options.rhythm)
        {
            case ChordRhythm::bar:     return beatInBar == 0 && len == barBeats;
            case ChordRhythm::halfBar:
                if (barBeats % 2 != 0)
                    return beatInBar == 0 && len == barBeats;
                return beatInBar % (barBeats / 2) == 0 && len % (barBeats / 2) == 0;
            case ChordRhythm::beat:      return len == 1;
            case ChordRhythm::automatic: return len <= 4;
        }
        return false;
    };
    auto weakBeat = [&] (int beatInBar) { return barBeats % 2 == 0 && beatInBar % 2 == 1; };

    // best[t][c]: best score of beats [0, t) with chord c sounding last.
    constexpr double kNone = -1e18;
    const auto T = static_cast<std::size_t> (totalBeats);
    std::vector<std::vector<double>> best (T + 1, std::vector<double> (C, kNone));
    struct Back { int from = -1; int prev = -1; };
    std::vector<std::vector<Back>> back (T + 1, std::vector<Back> (C));
    std::vector<double> bestAny (T + 1, kNone);
    std::vector<int> bestAnyChord (T + 1, -1);
    bestAny[0] = 0.0;

    std::vector<double> scores;
    for (int t = 1; t <= totalBeats; ++t)
    {
        for (int len = 1; len <= std::min (t, barBeats); ++len)
        {
            const int from = t - len;
            if (! allowed (from % barBeats, len))
                continue;
            const auto F = static_cast<std::size_t> (from);
            if (bestAny[F] <= kNone / 2)
                continue;
            const double weight = scoreWindow (from, len, scores);
            const double syncopation = weakBeat (from % barBeats) ? kSyncopationCost : 0.0;
            for (std::size_t c = 0; c < C; ++c)
            {
                const double gain = weight * scores[c];
                // Same chord: no cost. Another one: the change (none at the very start).
                const double stay = best[F][c];
                // A silent window never brings a new chord: it extends the one before it.
                const double change = from == 0 ? 0.0
                                    : weight <= 0.0 ? kNone
                                    : bestAny[F] - options.changeCost - syncopation;
                double value = gain;
                Back b { from, static_cast<int> (c) };
                if (stay > kNone / 2 && stay >= change)
                    value += stay;
                else if (change <= kNone / 2)
                    continue;
                else
                {
                    value += change;
                    b.prev = from == 0 ? -1 : bestAnyChord[F];
                }
                const auto TT = static_cast<std::size_t> (t);
                if (value > best[TT][c])
                {
                    best[TT][c] = value;
                    back[TT][c] = b;
                }
            }
        }
        const auto TT = static_cast<std::size_t> (t);
        for (std::size_t c = 0; c < C; ++c)
            if (best[TT][c] > bestAny[TT])
                bestAny[TT] = best[TT][c], bestAnyChord[TT] = static_cast<int> (c);
    }

    // Trace back the windows.
    struct Window { int from, len; std::size_t chord; };
    std::vector<Window> windows;
    {
        int t = totalBeats;
        int c = bestAnyChord[T];
        while (t > 0 && c >= 0)
        {
            const auto& b = back[static_cast<std::size_t> (t)][static_cast<std::size_t> (c)];
            windows.push_back ({ b.from, t - b.from, static_cast<std::size_t> (c) });
            t = b.from;
            c = b.prev;
        }
        std::reverse (windows.begin(), windows.end());
    }

    // Merge the windows of one chord inside a bar (lengths 1-4), then two identical whole bars.
    std::vector<Window> merged;
    for (const auto& win : windows)
    {
        if (! merged.empty())
        {
            auto& prev = merged.back();
            const bool sameBar = prev.from / barBeats == win.from / barBeats;
            if (prev.chord == win.chord && sameBar && prev.len + win.len <= 4)
            {
                prev.len += win.len;
                continue;
            }
        }
        merged.push_back (win);
    }
    std::vector<Window> segments;
    for (const auto& win : merged)
    {
        if (! segments.empty())
        {
            auto& prev = segments.back();
            if (prev.chord == win.chord && barBeats == 4 && prev.len == 4 && win.len == 4 && prev.from % barBeats == 0
                && win.from % barBeats == 0)
            {
                prev.len = 8;
                continue;
            }
        }
        segments.push_back (win);
    }

    // -- 6. Chords with their bass and voicing --------------------------------------------
    for (const auto& seg : segments)
    {
        const auto& cand = all[seg.chord];
        ImportedChord chord;
        chord.startBeat = seg.from;
        chord.beats = seg.len;
        chord.chord = cand.chord;

        const double weight = scoreWindow (seg.from, seg.len, scores);
        chord.confidence = weight > 0.0 ? static_cast<float> (std::clamp (scores[seg.chord], 0.0, 1.0)) : 0.0f;

        // Bass: the most heard bass pitch class, kept when it is a chord tone.
        std::fill (bw.begin(), bw.end(), 0.0);
        for (int b = seg.from; b < seg.from + seg.len; ++b)
            for (std::size_t i = 0; i < N; ++i)
                bw[i] += bassWeights[static_cast<std::size_t> (b)][i];
        auto bassPc = static_cast<int> (std::max_element (bw.begin(), bw.end()) - bw.begin());
        // A bass alternating root and fifth (or another tone) stays in root position.
        if (bw[static_cast<std::size_t> (cand.tones.front())] >= 0.75 * bw[static_cast<std::size_t> (bassPc)])
            bassPc = cand.tones.front();
        if (bw[static_cast<std::size_t> (bassPc)] > 0.0 && std::find (cand.tones.begin(), cand.tones.end(), bassPc) != cand.tones.end())
            chord.bass = theory::PitchClass (bassPc, divisions);

        // Voicing: the chord tones played (outside the melody) at the onset of the window
        // that sounds the most of them; the bass line is part of it.
        const double s = result.origin + seg.from, e = s + seg.len;
        std::vector<double> times { s };
        for (const auto& n : notes)
            if (n.start > s && n.start < e)
                times.push_back (n.start);
        std::vector<int> bestNotes;
        int bestCount = 0;
        for (const double t : times)
        {
            std::vector<int> sounding;
            for (std::size_t i = 0; i < notes.size(); ++i)
            {
                const auto& n = notes[i];
                const int pc = theory::modN (n.note, divisions);
                if (melodyFlag[i] || ! (n.start <= t + kEpsilon && t + kEpsilon < n.end))
                    continue;
                if (std::find (cand.tones.begin(), cand.tones.end(), pc) != cand.tones.end())
                    sounding.push_back (n.note);
            }
            std::sort (sounding.begin(), sounding.end());
            sounding.erase (std::unique (sounding.begin(), sounding.end()), sounding.end());
            std::vector<int> pcs;
            for (const int n : sounding)
                pcs.push_back (theory::modN (n, divisions));
            std::sort (pcs.begin(), pcs.end());
            const int count = static_cast<int> (std::unique (pcs.begin(), pcs.end()) - pcs.begin());
            if (count > bestCount)
                bestCount = count, bestNotes = std::move (sounding);
        }
        const int wanted = std::min<int> (3, static_cast<int> (cand.tones.size()));
        if (bestCount < wanted)
        {
            // An arpeggio: the lowest note of each chord tone played during the window.
            std::vector<int> lowest (N, std::numeric_limits<int>::max());
            for (std::size_t i = 0; i < notes.size(); ++i)
            {
                const auto& n = notes[i];
                const int pc = theory::modN (n.note, divisions);
                if (! melodyFlag[i] && overlap (n.start, n.end, s, e) > kEpsilon
                    && std::find (cand.tones.begin(), cand.tones.end(), pc) != cand.tones.end())
                    lowest[static_cast<std::size_t> (pc)] = std::min (lowest[static_cast<std::size_t> (pc)], n.note);
            }
            bestNotes.clear();
            for (const int n : lowest)
                if (n != std::numeric_limits<int>::max())
                    bestNotes.push_back (n);
            std::sort (bestNotes.begin(), bestNotes.end());
            bestCount = static_cast<int> (bestNotes.size());
        }
        // Fewer than three different tones (only lines): let the caller voice the chord.
        if (bestCount >= wanted)
            chord.notes = std::move (bestNotes);

        result.chords.push_back (std::move (chord));
    }

    result.melody = toLine (melody, result.origin);
    result.bass = toLine (bass, result.origin);
    return result;
}

} // namespace mbox::analysis
