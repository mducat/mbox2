#include "mbox/theory/Reharmonization.h"
#include "mbox/i18n/Translation.h"

#include "mbox/theory/Progressions.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>

namespace mbox::theory
{

namespace
{
    using Style = HarmonizationStyle;

    constexpr double kEps = 1.0e-6;

    // -- Melody slots ----------------------------------------------------------

    /** A melody note as heard by one slot: 12-TET pitch class, length inside the slot, metric weight. */
    struct SlotNote
    {
        int pc = 0;
        double length = 0.0;
        double weight = 1.0;
        bool shortAndWeak = false; // passing / neighbour note candidate
    };

    struct Slot
    {
        double start = 0.0, beats = 4.0;
        std::vector<SlotNote> notes;
        double totalWeight = 0.0;

        bool hasMelody() const noexcept { return totalWeight > kEps; }
    };

    int pitchClass12 (int note, int divisions)
    {
        const int n = clampDivisions (divisions);
        return PitchClass (modN (note, n), n).convertedTo (kDefaultDivisions).value();
    }

    double metricWeight (double onset, double slotStart, bool tiedIn)
    {
        if (std::abs (onset - slotStart) < kEps)
            return tiedIn ? 1.2 : 1.5;
        const double nearest = std::round (onset);
        if (std::abs (onset - nearest) > kEps)
            return 0.6; // off the beat
        const int beat = static_cast<int> (nearest);
        if (modN (beat, 4) == 0) return 1.3;
        if (modN (beat, 2) == 0) return 1.1;
        return 1.0;
    }

    double melodyEnd (const std::vector<MelodyNote>& melody)
    {
        double end = 0.0;
        for (const auto& m : melody)
            end = std::max (end, m.end());
        return end;
    }

    Slot makeSlot (const std::vector<MelodyNote>& melody, int divisions, double start, double beats)
    {
        Slot slot { start, beats, {}, 0.0 };
        const double end = start + beats;
        for (const auto& m : melody)
        {
            const double from = std::max (start, m.start);
            const double to = std::min (end, m.end());
            if (to - from <= kEps)
                continue;
            const bool tiedIn = m.start < start - kEps;
            SlotNote sn;
            sn.pc = pitchClass12 (m.note, divisions);
            sn.length = to - from;
            sn.weight = metricWeight (from, start, tiedIn);
            sn.shortAndWeak = sn.length <= 0.5 + kEps && sn.weight <= 1.0 + kEps;
            slot.totalWeight += sn.length * sn.weight;
            slot.notes.push_back (sn);
        }
        return slot;
    }

    std::vector<Slot> makeSlots (const std::vector<MelodyNote>& melody, const HarmonizerOptions& options)
    {
        const double step = std::max (0.25, options.chordBeats);
        const double end = melodyEnd (melody);
        const int count = std::max (1, static_cast<int> (std::ceil (end / step - kEps)));
        std::vector<Slot> slots;
        for (int i = 0; i < count; ++i)
            slots.push_back (makeSlot (melody, options.divisions, step * i, step));
        return slots;
    }

    // -- Chords ----------------------------------------------------------------

    bool isSecondary (const RomanChord& c) noexcept { return c.targetDegree.has_value(); }

    bool hasInterval (const ChordQuality& q, int semitones)
    {
        return std::find (q.intervals.begin(), q.intervals.end(), semitones) != q.intervals.end();
    }

    bool isTonicChord (const RomanChord& c)
    {
        return c.degree == 0 && c.alteration == 0 && ! isSecondary (c) && c.origin != ChordOrigin::Cadential;
    }

    bool isPrimary (const RomanChord& c)
    {
        if (c.origin != ChordOrigin::Diatonic || c.alteration != 0)
            return false;
        if (c.degree == 4)
            return hasInterval (c.chord.quality(), 4); // the major V, not the natural-minor v
        return c.degree == 0 || c.degree == 3;
    }

    bool isSeventh (const RomanChord& c) { return c.size() >= 4; }

    std::vector<RomanChord> candidates (const Key& key, Style style)
    {
        HarmonyOptions opts;
        opts.chromaticChords = false;
        opts.cadentialSixFour = false;
        auto all = chordsInKey (key, opts);

        std::erase_if (all, [style] (const RomanChord& c)
        {
            if (c.special != RomanChord::Special::None || c.origin == ChordOrigin::Cadential || c.origin == ChordOrigin::Chromatic)
                return true;
            switch (style)
            {
                case Style::Simple:     return isSeventh (c) || c.origin != ChordOrigin::Diatonic;
                case Style::Functional: return c.origin != ChordOrigin::Diatonic;
                case Style::Secondary:  return c.origin != ChordOrigin::Diatonic && c.origin != ChordOrigin::Secondary;
                case Style::Modal:      return c.origin != ChordOrigin::Diatonic && c.origin != ChordOrigin::Borrowed;
                case Style::Jazz:       return ! isSeventh (c);
            }
            return true;
        });

        // The same chord can be generated twice (e.g. from two scales): keep the first.
        std::vector<RomanChord> unique;
        for (const auto& c : all)
            if (std::none_of (unique.begin(), unique.end(), [&] (const RomanChord& u)
                              { return u.chord == c.chord && u.targetDegree == c.targetDegree && u.origin == c.origin; }))
                unique.push_back (c);
        return unique;
    }

    /** How well one melody pitch class sits on the chord: 1 = chord tone, 0..1 = tension, < 0 = foreign. */
    double noteValue (const RomanChord& rc, int pc, bool tensions)
    {
        const auto& q = rc.chord.quality();
        const int iv = mod12 (pc - rc.chord.root().value());
        if (hasInterval (q, iv))
            return 1.0;

        const bool majorThird = hasInterval (q, 4);
        const bool minorThird = hasInterval (q, 3) && ! majorThird;
        const bool dominant = &q == &chords::dominant7;
        const bool diminished = hasInterval (q, 6) && ! hasInterval (q, 7);

        if (tensions)
        {
            if (iv == 2 && ! diminished) return 0.75;                         // 9
            if (iv == 5 && minorThird) return 0.75;                           // 11 on a minor chord
            if (iv == 9 && (majorThird || minorThird) && ! diminished) return 0.55; // 13
            if (iv == 6 && majorThird) return 0.5;                            // #11
            if (dominant && (iv == 1 || iv == 3 || iv == 8)) return 0.5;      // b9, #9, b13
        }

        // A semitone above a chord tone ("avoid note"): the 4th over a major chord, b9 over the root...
        for (const int t : q.intervals)
            if (mod12 (iv - t) == 1)
                return -1.0;
        return -0.6;
    }

    struct SlotFit
    {
        double score = 0.0; // -4..4
        double fit = 1.0;   // 0..1
    };

    SlotFit slotFit (const RomanChord& rc, const Slot& slot, bool tensions)
    {
        if (! slot.hasMelody())
            return {};
        double sum = 0.0, good = 0.0;
        for (const auto& n : slot.notes)
        {
            const double w = n.length * n.weight;
            double v = noteValue (rc, n.pc, tensions);
            if (v > 0.0)
                good += w;
            else if (n.shortAndWeak)
                v *= 0.35; // passing and neighbour notes are fine between chord tones
            sum += w * v;
        }
        return { 4.0 * sum / slot.totalWeight, good / slot.totalWeight };
    }

    double stylePrior (const RomanChord& c, Style style)
    {
        const bool diatonic = c.origin == ChordOrigin::Diatonic;
        const bool majorKey = c.key.mode == Mode::Major;
        double p = 0.0;

        if (style == Style::Simple)
        {
            if (isPrimary (c)) p += 0.8;
            else if (diatonic && (c.degree == 1 || c.degree == 5)) p += 0.2;
            else if (c.degree == 2) p -= 0.4;
            else if (c.degree == 6) p -= majorKey ? 0.8 : 0.3;
            else if (c.degree == 4) p -= 0.6; // natural-minor v
            return p;
        }

        if (style == Style::Jazz)
        {
            if (diatonic && c.alteration == 0 && (c.degree == 1 || c.degree == 4)) p += 0.4; // ii7, V7
            if (diatonic && c.degree == 0) p += 0.3;
            if (isSecondary (c)) p += 0.2;
            if (c.origin == ChordOrigin::Borrowed) p += 0.1;
            return p;
        }

        // Functional basis, shared by the secondary-dominant and modal styles.
        if (isPrimary (c)) p += 0.4;
        else if (diatonic && c.degree == 1) p += 0.3;
        else if (diatonic && c.degree == 5) p += 0.1;
        else if (diatonic && c.degree == 2) p -= 0.3;
        else if (diatonic && c.degree == 6) p -= 0.4;
        else if (diatonic && c.degree == 4) p -= 0.5; // natural-minor v

        if (isSeventh (c) && diatonic)
        {
            if (c.degree == 4 || c.degree == 6) p += 0.3;
            else if (c.degree == 1) p += 0.2;
            else if (c.degree == 0 || c.degree == 3) p -= 0.4;
            else p -= 0.1;
        }

        if (style == Style::Secondary && isSecondary (c)) p += 0.5;
        if (style == Style::Modal && c.origin == ChordOrigin::Borrowed) p += 0.7;
        return p;
    }

    double transitionScore (const RomanChord& from, const RomanChord& to, bool toHasMelody, Style style)
    {
        const bool same = from.chord == to.chord && from.targetDegree == to.targetDegree;
        if (same)
            return (isSecondary (from) ? -4.0 : 0.0) + (toHasMelody ? -1.0 : 0.3);

        double s = 0.0;
        if (from.chord.root() == to.chord.root() && ! isSecondary (from))
            s -= 0.6; // I -> IM7: hardly a change

        const auto motion = motionStrength (from, to);
        if (! motion)
            s -= 1.3;
        else if (*motion == MotionStrength::Strong)
            s += (style == Style::Functional || style == Style::Jazz) ? 1.9 : 1.5;
        else if (*motion == MotionStrength::Common)
            s += 0.7;
        else
            s += 0.4;

        // An applied chord that does not go to its target is not applied.
        if (isSecondary (from) && motion != MotionStrength::Strong)
            s -= 4.0;
        return s;
    }

    double startScore (const RomanChord& c)
    {
        if (isSecondary (c))
            return -2.0;
        double s = c.function == HarmonicFunction::Tonic ? 0.8 : 0.0;
        if (isTonicChord (c))
            s += 1.2;
        return s;
    }

    double endScore (const RomanChord& c, bool endOnTonic)
    {
        if (isSecondary (c))
            return -5.0;
        if (! endOnTonic)
            return c.function == HarmonicFunction::Tonic ? 0.5 : 0.0;
        return isTonicChord (c) ? 4.0 : -1.5;
    }

    // -- Search ----------------------------------------------------------------

    struct Path
    {
        std::vector<int> states;
        double score = 0.0;
    };

    /** The `k` best chord sequences (k-best Viterbi: k partial paths per chord and slot). */
    std::vector<Path> bestPaths (const std::vector<RomanChord>& chords, const std::vector<Slot>& slots,
                                 Style style, bool endOnTonic, int k)
    {
        const int numStates = static_cast<int> (chords.size());
        const int numSlots = static_cast<int> (slots.size());
        if (numStates == 0 || numSlots == 0)
            return {};

        const bool tensions = style == Style::Jazz;
        std::vector<std::vector<double>> unary (static_cast<std::size_t> (numSlots), std::vector<double> (static_cast<std::size_t> (numStates)));
        for (int t = 0; t < numSlots; ++t)
            for (int s = 0; s < numStates; ++s)
                unary[(std::size_t) t][(std::size_t) s] = slotFit (chords[(std::size_t) s], slots[(std::size_t) t], tensions).score
                                                         + stylePrior (chords[(std::size_t) s], style);

        std::array<std::vector<double>, 2> trans; // [toHasMelody]
        for (int m = 0; m < 2; ++m)
        {
            trans[(std::size_t) m].resize ((std::size_t) (numStates * numStates));
            for (int a = 0; a < numStates; ++a)
                for (int b = 0; b < numStates; ++b)
                    trans[(std::size_t) m][(std::size_t) (a * numStates + b)] = transitionScore (chords[(std::size_t) a], chords[(std::size_t) b], m == 1, style);
        }

        struct Entry
        {
            double score;
            int prevState, prevRank;
        };
        std::vector<std::vector<std::vector<Entry>>> table ((std::size_t) numSlots, std::vector<std::vector<Entry>> ((std::size_t) numStates));

        for (int s = 0; s < numStates; ++s)
        {
            double score = unary[0][(std::size_t) s] + startScore (chords[(std::size_t) s]);
            if (numSlots == 1)
                score += endScore (chords[(std::size_t) s], endOnTonic);
            table[0][(std::size_t) s].push_back ({ score, -1, -1 });
        }

        auto byScore = [] (const Entry& a, const Entry& b) { return a.score > b.score; };

        for (int t = 1; t < numSlots; ++t)
        {
            const auto& tr = trans[slots[(std::size_t) t].hasMelody() ? 1 : 0];
            const bool last = t == numSlots - 1;
            for (int s = 0; s < numStates; ++s)
            {
                std::vector<Entry> options;
                for (int p = 0; p < numStates; ++p)
                {
                    const auto& prev = table[(std::size_t) t - 1][(std::size_t) p];
                    for (int r = 0; r < static_cast<int> (prev.size()); ++r)
                        options.push_back ({ prev[(std::size_t) r].score + tr[(std::size_t) (p * numStates + s)], p, r });
                }
                const int keep = std::min (k, static_cast<int> (options.size()));
                std::partial_sort (options.begin(), options.begin() + keep, options.end(), byScore);
                options.resize ((std::size_t) keep);
                const double add = unary[(std::size_t) t][(std::size_t) s] + (last ? endScore (chords[(std::size_t) s], endOnTonic) : 0.0);
                for (auto& o : options)
                    o.score += add;
                table[(std::size_t) t][(std::size_t) s] = std::move (options);
            }
        }

        // Best endings over every final chord.
        struct End { double score; int state, rank; };
        std::vector<End> ends;
        for (int s = 0; s < numStates; ++s)
        {
            const auto& list = table[(std::size_t) numSlots - 1][(std::size_t) s];
            for (int r = 0; r < static_cast<int> (list.size()); ++r)
                ends.push_back ({ list[(std::size_t) r].score, s, r });
        }
        std::sort (ends.begin(), ends.end(), [] (const End& a, const End& b) { return a.score > b.score; });
        if (static_cast<int> (ends.size()) > k)
            ends.resize ((std::size_t) k);

        std::vector<Path> paths;
        for (const auto& e : ends)
        {
            Path path;
            path.score = e.score;
            path.states.resize ((std::size_t) numSlots);
            int s = e.state, r = e.rank;
            for (int t = numSlots - 1; t >= 0; --t)
            {
                path.states[(std::size_t) t] = s;
                const auto& entry = table[(std::size_t) t][(std::size_t) s][(std::size_t) r];
                s = entry.prevState;
                r = entry.prevRank;
            }
            paths.push_back (std::move (path));
        }
        return paths;
    }

    /** Jazz: the 9th or 11th that the melody holds over the chord, if the extended chord has it. */
    Extension extensionFor (const RomanChord& rc, const Slot& slot)
    {
        double ninth = 0.0, eleventh = 0.0;
        for (const auto& n : slot.notes)
        {
            const double v = noteValue (rc, n.pc, true);
            if (v <= 0.0 || v >= 1.0)
                continue;
            const int iv = mod12 (n.pc - rc.chord.root().value());
            if (iv == 1 || iv == 2 || iv == 3) ninth += n.length * n.weight;
            if (iv == 5 || iv == 6) eleventh += n.length * n.weight;
        }

        auto holds = [&] (Extension e, std::initializer_list<int> wanted)
        {
            const auto x = extendChord (rc, e);
            if (! x)
                return false;
            for (const auto& n : slot.notes)
            {
                const int iv = mod12 (n.pc - rc.chord.root().value());
                if (std::find (wanted.begin(), wanted.end(), iv) == wanted.end())
                    continue;
                if (std::any_of (x->intervals.begin(), x->intervals.end(), [iv] (int i) { return mod12 (i) == iv; }))
                    return true;
            }
            return false;
        };

        if (eleventh > 0.0 && eleventh >= ninth && holds (Extension::Eleventh, { 5, 6 }))
            return Extension::Eleventh;
        if (ninth > 0.0 && holds (Extension::Ninth, { 1, 2, 3 }))
            return Extension::Ninth;
        return Extension::None;
    }

    HarmonizedChord makeChord (const RomanChord& rc, const Slot& slot, Style style)
    {
        HarmonizedChord hc { rc, Extension::None, slot.start, slot.beats, {}, {}, 1.0 };
        hc.start = slot.start;
        hc.beats = slot.beats;
        hc.fit = slotFit (rc, slot, style == Style::Jazz).fit;
        hc.extension = style == Style::Jazz ? extensionFor (rc, slot) : Extension::None;
        if (const auto x = extendChord (rc, hc.extension))
        {
            hc.numeral = x->numeral;
            hc.symbol = x->symbol;
        }
        else
        {
            hc.numeral = rc.numeral();
            hc.symbol = rc.symbol();
        }
        return hc;
    }

    double overallFit (const std::vector<HarmonizedChord>& chords, const std::vector<Slot>& slots)
    {
        double weight = 0.0, good = 0.0;
        for (std::size_t i = 0; i < chords.size() && i < slots.size(); ++i)
        {
            weight += slots[i].totalWeight;
            good += chords[i].fit * slots[i].totalWeight;
        }
        return weight > kEps ? good / weight : 1.0;
    }

    int differences (const Harmonization& a, const Harmonization& b)
    {
        int d = 0;
        for (std::size_t i = 0; i < a.chords.size(); ++i)
            if (i >= b.chords.size() || a.chords[i].symbol != b.chords[i].symbol)
                ++d;
        return d;
    }

    // -- Voicing -----------------------------------------------------------------

    int scaled (int midi, int divisions) { return static_cast<int> (std::lround (midi * divisions / 12.0)); }

    int movement (const std::vector<int>& a, const std::vector<int>& b)
    {
        if (a.empty() || b.empty())
            return 0;
        if (a.size() == b.size())
        {
            int m = 0;
            for (std::size_t i = 0; i < a.size(); ++i)
                m += std::abs (a[i] - b[i]);
            return m;
        }
        const auto mean = [] (const std::vector<int>& v) { return std::accumulate (v.begin(), v.end(), 0.0) / (double) v.size(); };
        return static_cast<int> (std::lround (std::abs (mean (a) - mean (b)) * (double) std::max (a.size(), b.size()))) + 2;
    }
} // namespace

// ---------------------------------------------------------------------------

const std::vector<HarmonizationStyle>& allHarmonizationStyles()
{
    static const std::vector<HarmonizationStyle> styles { Style::Simple, Style::Functional, Style::Secondary, Style::Modal, Style::Jazz };
    return styles;
}

const char* harmonizationStyleName (HarmonizationStyle style) noexcept
{
    switch (style)
    {
        case Style::Simple:     return tr ("Classique");
        case Style::Functional: return tr ("Fonctionnelle");
        case Style::Secondary:  return tr ("Dominantes secondaires");
        case Style::Modal:      return tr ("Emprunts modaux");
        case Style::Jazz:       return tr ("Jazz");
    }
    return "";
}

const char* harmonizationStyleDescription (HarmonizationStyle style) noexcept
{
    switch (style)
    {
        case Style::Simple:     return tr ("Accords parfaits de la tonalité, surtout I, IV et V.");
        case Style::Functional: return tr ("Accords de la tonalité et septièmes, enchaînements ii - V - I.");
        case Style::Secondary:  return tr ("Dominantes secondaires (V/V, V7/ii...) qui résolvent sur leur cible.");
        case Style::Modal:      return tr ("Emprunts au mode parallèle (iv, bVI, bVII en majeur ; IV, I picarde en mineur).");
        case Style::Jazz:       return tr ("Septièmes partout, la mélodie peut être une tension (9, 11, 13).");
    }
    return "";
}

std::vector<int> HarmonizedChord::intervals() const
{
    if (const auto x = extendChord (chord, extension))
        return x->intervals;
    const auto& iv = chord.chord.quality().intervals;
    return { iv.begin(), iv.end() };
}

std::string Harmonization::numerals() const
{
    std::string text;
    for (const auto& c : chords)
        text += (text.empty() ? "" : " - ") + c.numeral;
    return text;
}

std::vector<Harmonization> harmonizeMelody (const Key& requestedKey, const std::vector<MelodyNote>& melody,
                                            const HarmonizerOptions& options)
{
    if (melody.empty())
        return {};

    const Key key { requestedKey.tonic.convertedTo (kDefaultDivisions), requestedKey.mode };
    const auto slots = makeSlots (melody, options);
    constexpr int kPerStyle = 6;

    std::vector<std::vector<Harmonization>> perStyle;
    for (const auto style : allHarmonizationStyles())
    {
        const auto chords = candidates (key, style);

        // The secondary-dominant and modal styles only make sense with at least one of their
        // colour chords: search deeper and keep the progressions that have one.
        const bool needsColour = style == Style::Secondary || style == Style::Modal;
        auto paths = bestPaths (chords, slots, style, options.endOnTonic, needsColour ? 48 : kPerStyle);
        if (needsColour)
        {
            const auto colour = style == Style::Secondary ? ChordOrigin::Secondary : ChordOrigin::Borrowed;
            std::erase_if (paths, [&] (const Path& p)
            {
                return std::none_of (p.states.begin(), p.states.end(),
                                     [&] (int st) { return chords[(std::size_t) st].origin == colour; });
            });
            if (static_cast<int> (paths.size()) > kPerStyle)
                paths.resize ((std::size_t) kPerStyle);
        }

        std::vector<Harmonization> list;
        for (const auto& path : paths)
        {
            Harmonization h;
            h.style = style;
            h.name = harmonizationStyleName (style);
            h.description = harmonizationStyleDescription (style);
            h.score = path.score;
            for (std::size_t t = 0; t < slots.size(); ++t)
                h.chords.push_back (makeChord (chords[(std::size_t) path.states[t]], slots[t], style));
            h.fit = overallFit (h.chords, slots);
            list.push_back (std::move (h));
        }
        perStyle.push_back (std::move (list));
    }

    const int wanted = std::max (1, options.maxResults);
    const int minDifference = std::max (1, static_cast<int> (slots.size()) / 4);
    std::vector<Harmonization> result;

    auto accept = [&] (const Harmonization& h, int needed)
    {
        for (const auto& r : result)
            if (differences (h, r) < needed)
                return false;
        return true;
    };

    // The best of each style (unless another style already found it).
    for (const auto& list : perStyle)
        if (! list.empty() && static_cast<int> (result.size()) < wanted && accept (list.front(), 1))
            result.push_back (list.front());

    // Then variants, round-robin over the styles, that differ enough from what is there.
    for (int rank = 1; rank < kPerStyle && static_cast<int> (result.size()) < wanted; ++rank)
        for (const auto& list : perStyle)
        {
            if (rank >= static_cast<int> (list.size()) || static_cast<int> (result.size()) >= wanted)
                continue;
            auto h = list[(std::size_t) rank];
            if (! accept (h, minDifference))
                continue;
            h.name += tr (" (variante)");
            result.push_back (std::move (h));
        }

    return result;
}

std::vector<HarmonizedChord> chordAlternatives (const Key& requestedKey, const std::vector<MelodyNote>& melody,
                                                const Harmonization& harmonization, int index,
                                                const HarmonizerOptions& options, int maxCount)
{
    const auto& hc = harmonization.chords;
    if (index < 0 || index >= static_cast<int> (hc.size()))
        return {};

    const Key key { requestedKey.tonic.convertedTo (kDefaultDivisions), requestedKey.mode };
    const auto& current = hc[(std::size_t) index];
    const auto slot = makeSlot (melody, options.divisions, current.start, current.beats);
    const auto style = harmonization.style;
    const bool first = index == 0, last = index + 1 == static_cast<int> (hc.size());

    struct Scored { HarmonizedChord chord; double score; };
    std::vector<Scored> scored;
    for (const auto& rc : candidates (key, style))
    {
        double s = slotFit (rc, slot, style == Style::Jazz).score + stylePrior (rc, style);
        if (first) s += startScore (rc);
        else s += transitionScore (hc[(std::size_t) index - 1].chord, rc, slot.hasMelody(), style);
        if (last) s += endScore (rc, options.endOnTonic);
        else s += transitionScore (rc, hc[(std::size_t) index + 1].chord, true, style);

        auto chord = makeChord (rc, slot, style);
        if (chord.symbol == current.symbol)
            chord = current;
        scored.push_back ({ std::move (chord), s });
    }

    std::stable_sort (scored.begin(), scored.end(), [] (const Scored& a, const Scored& b) { return a.score > b.score; });

    std::vector<HarmonizedChord> result;
    for (auto& s : scored)
    {
        if (static_cast<int> (result.size()) >= maxCount)
            break;
        result.push_back (std::move (s.chord));
    }
    // The current chord is always offered, so cycling can come back to it.
    if (std::none_of (result.begin(), result.end(), [&] (const HarmonizedChord& c) { return c.symbol == current.symbol; }))
    {
        if (static_cast<int> (result.size()) >= maxCount && ! result.empty())
            result.pop_back();
        result.insert (result.begin(), current);
    }
    return result;
}

std::vector<std::vector<int>> voiceUnderMelody (const Harmonization& harmonization,
                                                const std::vector<MelodyNote>& melody, int divisions)
{
    const int n = clampDivisions (divisions);
    std::vector<std::vector<int>> result;
    std::vector<int> previousUpper;
    int previousBass = scaled (48, n);
    int ceiling = scaled (72, n);

    for (const auto& hc : harmonization.chords)
    {
        // Lowest melody note over the chord: the upper voices stay below it.
        int lowest = std::numeric_limits<int>::max();
        for (const auto& m : melody)
            if (std::min (hc.start + hc.beats, m.end()) - std::max (hc.start, m.start) > kEps)
                lowest = std::min (lowest, m.note);
        if (lowest != std::numeric_limits<int>::max())
            ceiling = lowest;

        // Chord tones as steps of N above the root (12-TET intervals mapped to the closest steps).
        const auto root = hc.chord.chord.root().convertedTo (n);
        std::vector<int> classes;
        auto intervals = hc.intervals();
        if (intervals.size() > 4)
        {
            // Five tones and more: leave out the fifth (and the root, which is in the bass).
            std::erase_if (intervals, [] (int i) { return i == 7 || i == 0; });
        }
        for (const int iv : intervals)
        {
            const int pc = modN (root.value() + edo::fromSemitones (mod12 (iv), n), n);
            if (std::find (classes.begin(), classes.end(), pc) == classes.end())
                classes.push_back (pc);
        }

        // Bass: the chord's bass note between E2 and G3, nearest to the previous bass.
        const int bassPc = hc.chord.bass().convertedTo (n).value();
        int bass = previousBass;
        int bestDistance = std::numeric_limits<int>::max();
        for (int octave = 2; octave <= 5; ++octave)
        {
            const int candidate = octave * n + bassPc;
            if (candidate < scaled (40, n) || candidate > scaled (55, n))
                continue;
            if (const int d = std::abs (candidate - previousBass); d < bestDistance)
            {
                bestDistance = d;
                bass = candidate;
            }
        }
        previousBass = bass;

        // Upper voices: close and drop-2 positions of every rotation, under the melody.
        const int numTones = static_cast<int> (classes.size());
        auto upperOptions = [&] (int bassNote)
        {
            std::vector<std::vector<int>> options;
            for (int rotation = 0; rotation < numTones; ++rotation)
            {
                for (int start = bassNote + 1; start < ceiling; ++start)
                {
                    if (modN (start, n) != classes[(std::size_t) rotation])
                        continue;
                    std::vector<int> close { start };
                    for (int k = 1; k < numTones; ++k)
                    {
                        const int pc = classes[(std::size_t) ((rotation + k) % numTones)];
                        close.push_back (close.back() + 1 + modN (pc - (close.back() + 1), n));
                    }
                    std::vector<std::vector<int>> shapes { close };
                    if (numTones >= 3)
                    {
                        auto drop = close;
                        drop[(std::size_t) (numTones - 2)] -= n;
                        std::sort (drop.begin(), drop.end());
                        shapes.push_back (drop);
                    }
                    for (auto& s : shapes)
                        if (s.front() > bassNote && s.back() < ceiling && s.back() <= scaled (84, n))
                            options.push_back (s);
                }
            }
            return options;
        };

        auto options = upperOptions (bass);
        if (options.empty() && bass - n >= scaled (28, n))
        {
            // Low melody: the bass goes down an octave to make room.
            bass -= n;
            previousBass = bass;
            options = upperOptions (bass);
        }

        std::vector<int> upper;
        if (! options.empty())
        {
            int bestCost = std::numeric_limits<int>::max();
            for (const auto& o : options)
            {
                // Smooth motion, the top voice not too far under the melody, no muddy low thirds.
                const int gap = ceiling - o.back();
                const int low = std::max (0, scaled (52, n) - o.front());
                const int cost = (previousUpper.empty() ? 0 : movement (o, previousUpper)) * 2
                               + std::max (0, gap - n / 2) + 3 * low;
                if (cost < bestCost)
                {
                    bestCost = cost;
                    upper = o;
                }
            }
        }
        else
        {
            // Melody too low for the whole chord under it: close position just above the bass.
            int note = bass;
            for (int k = 0; k < numTones; ++k)
            {
                const int pc = classes[(std::size_t) k];
                note = note + 1 + modN (pc - (note + 1), n);
                upper.push_back (note);
            }
            std::sort (upper.begin(), upper.end());
        }
        previousUpper = upper;

        std::vector<int> notes { bass };
        notes.insert (notes.end(), upper.begin(), upper.end());
        std::sort (notes.begin(), notes.end());
        notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
        result.push_back (std::move (notes));
    }
    return result;
}

Key guessMelodyKey (const std::vector<MelodyNote>& melody, int divisions)
{
    // Krumhansl-Kessler probe-tone profiles, from the tonic.
    static constexpr std::array<double, 12> majorProfile { 6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88 };
    static constexpr std::array<double, 12> minorProfile { 6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17 };

    if (melody.empty())
        return { PitchClass (0), Mode::Major };

    std::array<double, 12> chroma {};
    double total = 0.0;
    for (const auto& m : melody)
    {
        chroma[(std::size_t) pitchClass12 (m.note, divisions)] += m.beats;
        total += m.beats;
    }
    // Melodies usually start and end on the tonic triad, most often on the tonic.
    const double extra = total / static_cast<double> (melody.size());
    const auto firstNote = std::min_element (melody.begin(), melody.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    const auto lastNote = std::max_element (melody.begin(), melody.end(), [] (const auto& a, const auto& b) { return a.end() < b.end(); });
    chroma[(std::size_t) pitchClass12 (firstNote->note, divisions)] += extra;
    chroma[(std::size_t) pitchClass12 (lastNote->note, divisions)] += 2.0 * extra;

    auto correlation = [&] (const std::array<double, 12>& profile, int tonic)
    {
        const double mx = std::accumulate (chroma.begin(), chroma.end(), 0.0) / 12.0;
        const double my = std::accumulate (profile.begin(), profile.end(), 0.0) / 12.0;
        double sxy = 0.0, sxx = 0.0, syy = 0.0;
        for (int i = 0; i < 12; ++i)
        {
            const double x = chroma[(std::size_t) mod12 (tonic + i)] - mx;
            const double y = profile[(std::size_t) i] - my;
            sxy += x * y; sxx += x * x; syy += y * y;
        }
        return sxx > 0.0 && syy > 0.0 ? sxy / std::sqrt (sxx * syy) : 0.0;
    };

    Key best { PitchClass (0), Mode::Major };
    double bestScore = -2.0;
    for (int tonic = 0; tonic < 12; ++tonic)
        for (const auto mode : { Mode::Major, Mode::Minor })
            if (const double c = correlation (mode == Mode::Major ? majorProfile : minorProfile, tonic); c > bestScore + 1.0e-9)
            {
                bestScore = c;
                best = { PitchClass (tonic), mode };
            }
    return best;
}

} // namespace mbox::theory
