#include "mbox/theory/LineWriter.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>

namespace mbox::theory
{

namespace
{
    constexpr double kInf = 1.0e9;

    int floorDiv (int a, int b) noexcept { return a >= 0 ? a / b : -((-a + b - 1) / b); }
    int modN (int a, int n) noexcept     { return ((a % n) + n) % n; }

    /** A 12-TET MIDI note mapped to the closest note of an N-division tuning (same octave numbering). */
    int noteFromMidi (int midi, int divisions) noexcept
    {
        const int octave = floorDiv (midi, 12);
        return octave * divisions + edo::fromSemitones (midi - octave * 12, divisions);
    }

    /** One rhythmic position of the line. */
    struct Slot
    {
        int chord = 0;
        int beat = 0;            // from the chord start
        int beats = 1;
        int absoluteBeat = 0;    // from the start of the progression
        bool strong = false;     // first slot of its chord
        bool lastOfChord = false;
        int refLow = -1, refTop = -1; // outer voices sounding with the slot (-1 = none)
    };

    struct Candidate
    {
        int note = 0;
        int toneIndex = -1;      // chord tone index (0 = root, 1 = third...), -1 = non-chord tone
        bool chromatic = false;  // chromatic approach note
    };

    struct ChordInfo
    {
        std::vector<PitchClass> tones; // root first
        int seventhIndex = -1;         // index of the seventh in tones, -1 if none
        PitchClass voicingBass;
        bool hasVoicing = false;
        int lowest = -1, highest = -1; // voicing outer notes

        int toneIndexOf (PitchClass pc) const noexcept
        {
            for (std::size_t i = 0; i < tones.size(); ++i)
                if (tones[i] == pc)
                    return static_cast<int> (i);
            return -1;
        }
    };

    std::uint32_t hash (std::uint32_t x) noexcept
    {
        x ^= x >> 16; x *= 0x7feb352dU;
        x ^= x >> 15; x *= 0x846ca68bU;
        x ^= x >> 16;
        return x;
    }

    class Writer
    {
    public:
        Writer (const std::vector<LineChord>& c, const Scale& k, const LineSettings& s, const std::vector<LineNote>& a)
            : chords (c), key (k), settings (s), against (a), n (k.divisions()), bass (s.role == LineRole::bass)
        {
            semitone = std::max (1, edo::fromSemitones (1, n));
            fifth = edo::fifth (n);

            const auto range = (s.low == 0 && s.high == 0) ? defaultLineRange (s.role, n) : std::pair { s.low, s.high };
            low = std::min (range.first, range.second);
            high = std::max (range.first, range.second);
            centre = 0.5 * (low + high);

            // Leading tone: a semitone under the tonic, when the key has it (major, harmonic / melodic minor).
            const auto lt = key.tonic().transposed (-semitone);
            if (key.contains (lt))
                leadingTone = lt;
        }

        std::vector<LineNote> run()
        {
            if (chords.empty())
                return {};
            buildChordInfo();
            buildSlots();
            buildCandidates();
            return solve();
        }

    private:
        const std::vector<LineChord>& chords;
        const Scale& key;
        const LineSettings& settings;
        const std::vector<LineNote>& against;
        const int n;
        const bool bass;
        int semitone = 1, fifth = 7, low = 0, high = 0;
        double centre = 0.0;
        std::optional<PitchClass> leadingTone;

        std::vector<ChordInfo> info;
        std::vector<Slot> slots;
        std::vector<std::vector<Candidate>> candidates;

        double cents (int steps) const noexcept { return 1200.0 * steps / n; }
        PitchClass pcOf (int note) const noexcept { return PitchClass::fromNote (note, n); }
        bool isStep (int interval) const noexcept { const double c = std::abs (cents (interval)); return c > 0.0 && c <= 250.0; }

        void buildChordInfo()
        {
            for (const auto& lc : chords)
            {
                const Chord chord = lc.chord.divisions() == n ? lc.chord : Chord (lc.chord.root().convertedTo (n), lc.chord.quality());
                ChordInfo ci;
                for (const int s : chord.steps())
                    ci.tones.push_back (chord.root().transposed (s));

                const auto& q = chord.quality();
                if (ci.tones.size() >= 4 && &q != &theory::chords::major6 && &q != &theory::chords::minor6)
                    ci.seventhIndex = 3;

                if (! lc.notes.empty())
                {
                    ci.hasVoicing = true;
                    ci.lowest = lc.notes.front();
                    ci.highest = lc.notes.back();
                    ci.voicingBass = pcOf (lc.notes.front());
                }
                else
                {
                    ci.voicingBass = chord.root();
                }
                info.push_back (std::move (ci));
            }
        }

        // Note of `against` sounding at an absolute beat, -1 if none.
        int againstAt (int absoluteBeat, const std::vector<int>& chordStarts) const
        {
            for (const auto& a : against)
            {
                if (a.chordIndex < 0 || a.chordIndex >= static_cast<int> (chordStarts.size()))
                    continue;
                const int start = chordStarts[static_cast<std::size_t> (a.chordIndex)] + a.beat;
                if (absoluteBeat >= start && absoluteBeat < start + a.beats)
                    return a.note;
            }
            return -1;
        }

        void buildSlots()
        {
            const int step = settings.rhythm == LineRhythm::quarters ? 1 : settings.rhythm == LineRhythm::halves ? 2 : 1 << 20;

            std::vector<int> chordStarts;
            int start = 0;
            for (const auto& c : chords)
            {
                chordStarts.push_back (start);
                start += std::max (1, c.beats);
            }

            for (std::size_t i = 0; i < chords.size(); ++i)
            {
                const int beats = std::max (1, chords[i].beats);
                const auto& ci = info[i];
                for (int pos = 0; pos < beats;)
                {
                    Slot s;
                    s.chord = static_cast<int> (i);
                    s.beat = pos;
                    s.beats = std::min (step, beats - pos);
                    s.absoluteBeat = chordStarts[i] + pos;
                    s.strong = pos == 0;
                    pos += s.beats;
                    s.lastOfChord = pos >= beats;

                    const int other = againstAt (s.absoluteBeat, chordStarts);
                    if (bass)
                    {
                        s.refTop = ci.hasVoicing ? ci.highest : -1;
                        s.refLow = other; // a counter-melody written first
                    }
                    else
                    {
                        s.refLow = other >= 0 ? other : (ci.hasVoicing ? ci.lowest : -1);
                        s.refTop = ci.hasVoicing ? ci.highest : -1;
                    }
                    slots.push_back (s);
                }
            }
        }

        void buildCandidates()
        {
            const auto scale = key.pitchClasses();
            for (std::size_t k = 0; k < slots.size(); ++k)
            {
                const auto& s = slots[k];
                const auto& ci = info[static_cast<std::size_t> (s.chord)];
                const ChordInfo* next = s.lastOfChord && s.chord + 1 < static_cast<int> (info.size())
                                          ? &info[static_cast<std::size_t> (s.chord + 1)] : nullptr;

                std::vector<Candidate> list;
                for (int note = low; note <= high; ++note)
                {
                    const auto pc = pcOf (note);
                    if (const int t = ci.toneIndexOf (pc); t >= 0)
                        list.push_back ({ note, t, false });
                    else if (! s.strong && scale.contains (pc))
                        list.push_back ({ note, -1, false });
                    else if (! s.strong && s.beats == 1 && next != nullptr
                             && (next->toneIndexOf (pc.transposed (semitone)) >= 0 || next->toneIndexOf (pc.transposed (-semitone)) >= 0))
                        list.push_back ({ note, -1, true });
                }
                candidates.push_back (std::move (list));
            }
        }

        // -- Costs ---------------------------------------------------------------

        double noise (std::size_t k, int note) const noexcept
        {
            if (settings.variant == 0)
                return 0.0;
            const auto h = hash (static_cast<std::uint32_t> (settings.variant) * 0x9e3779b9U
                                 ^ hash (static_cast<std::uint32_t> (k) * 131U + static_cast<std::uint32_t> (note + 1000)));
            return 2.2 * static_cast<double> (h % 10000U) / 10000.0;
        }

        /** Cost of a note on its own: chord tone choice, register, crossing the voicing. */
        double nodeCost (std::size_t k, const Candidate& c) const
        {
            const auto& s = slots[k];
            const auto& ci = info[static_cast<std::size_t> (s.chord)];
            const auto pc = pcOf (c.note);
            double cost = 0.0;

            if (s.strong)
            {
                if (bass)
                {
                    if (pc == ci.voicingBass)        cost += 0.0;
                    else if (c.toneIndex == 0)       cost += 1.5;
                    else if (c.toneIndex == 2)       cost += 4.0; // 6/4 chords are for cadences
                    else                             cost += 3.0;
                }
                else
                {
                    switch (c.toneIndex)
                    {
                        case 1:  cost += 0.0; break;                         // third
                        case 2:  cost += 0.8; break;                         // fifth
                        case 0:  cost += 1.0; break;                         // root
                        default: cost += c.toneIndex == ci.seventhIndex ? 0.2 : 0.5; break;
                    }
                    if (s.refLow >= 0 && pc == pcOf (s.refLow) && c.toneIndex != 0)
                        cost += 1.0; // doubling the bass of an inversion
                }
                if (leadingTone && pc == *leadingTone && s.refLow >= 0 && pcOf (s.refLow) == pc)
                    cost += 3.0; // never double the leading tone
            }
            else if (c.toneIndex >= 0)
            {
                cost += 0.2;
            }

            // Register: stay near the middle of the range.
            cost += 0.03 * std::abs (1200.0 * (c.note - centre) / n) / 100.0;

            // Bass under the voicing, counter-melody above it.
            if (ci.hasVoicing)
            {
                if (bass && c.note > ci.lowest)
                    cost += 2.0 + 0.2 * cents (c.note - ci.lowest) / 100.0;
                if (! bass && c.note < ci.highest)
                    cost += 2.0 + 0.2 * cents (ci.highest - c.note) / 100.0;
            }

            return cost + noise (k, c.note);
        }

        double leapCost (double c) const noexcept
        {
            // c: absolute interval in cents
            if (c > 1250.0) return kInf;
            if (c > 1150.0) return bass ? 1.2 : 3.5; // octave
            if (c > 950.0)  return 9.0;               // seventh
            if (c > 750.0)  return bass ? 2.5 : 3.5;  // sixth
            if (c > 650.0)  return bass ? 0.8 : 2.2;  // fifth
            if (c > 550.0)  return 7.0;               // tritone
            if (c > 450.0)  return bass ? 0.8 : 1.8;  // fourth
            if (c > 250.0)  return 0.8;               // third
            return bass ? 0.3 : 0.0;                  // step
        }

        bool perfect (int a, int b) const noexcept
        {
            const int iv = modN (std::abs (a - b), n);
            return iv == 0 || iv == fifth;
        }

        /** Cost of moving b -> c (slots k-1 -> k), with a the note before b (or nullptr). */
        double transitionCost (std::size_t k, const Candidate* a, const Candidate& b, const Candidate& c) const
        {
            const auto& sb = slots[k - 1];
            const auto& sc = slots[k];
            const int d = c.note - b.note;
            const double ad = std::abs (cents (d));
            double cost = 0.0;

            // -- Melody -----------------------------------------------------------
            if (d == 0)
                cost += sc.strong ? (bass ? 1.0 : 1.5) : (bass ? 2.5 : 3.0);
            else
                cost += leapCost (ad);
            if (cost >= kInf)
                return kInf;

            // Non-chord tones: left by step (chromatic: by semitone into a chord tone).
            if (b.toneIndex < 0)
            {
                if (b.chromatic)
                {
                    if (std::abs (d) != semitone || ! sc.strong)
                        return kInf;
                    cost += bass ? 0.6 : 2.5;
                }
                else
                {
                    if (! isStep (d))
                        return kInf;
                    if (a != nullptr)
                    {
                        const int prev = b.note - a->note;
                        if (! isStep (prev))
                            return kInf; // approached by step too
                        if (c.toneIndex < 0)
                            cost += 0.5; // two non-chord tones in a row
                        cost += (prev > 0) == (d > 0) ? 0.6 : (bass ? 1.5 : 1.3); // passing : neighbour
                    }
                    cost += 0.4 * (sb.beats - 1); // a long dissonance is heard as one
                }
            }

            if (a != nullptr)
            {
                const int prev = b.note - a->note;
                const double aprev = std::abs (cents (prev));
                if (aprev > 450.0 && d != 0)
                {
                    const bool back = (prev > 0) != (d > 0);
                    if (! back)
                        cost += bass ? 1.0 : 3.0;
                    else if (! isStep (d))
                        cost += bass ? 0.2 : 0.5;
                    if (! back && aprev + ad > 1250.0)
                        cost += 6.0;
                }
                if (prev == 0 && d == 0)
                    cost += 3.0; // three times the same note
                else if (prev != 0 && c.note == a->note && ! sc.strong && b.toneIndex >= 0)
                    cost += bass ? 0.5 : 1.0; // back and forth between two chord tones
            }

            // -- Tendency tones across a chord change -------------------------------
            if (sc.strong && sb.chord != sc.chord)
            {
                const auto& from = info[static_cast<std::size_t> (sb.chord)];
                const auto& to = info[static_cast<std::size_t> (sc.chord)];
                if (b.toneIndex >= 0 && b.toneIndex == from.seventhIndex)
                {
                    // The seventh resolves down by step (or is held as a common tone).
                    if (! (d < 0 && isStep (d)) && ! (d == 0 && to.toneIndexOf (pcOf (b.note)) >= 0))
                        cost += bass ? 1.5 : 2.5;
                }
                if (leadingTone && pcOf (b.note) == *leadingTone && b.toneIndex >= 0
                    && to.toneIndexOf (key.tonic()) >= 0 && to.toneIndexOf (*leadingTone) < 0)
                {
                    if (! (d > 0 && pcOf (c.note) == key.tonic() && isStep (d)))
                        cost += 2.5;
                }
            }

            // -- Against the outer voices -------------------------------------------
            auto versus = [&] (int rb, int rc, bool main)
            {
                if (rb < 0 || rc < 0)
                    return;
                const int rd = rc - rb;
                const bool lineMoves = d != 0, refMoves = rd != 0;
                if (perfect (b.note, rb) && perfect (c.note, rc) && lineMoves && refMoves
                    && modN (std::abs (b.note - rb), n) == modN (std::abs (c.note - rc), n))
                    cost += (d > 0) == (rd > 0) ? 40.0 : 6.0; // parallel / contrary fifths or octaves
                else if (perfect (c.note, rc) && lineMoves && refMoves && (d > 0) == (rd > 0) && ! isStep (d))
                    cost += 3.0; // hidden fifth / octave
                if (c.note == rc && lineMoves)
                    cost += 2.0; // moving into a unison

                if (main && lineMoves && refMoves)
                    cost += (d > 0) == (rd > 0) ? 1.0 : 0.0;
                else if (main && lineMoves != refMoves)
                    cost += 0.3; // oblique
            };
            if (bass)
            {
                versus (sb.refTop, sc.refTop, true);
                versus (sb.refLow, sc.refLow, false);
            }
            else
            {
                versus (sb.refLow, sc.refLow, true);
                versus (sb.refTop, sc.refTop, false);
            }

            return cost;
        }

        double finalCost (const Candidate& c, const Candidate* b) const
        {
            if (c.toneIndex < 0)
                return kInf;
            // Look at the last strong slot: if the line ends on weak beats, judge the last note anyway.
            const auto& ci = info.back();
            const auto pc = pcOf (c.note);
            double cost = 0.0;
            if (bass)
                cost += pc == ci.tones.front() ? 0.0 : 4.0;
            else
            {
                cost += (c.toneIndex == 0 || c.toneIndex == 1) ? 0.0 : 2.0;
                if (b != nullptr && ! isStep (c.note - b->note))
                    cost += 1.5;
            }
            return cost;
        }

        std::vector<LineNote> solve()
        {
            const std::size_t count = slots.size();
            for (const auto& list : candidates)
                if (list.empty())
                    return {};

            // dp[k][i * |C_k| + j]: best cost of a line ending with C_{k-1}[i], C_k[j].
            std::vector<std::vector<double>> dp (count);
            std::vector<std::vector<int>> from (count);

            const auto& c0 = candidates[0];
            std::vector<double> first (c0.size());
            for (std::size_t j = 0; j < c0.size(); ++j)
                first[j] = nodeCost (0, c0[j]);

            if (count == 1)
            {
                std::size_t best = 0;
                double bestCost = kInf * 2;
                for (std::size_t j = 0; j < c0.size(); ++j)
                    if (const double v = first[j] + finalCost (c0[j], nullptr); v < bestCost)
                    {
                        bestCost = v;
                        best = j;
                    }
                return { toLineNote (0, c0[best]) };
            }

            for (std::size_t k = 1; k < count; ++k)
            {
                const auto& prev = candidates[k - 1];
                const auto& cur = candidates[k];
                dp[k].assign (prev.size() * cur.size(), kInf);
                from[k].assign (prev.size() * cur.size(), -1);

                std::vector<double> node (cur.size());
                for (std::size_t j = 0; j < cur.size(); ++j)
                    node[j] = nodeCost (k, cur[j]);

                for (std::size_t i = 0; i < prev.size(); ++i)
                    for (std::size_t j = 0; j < cur.size(); ++j)
                    {
                        double best = kInf;
                        int bestH = -1;
                        if (k == 1)
                        {
                            const double t = transitionCost (1, nullptr, prev[i], cur[j]);
                            if (t < kInf)
                                best = first[i] + t;
                        }
                        else
                        {
                            const auto& pp = candidates[k - 2];
                            for (std::size_t h = 0; h < pp.size(); ++h)
                            {
                                const double base = dp[k - 1][h * prev.size() + i];
                                if (base >= kInf)
                                    continue;
                                const double t = transitionCost (k, &pp[h], prev[i], cur[j]);
                                if (t >= kInf)
                                    continue;
                                if (base + t < best)
                                {
                                    best = base + t;
                                    bestH = static_cast<int> (h);
                                }
                            }
                        }
                        if (best < kInf)
                        {
                            dp[k][i * cur.size() + j] = best + node[j];
                            from[k][i * cur.size() + j] = bestH;
                        }
                    }
            }

            const auto& last = candidates[count - 1];
            const auto& beforeLast = candidates[count - 2];
            double bestCost = kInf;
            std::size_t bi = 0, bj = 0;
            for (std::size_t i = 0; i < beforeLast.size(); ++i)
                for (std::size_t j = 0; j < last.size(); ++j)
                {
                    const double base = dp[count - 1][i * last.size() + j];
                    if (base >= kInf)
                        continue;
                    const double v = base + finalCost (last[j], &beforeLast[i]);
                    if (v < bestCost)
                    {
                        bestCost = v;
                        bi = i;
                        bj = j;
                    }
                }
            if (bestCost >= kInf)
                return {};

            std::vector<std::size_t> picks (count);
            picks[count - 1] = bj;
            picks[count - 2] = bi;
            for (std::size_t k = count - 1; k >= 2; --k)
            {
                const int h = from[k][picks[k - 1] * candidates[k].size() + picks[k]];
                if (h < 0)
                    return {};
                picks[k - 2] = static_cast<std::size_t> (h);
            }

            std::vector<LineNote> line;
            for (std::size_t k = 0; k < count; ++k)
                line.push_back (toLineNote (k, candidates[k][picks[k]]));
            return line;
        }

        LineNote toLineNote (std::size_t k, const Candidate& c) const
        {
            const auto& s = slots[k];
            return { c.note, s.chord, s.beat, s.beats, c.toneIndex >= 0 };
        }
    };
} // namespace

std::pair<int, int> defaultLineRange (LineRole role, int divisions)
{
    return role == LineRole::bass ? std::pair { noteFromMidi (36, divisions), noteFromMidi (55, divisions) }  // C2-G3
                                  : std::pair { noteFromMidi (65, divisions), noteFromMidi (86, divisions) }; // F4-D6
}

std::vector<LineNote> writeLine (const std::vector<LineChord>& chords, const Scale& key,
                                 const LineSettings& settings, const std::vector<LineNote>& against)
{
    return Writer (chords, key, settings, against).run();
}

} // namespace mbox::theory
