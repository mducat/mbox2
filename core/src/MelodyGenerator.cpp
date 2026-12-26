#include "mbox/theory/MelodyGenerator.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>

namespace mbox::theory
{

const char* melodyContourName (MelodyContour contour) noexcept
{
    switch (contour)
    {
        case MelodyContour::arc:     return tr ("Arc");
        case MelodyContour::rising:  return tr ("Montée");
        case MelodyContour::falling: return tr ("Descente");
        case MelodyContour::valley:  return tr ("Vallée");
        case MelodyContour::waves:   return tr ("Vagues");
        case MelodyContour::free:    return tr ("Libre");
    }
    return "";
}

namespace
{
    constexpr double kInf = 1.0e9;

    int floorDiv (int a, int b) noexcept { return a >= 0 ? a / b : -((-a + b - 1) / b); }

    int noteFromMidi (int midi, int divisions) noexcept
    {
        const int octave = floorDiv (midi, 12);
        return octave * divisions + edo::fromSemitones (midi - octave * 12, divisions);
    }

    /** Small deterministic generator (splitmix64), seeded by the variant. */
    struct Random
    {
        std::uint64_t state;

        explicit Random (std::uint64_t seed) : state (seed * 0x9e3779b97f4a7c15ULL + 0x632be59bd9b4e019ULL) {}

        std::uint64_t next() noexcept
        {
            std::uint64_t z = (state += 0x9e3779b97f4a7c15ULL);
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
            z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
            return z ^ (z >> 31);
        }

        double uniform() noexcept { return static_cast<double> (next() >> 11) / 9007199254740992.0; }
    };

    std::uint32_t hash (std::uint32_t x) noexcept
    {
        x ^= x >> 16;
        x *= 0x7feb352dU;
        x ^= x >> 15;
        x *= 0x846ca68bU;
        x ^= x >> 16;
        return x;
    }

    double clamp01 (double v) noexcept { return std::clamp (v, 0.0, 1.0); }

    // -- Rhythm ---------------------------------------------------------------------

    /** One rhythmic event of the melody, in absolute ticks of the composition. */
    struct Event
    {
        int start = 0;
        int length = 0;
        bool rest = false;
        int model = -1;          // index of the event this one copies (repeated bar), -1 = none
        bool phraseEnd = false;  // the cadence note of a phrase
    };

    /** A rhythmic cell: durations filling `span` beats (a negative duration is a rest). */
    struct Cell
    {
        std::vector<int> ticks;
        int span = 1; // beats
    };

    /** Notes per beat of a cell. */
    double cellRate (const Cell& c)
    {
        int notes = 0;
        for (int t : c.ticks)
            notes += t > 0 ? 1 : 0;
        return static_cast<double> (notes) / c.span;
    }

    std::vector<Cell> cellsFor (const TimeSignature& meter)
    {
        const int b = meter.beatTicks();
        std::vector<Cell> cells;
        if (meter.isCompound() && b % 6 == 0) // compound beat (dotted quarter = 18 ticks)
        {
            const int u = b / 3;
            cells = { { { 2 * b }, 2 }, { { b }, 1 }, { { 2 * u, u }, 1 }, { { u, u, u }, 1 },
                      { { u + u / 2, u / 2, u }, 1 }, { { u, 2 * u }, 1 }, { { u / 2, u / 2, u, u }, 1 } };
        }
        else if (b % 4 == 0) // simple beat (quarter note)
        {
            const int h = b / 2, q = b / 4;
            cells = { { { 4 * b }, 4 }, { { 2 * b }, 2 }, { { 3 * h, h }, 2 }, { { b }, 1 }, { { h, h }, 1 },
                      { { 3 * q, q }, 1 }, { { q, q, h }, 1 }, { { h, q, q }, 1 }, { { q, q, q, q }, 1 },
                      { { b / 3 * 1, b / 3, b / 3 }, 1 } };
            if (b % 3 != 0)
                cells.pop_back();
        }
        else // short beat (an eighth in 5/8, 7/8)
        {
            cells = { { { 2 * b }, 2 }, { { b }, 1 }, { { b / 2, b - b / 2 }, 1 } };
        }
        return cells;
    }

    /** Wanted notes per beat for a density 0..1: 0.35 ... 3.5 (logarithmic). */
    double targetRate (double density, int beatTicks)
    {
        const double perQuarter = 0.3 * std::pow (2.0, 3.4 * clamp01 (density));
        return perQuarter * beatTicks / kTicksPerQuarter;
    }

    /** Rhythm of one bar, from beat to beat; `strongBeats` tells where a long cell may start. */
    std::vector<int> barRhythm (const std::vector<Cell>& cells, int beatsPerBar, double rate, Random& random, bool cadence,
                                const TimeSignature& meter)
    {
        std::vector<int> out;
        const int b = meter.beatTicks();
        if (cadence)
        {
            // A long note on the downbeat, a breath at the end of the bar when there is room.
            if (beatsPerBar >= 3)
            {
                const int held = (beatsPerBar - 1) * b;
                const bool breath = rate < 2.2 || random.uniform() < 0.6;
                out.push_back (breath ? held : beatsPerBar * b);
                if (breath)
                    out.push_back (-b);
            }
            else
            {
                out.push_back (beatsPerBar * b);
            }
            return out;
        }

        for (int beat = 0; beat < beatsPerBar;)
        {
            std::vector<double> weights;
            double total = 0.0;
            for (const auto& c : cells)
            {
                double w = 0.0;
                const bool fits = beat + c.span <= beatsPerBar;
                const bool aligned = c.span == 1 || (beat % c.span == 0) || (c.span == 2 && beatsPerBar % 2 == 1 && beat == beatsPerBar - 2);
                if (fits && aligned)
                {
                    const double d = std::log2 (cellRate (c)) - std::log2 (rate);
                    w = std::exp (-2.2 * d * d);
                    // Mixed cells (dotted, syncopated) are a bit rarer than even ones.
                    if (c.ticks.size() > 1 && c.ticks.front() != c.ticks.back())
                        w *= 0.6;
                    // The last beat of the bar prefers to move on to the next one.
                    if (c.span >= 2 && beat + c.span == beatsPerBar && beatsPerBar > 2)
                        w *= 0.8;
                }
                weights.push_back (w);
                total += w;
            }
            std::size_t pick = 0;
            if (total > 0.0)
            {
                double r = random.uniform() * total;
                for (pick = 0; pick + 1 < weights.size() && r >= weights[pick]; ++pick)
                    r -= weights[pick];
            }
            else
            {
                for (pick = 0; pick < cells.size() && cells[pick].span != 1; ++pick) {}
                pick = std::min (pick, cells.size() - 1);
            }
            for (int t : cells[pick].ticks)
                out.push_back (t);
            beat += cells[pick].span;
        }
        return out;
    }

    // -- Pitches --------------------------------------------------------------------

    struct Onset
    {
        int start = 0, length = 0; // absolute ticks
        int chord = 0;
        int strength = 0;          // 3 chord change, 2 downbeat / strong beat, 1 beat, 0 off-beat
        double tension = 0.5;      // target tension there (0.5 without a curve)
        double height = 0.5;       // target register, 0..1 of the range
        int model = -1;            // onset it echoes (repeated bar)
        bool phraseEnd = false;
        bool last = false;
    };

    struct ChordInfo
    {
        PitchClassSet tones;
        PitchClass root;
        std::vector<int> voicing; // ascending, note numbers of the key's tuning
        int thirdStep = -1, fifthStep = -1, seventhStep = -1; // steps above the root, -1 = none
    };

    struct Writer
    {
        const std::vector<MelodyChord>& chords;
        const Scale& key;
        const TimeSignature& meter;
        const MelodySettings& settings;
        int n = 12;
        int low = 60, high = 81;
        double semis = 1.0; // semitones per step
        std::vector<int> chordStarts; // absolute ticks, size + 1
        std::vector<ChordInfo> info;
        std::vector<Onset> onsets;
        std::vector<std::vector<int>> candidates;
        PitchClass tonic, leadingTone;
        bool hasLeadingTone = false;

        Writer (const std::vector<MelodyChord>& c, const Scale& k, const TimeSignature& m, const MelodySettings& s)
            : chords (c), key (k), meter (m), settings (s), n (k.divisions())
        {
            semis = 12.0 / n;
            const auto range = (s.low == 0 && s.high == 0) ? defaultMelodyRange (n) : std::pair<int, int> { s.low, s.high };
            low = std::min (range.first, range.second);
            high = std::max (range.first, range.second);
            if (high - low < n)
                high = low + n;

            tonic = key.tonic();
            const auto steps = key.steps();
            if (! steps.empty())
            {
                const int last = steps.back();
                const double gap = (n - last) * semis;
                if (gap > 0.5 && gap < 1.5)
                {
                    leadingTone = tonic.transposed (last);
                    hasLeadingTone = true;
                }
            }

            int at = s.startTick;
            for (const auto& ch : chords)
            {
                chordStarts.push_back (at);
                at += std::max (1, ch.ticks);

                ChordInfo ci;
                ci.voicing = ch.notes;
                std::sort (ci.voicing.begin(), ci.voicing.end());
                ci.tones = ch.chord.pitchClasses();
                ci.root = ch.chord.root();
                for (int st : ch.chord.steps())
                {
                    const double sm = st * 12.0 / ch.chord.divisions();
                    const int inKey = edo::convert (st, ch.chord.divisions(), n);
                    if (sm > 2.5 && sm < 4.6 && ci.thirdStep < 0)
                        ci.thirdStep = inKey;
                    else if (sm > 5.5 && sm < 8.5 && ci.fifthStep < 0)
                        ci.fifthStep = inKey;
                    else if (sm > 8.5 && sm < 11.6)
                        ci.seventhStep = inKey;
                }
                if (ch.chord.divisions() != n)
                {
                    auto converted = PitchClassSet::withDivisions (n);
                    for (int st : ch.chord.steps())
                        converted.insert (ci.root.convertedTo (n).transposed (edo::convert (st, ch.chord.divisions(), n)));
                    ci.root = ci.root.convertedTo (n);
                    ci.tones = converted;
                }
                info.push_back (ci);
            }
            chordStarts.push_back (at);
        }

        int total() const noexcept { return chordStarts.back() - chordStarts.front(); }

        int chordAt (int tick) const noexcept
        {
            const auto it = std::upper_bound (chordStarts.begin(), chordStarts.end(), tick);
            return std::clamp (static_cast<int> (it - chordStarts.begin()) - 1, 0, static_cast<int> (chords.size()) - 1);
        }

        double tensionOver (int start, int length) const noexcept
        {
            if (settings.tension.empty())
                return 0.5;
            return clamp01 (settings.tension.over (static_cast<double> (start) / kTicksPerQuarter,
                                                   static_cast<double> (std::max (1, length)) / kTicksPerQuarter));
        }

        bool followsTension() const noexcept { return ! settings.tension.empty(); }

        // -- Rhythm of the whole grid ----------------------------------------------

        std::vector<Event> rhythm (Random& random) const
        {
            const int bar = std::max (1, meter.barTicks());
            const int beat = std::max (1, meter.beatTicks());
            const int beatsPerBar = std::max (1, bar / beat);
            const auto cells = cellsFor (meter);
            const int phraseBars = std::max (1, settings.phraseBars);

            const int begin = chordStarts.front(), end = chordStarts.back();
            const int firstBar = floorDiv (begin, bar), lastBar = floorDiv (end - 1, bar);

            std::vector<Event> events;
            std::vector<std::pair<int, int>> barEvents; // first, count of events of each bar
            std::vector<double> barRates;
            for (int b = firstBar; b <= lastBar; ++b)
            {
                const int barStart = b * bar;
                const int inPhrase = ((b % phraseBars) + phraseBars) % phraseBars;
                const bool lastBarOfPiece = b == lastBar;
                const bool cadence = lastBarOfPiece || (inPhrase == phraseBars - 1 && phraseBars >= 2);

                double density = settings.density;
                if (followsTension())
                    density = clamp01 (density + 0.7 * (tensionOver (barStart, bar) - 0.5));
                const double rate = targetRate (density, beat);

                // A repeated bar: the rhythm of the bar it echoes in the phrase (1-2-1'), or of the
                // same bar of the previous phrase, when the density asks for about the same.
                int model = -1;
                if (settings.repeatMotif && ! cadence)
                {
                    const int index = b - firstBar;
                    if (phraseBars >= 4 && inPhrase == 2 && index >= 2)
                        model = index - 2;
                    else if (index >= phraseBars && inPhrase < 2 && random.uniform() < 0.75)
                        model = index - phraseBars;
                    if (model >= 0 && std::abs (std::log2 (barRates[static_cast<std::size_t> (model)] / rate)) > 0.8)
                        model = -1;
                }

                const int first = static_cast<int> (events.size());
                if (model >= 0)
                {
                    const auto [from, count] = barEvents[static_cast<std::size_t> (model)];
                    const int shift = barStart - (firstBar + model) * bar;
                    for (int k = 0; k < count; ++k)
                    {
                        auto e = events[static_cast<std::size_t> (from + k)];
                        e.start += shift;
                        e.model = from + k;
                        e.phraseEnd = false;
                        events.push_back (e);
                    }
                    barRates.push_back (barRates[static_cast<std::size_t> (model)]);
                }
                else
                {
                    int at = barStart;
                    bool firstNote = true;
                    for (int t : barRhythm (cells, beatsPerBar, rate, random, cadence, meter))
                    {
                        Event e;
                        e.start = at;
                        e.length = std::abs (t);
                        e.rest = t < 0;
                        e.phraseEnd = cadence && firstNote && ! e.rest;
                        firstNote = false;
                        events.push_back (e);
                        at += std::abs (t);
                    }
                    barRates.push_back (rate);
                }
                barEvents.emplace_back (first, static_cast<int> (events.size()) - first);
            }

            // Inside the grid only; a chord change starts a note (a held note is cut there).
            std::vector<Event> cut;
            for (const auto& e : events)
            {
                int s = std::max (e.start, begin);
                const int stop = std::min (e.start + e.length, end);
                bool firstPiece = true;
                while (s < stop)
                {
                    const int chord = chordAt (s);
                    const int pieceEnd = std::min (stop, chordStarts[static_cast<std::size_t> (chord) + 1]);
                    Event piece = e;
                    piece.start = s;
                    piece.length = pieceEnd - s;
                    if (! firstPiece)
                    {
                        piece.model = -1;
                        piece.phraseEnd = false;
                    }
                    // No silence where a chord starts: the new chord gets a note.
                    if (piece.rest && s == chordStarts[static_cast<std::size_t> (chord)] && piece.length >= kTicksPerQuarter / 2)
                        piece.rest = false;
                    cut.push_back (piece);
                    firstPiece = false;
                    s = pieceEnd;
                }
            }
            // The end of the piece: the last note holds to the end.
            while (! cut.empty() && cut.back().rest)
            {
                const int stop = cut.back().start + cut.back().length;
                cut.pop_back();
                if (! cut.empty())
                    cut.back().length = stop - cut.back().start;
            }
            if (! cut.empty())
                cut.back().phraseEnd = true;
            return cut;
        }

        // -- Pitch targets ----------------------------------------------------------

        double contourAt (double t, int phraseIndex, double phraseT) const noexcept
        {
            switch (settings.contour)
            {
                case MelodyContour::arc:
                    return t < 0.67 ? 0.2 + 0.75 * std::sin (t / 0.67 * 1.5707963) : 0.95 - 0.7 * (t - 0.67) / 0.33;
                case MelodyContour::rising:  return 0.15 + 0.8 * t;
                case MelodyContour::falling: return 0.9 - 0.75 * t;
                case MelodyContour::valley:  return 0.25 + 0.65 * std::abs (2.0 * t - 1.0);
                case MelodyContour::waves:
                {
                    const double peak = (phraseIndex % 2 == 0) ? 0.75 : 0.9;
                    return 0.25 + (peak - 0.25) * std::sin (phraseT * 3.14159265);
                }
                case MelodyContour::free: return 0.5;
            }
            return 0.5;
        }

        void buildOnsets (const std::vector<Event>& events)
        {
            onsets.clear();
            std::vector<int> eventToOnset (events.size(), -1);
            const int bar = std::max (1, meter.barTicks());
            const int beat = std::max (1, meter.beatTicks());
            const int phraseTicks = bar * std::max (1, settings.phraseBars);
            const int begin = chordStarts.front();
            const double length = std::max (1, total());
            for (std::size_t i = 0; i < events.size(); ++i)
            {
                const auto& e = events[i];
                if (e.rest)
                    continue;
                Onset o;
                o.start = e.start;
                o.length = e.length;
                o.chord = chordAt (e.start);
                const int inBar = ((e.start % bar) + bar) % bar;
                if (e.start == chordStarts[static_cast<std::size_t> (o.chord)])
                    o.strength = 3;
                else if (inBar == 0 || (meter.beatsPerBar() == 4 && inBar == 2 * beat))
                    o.strength = 2;
                else if (inBar % beat == 0)
                    o.strength = 1;
                o.tension = tensionOver (e.start, e.length);
                const double t = (e.start + 0.5 * e.length - begin) / length;
                const int phraseIndex = floorDiv (e.start, phraseTicks);
                const double phraseT = static_cast<double> (e.start - phraseIndex * phraseTicks + e.length / 2) / phraseTicks;
                double h = contourAt (t, phraseIndex, phraseT);
                if (followsTension())
                    h = 0.3 * h + 0.7 * (0.1 + 0.85 * o.tension);
                o.height = clamp01 (h);
                o.model = e.model >= 0 ? eventToOnset[static_cast<std::size_t> (e.model)] : -1;
                o.phraseEnd = e.phraseEnd;
                eventToOnset[i] = static_cast<int> (onsets.size());
                onsets.push_back (o);
            }
            if (! onsets.empty())
                onsets.back().last = true;
        }

        void buildCandidates()
        {
            candidates.clear();
            for (const auto& o : onsets)
            {
                std::vector<int> list;
                const auto& ci = info[static_cast<std::size_t> (o.chord)];
                for (int note = low; note <= high; ++note)
                {
                    const auto pc = PitchClass::fromNote (note, n);
                    if (ci.tones.contains (pc) || key.contains (pc))
                        list.push_back (note);
                }
                if (list.empty())
                    list.push_back ((low + high) / 2);
                candidates.push_back (std::move (list));
            }
        }

        // -- Costs ------------------------------------------------------------------

        bool isChordTone (std::size_t k, int note) const noexcept
        {
            return info[static_cast<std::size_t> (onsets[k].chord)].tones.contains (PitchClass::fromNote (note, n));
        }

        /** Position of a note in the key, in scale degrees from note 0 (a note outside the key hangs on the degree under it). */
        int diatonicIndex (int note) const
        {
            const auto steps = key.steps();
            const int d = static_cast<int> (steps.size());
            const int rel = note - tonic.value();
            const int octave = floorDiv (rel, n);
            const int within = rel - octave * n;
            int degree = 0;
            for (int i = 0; i < d; ++i)
                if (steps[static_cast<std::size_t> (i)] <= within)
                    degree = i;
            return octave * d + degree;
        }

        double noise (std::size_t k, int note) const noexcept
        {
            if (settings.variant == 0)
                return 0.0;
            const auto h = hash (static_cast<std::uint32_t> (settings.variant) * 0x9e3779b9U
                                 ^ hash (static_cast<std::uint32_t> (k) * 131U + static_cast<std::uint32_t> (note + 1000)));
            return 1.8 * static_cast<double> (h % 10000U) / 10000.0;
        }

        double nodeCost (std::size_t k, int note) const
        {
            const auto& o = onsets[k];
            const auto& ci = info[static_cast<std::size_t> (o.chord)];
            const auto pc = PitchClass::fromNote (note, n);
            const int fromRoot = ci.root.intervalTo (pc);
            const bool chordTone = ci.tones.contains (pc);
            double cost = 0.0;

            // Register: close to the contour.
            const double target = low + o.height * (high - low);
            const double off = (note - target) * semis;
            cost += 0.045 * off * off;

            // Above the chords: not inside the voicing, nor doubling its top voice.
            if (! ci.voicing.empty())
            {
                const int top = ci.voicing.back();
                if (note < top)
                    cost += 2.5 + 0.4 * (top - note) * semis;
                else if (note == top)
                    cost += 0.8;
            }

            if (o.phraseEnd || o.last)
            {
                if (! chordTone)
                    return kInf;
                if (o.last && settings.endOnTonic)
                    cost += pc == tonic ? 0.0 : (fromRoot == 0 ? 3.0 : 6.0);
                else
                    cost += fromRoot == 0 ? 0.0 : fromRoot == ci.thirdStep ? 0.5 : fromRoot == ci.fifthStep ? 1.4 : 2.5;
                return cost + noise (k, note);
            }

            if (chordTone)
            {
                if (o.strength >= 2)
                    cost += fromRoot == ci.thirdStep ? 0.0 : fromRoot == 0 ? 0.35 : fromRoot == ci.fifthStep ? 0.45
                          : fromRoot == ci.seventhStep ? 0.3 : 0.6;
            }
            else
            {
                // Non-chord tones: free off the beat, rarer on the beat; on a strong beat only as an
                // appoggiatura, more welcome when the tension is high.
                const double dissonance = followsTension() ? o.tension : 0.4;
                if (o.strength >= 2)
                    cost += 7.0 - 5.0 * dissonance;
                else if (o.strength == 1)
                    cost += 1.6 - 0.8 * dissonance;
                else
                    cost += 0.25;
                // Long non-chord tones are heard as wrong notes.
                if (o.length > kTicksPerQuarter)
                    cost += 1.5 * (o.length - kTicksPerQuarter) / kTicksPerQuarter;
            }
            if (k == 0)
                cost += chordTone ? 0.0 : 5.0;
            return cost + noise (k, note);
        }

        /** Parallel fifths / octaves (or unisons) with the voices of the voicings, from onset k - 1 (note a) to k (note b). */
        double parallelCost (std::size_t k, int a, int b) const
        {
            if (k == 0 || onsets[k].chord == onsets[k - 1].chord || a == b)
                return 0.0;
            const auto& v0 = info[static_cast<std::size_t> (onsets[k - 1].chord)].voicing;
            const auto& v1 = info[static_cast<std::size_t> (onsets[k].chord)].voicing;
            if (v0.empty() || v1.empty())
                return 0.0;
            const int fifth = edo::fifth (n);
            const auto bad = [&] (int x0, int x1)
            {
                if (x0 == x1)
                    return false; // the voice holds: oblique motion
                const int i0 = ((a - x0) % n + n) % n, i1 = ((b - x1) % n + n) % n;
                return i0 == i1 && (i0 == 0 || i0 == fifth) && ((b - a) > 0) == ((x1 - x0) > 0);
            };
            double cost = 0.0;
            if (v0.size() == v1.size())
            {
                for (std::size_t i = 0; i < v0.size(); ++i)
                    cost += bad (v0[i], v1[i]) ? 6.0 : 0.0;
            }
            else
            {
                cost += bad (v0.front(), v1.front()) ? 6.0 : 0.0;
                cost += bad (v0.back(), v1.back()) ? 6.0 : 0.0;
            }
            return cost;
        }

        double intervalCost (std::size_t k, int a, int b) const
        {
            const double i = std::abs (b - a) * semis;
            const double leap = clamp01 (settings.leaps + (followsTension() ? 0.4 * (onsets[k].tension - 0.5) : 0.0));
            const double soften = 1.0 - 0.65 * leap;
            if (i < 0.25)
                return onsets[k].strength >= 2 ? 1.3 : 0.9;
            if (i <= 2.5)
                return 0.55 * leap;
            if (i <= 4.5)
                return 0.7 * soften + 0.15;
            if (i <= 5.5)
                return 1.5 * soften + 0.2;
            if (i <= 6.5)
                return 6.0;
            if (i <= 7.5)
                return 2.1 * soften + 0.3;
            if (i <= 9.5)
                return 3.4 * soften + 0.6;
            if (i <= 11.5)
                return 9.0;
            if (i <= 12.5)
                return 4.0 * soften + 1.0;
            return kInf;
        }

        /** Cost of b between a and c (three-note rules), b at onset k. */
        double tripleCost (std::size_t k, int a, int b, int c) const
        {
            double cost = 0.0;
            const double in = (b - a) * semis, out = (c - b) * semis;
            const bool stepIn = std::abs (in) > 0.25 && std::abs (in) <= 2.5;
            const bool stepOut = std::abs (out) > 0.25 && std::abs (out) <= 2.5;

            // A non-chord tone is approached and left by step (passing / neighbour), an appoggiatura resolves by step.
            if (! isChordTone (k, b))
            {
                if (onsets[k].strength >= 2)
                    cost += stepOut ? 0.0 : 8.0;
                else if (! (stepIn && stepOut))
                    cost += 6.0;
                else if (! isChordTone (k + 1, c) && onsets[k + 1].strength >= 1)
                    cost += 2.0; // two dissonances in a row
            }

            // A leap is recovered by a step the other way.
            if (std::abs (in) > 4.5)
            {
                if (in * out > 0)
                    cost += std::abs (in) + std::abs (out) > 12.5 ? 8.0 : 2.4;
                else if (! stepOut)
                    cost += 0.7;
            }
            else if (std::abs (in) > 2.5 && std::abs (out) > 2.5 && in * out > 0 && std::abs (in) + std::abs (out) > 12.5)
                cost += 5.0; // two leaps beyond the octave

            // Three times the same note.
            if (a == b && b == c)
                cost += 2.2;

            // The leading tone rises to the tonic when it can.
            if (hasLeadingTone && PitchClass::fromNote (b, n) == leadingTone && ! (PitchClass::fromNote (c, n) == tonic && c > b))
                cost += 0.9;

            // A repeated bar echoes the intervals of its model (tonal sequence).
            if (! echo.empty())
            {
                const int m = onsets[k + 1].model;
                if (m > 0 && echo[static_cast<std::size_t> (m)] != kNoEcho && echo[static_cast<std::size_t> (m - 1)] != kNoEcho
                    && onsets[k].model == m - 1)
                {
                    const int wanted = echo[static_cast<std::size_t> (m)] - echo[static_cast<std::size_t> (m - 1)];
                    const int got = diatonicIndex (c) - diatonicIndex (b);
                    cost += wanted == got ? -1.2 : (std::abs (wanted - got) == 1 ? -0.3 : 0.0);
                }
            }
            return cost;
        }

        static constexpr int kNoEcho = std::numeric_limits<int>::min();
        std::vector<int> echo; // diatonic index of every onset of the previous pass

        std::vector<int> solve() const
        {
            const std::size_t count = onsets.size();
            if (count == 0)
                return {};
            if (count == 1)
            {
                int best = candidates[0].front();
                double bestCost = kInf * 10;
                for (int c : candidates[0])
                    if (const double v = nodeCost (0, c); v < bestCost)
                        bestCost = v, best = c;
                return { best };
            }

            // cost[k][i * size(k) + j]: best path ending with candidate i at k - 1 and j at k.
            std::vector<std::vector<double>> cost (count);
            std::vector<std::vector<int>> back (count);
            std::vector<std::vector<double>> node (count);
            for (std::size_t k = 0; k < count; ++k)
                for (int c : candidates[k])
                    node[k].push_back (nodeCost (k, c));

            {
                const auto& c0 = candidates[0];
                const auto& c1 = candidates[1];
                cost[1].assign (c0.size() * c1.size(), kInf);
                back[1].assign (c0.size() * c1.size(), -1);
                for (std::size_t i = 0; i < c0.size(); ++i)
                    for (std::size_t j = 0; j < c1.size(); ++j)
                        cost[1][i * c1.size() + j] = node[0][i] + node[1][j] + intervalCost (1, c0[i], c1[j]) + parallelCost (1, c0[i], c1[j]);
            }
            for (std::size_t k = 2; k < count; ++k)
            {
                const auto& ca = candidates[k - 2];
                const auto& cb = candidates[k - 1];
                const auto& cc = candidates[k];
                cost[k].assign (cb.size() * cc.size(), kInf);
                back[k].assign (cb.size() * cc.size(), -1);
                for (std::size_t j = 0; j < cb.size(); ++j)
                    for (std::size_t l = 0; l < cc.size(); ++l)
                    {
                        const double edge = intervalCost (k, cb[j], cc[l]) + parallelCost (k, cb[j], cc[l]);
                        if (edge >= kInf || node[k][l] >= kInf)
                            continue;
                        double best = kInf;
                        int bestI = -1;
                        for (std::size_t i = 0; i < ca.size(); ++i)
                        {
                            const double prev = cost[k - 1][i * cb.size() + j];
                            if (prev >= kInf)
                                continue;
                            const double v = prev + tripleCost (k - 1, ca[i], cb[j], cc[l]);
                            if (v < best)
                                best = v, bestI = static_cast<int> (i);
                        }
                        if (bestI >= 0)
                        {
                            cost[k][j * cc.size() + l] = best + edge + node[k][l];
                            back[k][j * cc.size() + l] = bestI;
                        }
                    }
            }

            // Best final pair, then back.
            const auto& cl = candidates[count - 1];
            const auto& cp = candidates[count - 2];
            double best = kInf * 10;
            std::size_t bj = 0, bl = 0;
            for (std::size_t j = 0; j < cp.size(); ++j)
                for (std::size_t l = 0; l < cl.size(); ++l)
                    if (cost[count - 1][j * cl.size() + l] < best)
                        best = cost[count - 1][j * cl.size() + l], bj = j, bl = l;

            std::vector<int> index (count, 0);
            index[count - 1] = static_cast<int> (bl);
            index[count - 2] = static_cast<int> (bj);
            for (std::size_t k = count - 1; k >= 2; --k)
            {
                const int i = back[k][static_cast<std::size_t> (index[k - 1]) * candidates[k].size() + static_cast<std::size_t> (index[k])];
                index[k - 2] = std::max (0, i);
            }
            std::vector<int> notes (count);
            for (std::size_t k = 0; k < count; ++k)
                notes[k] = candidates[k][static_cast<std::size_t> (index[k])];
            return notes;
        }
    };
} // namespace

std::pair<int, int> defaultMelodyRange (int divisions)
{
    return { noteFromMidi (60, divisions), noteFromMidi (81, divisions) };
}

std::vector<GeneratedMelodyNote> generateMelody (const std::vector<MelodyChord>& chords, const Scale& key,
                                                 const TimeSignature& meter, const MelodySettings& settings)
{
    if (chords.empty() || ! meter.isValid())
        return {};

    Writer writer (chords, key, meter, settings);
    if (writer.total() <= 0)
        return {};

    Random random (static_cast<std::uint64_t> (settings.variant) + 1);
    writer.buildOnsets (writer.rhythm (random));
    writer.buildCandidates();

    auto notes = writer.solve();
    if (settings.repeatMotif)
    {
        // Second pass: the repeated bars echo what their model became.
        writer.echo.assign (notes.size(), Writer::kNoEcho);
        for (std::size_t k = 0; k < notes.size(); ++k)
            writer.echo[k] = writer.diatonicIndex (notes[k]);
        notes = writer.solve();
    }

    std::vector<GeneratedMelodyNote> out;
    for (std::size_t k = 0; k < notes.size(); ++k)
    {
        const auto& o = writer.onsets[k];
        GeneratedMelodyNote g;
        g.note = notes[k];
        g.chordIndex = o.chord;
        g.start = o.start - writer.chordStarts[static_cast<std::size_t> (o.chord)];
        g.length = o.length;
        g.chordTone = writer.isChordTone (k, notes[k]);
        out.push_back (g);
    }
    return out;
}

MelodyStats melodyStats (const std::vector<GeneratedMelodyNote>& melody, int divisions)
{
    MelodyStats s;
    s.notes = static_cast<int> (melody.size());
    if (melody.empty())
        return s;
    int lo = melody.front().note, hi = lo, tones = 0, steps = 0;
    s.climax = 0;
    for (std::size_t i = 0; i < melody.size(); ++i)
    {
        const auto& m = melody[i];
        lo = std::min (lo, m.note);
        if (m.note > hi)
            hi = m.note, s.climax = static_cast<int> (i);
        tones += m.chordTone ? 1 : 0;
        if (i > 0 && std::abs (m.note - melody[i - 1].note) * 12.0 / std::max (1, divisions) <= 2.5)
            ++steps;
    }
    s.ambitusSteps = hi - lo;
    s.chordToneShare = static_cast<double> (tones) / melody.size();
    s.stepShare = melody.size() > 1 ? static_cast<double> (steps) / (melody.size() - 1) : 0.0;
    return s;
}

} // namespace mbox::theory
