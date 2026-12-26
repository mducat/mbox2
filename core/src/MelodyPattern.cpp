#include "mbox/theory/MelodyPattern.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <climits>
#include <cstdlib>

namespace mbox::theory
{

namespace
{
    void sortByStart (Motif& m)
    {
        std::stable_sort (m.begin(), m.end(), [] (const MotifNote& a, const MotifNote& b) { return a.start < b.start; });
    }

    const PatternChord* chordAt (const std::vector<PatternChord>& chords, int tick)
    {
        for (const auto& c : chords)
            if (tick >= c.start && tick < c.end)
                return &c;
        return nullptr;
    }

    /** Among `base + k * period`, the value that puts `first + value` closest to `anchor` (the lower one on a tie). */
    int nearestTo (int first, int base, int period, int anchor)
    {
        if (period <= 0)
            return base;
        int best = base, bestDistance = INT_MAX;
        const int k0 = (anchor - first - base) / period;
        for (int k = k0 - 2; k <= k0 + 2; ++k)
        {
            const int value = base + k * period;
            const int distance = std::abs (first + value - anchor);
            if (distance < bestDistance || (distance == bestDistance && value < best))
            {
                best = value;
                bestDistance = distance;
            }
        }
        return best;
    }

    int positiveMod (int a, int n) noexcept { return n > 0 ? ((a % n) + n) % n : a; }

    /** The transposed notes (start 0), before fitting to the chords. */
    Motif transposed (const MelodyPattern& pattern, const PatternPlacement& placement, const Scale& key,
                      const std::vector<PatternChord>& chords)
    {
        auto notes = pattern.notes;
        if (notes.empty())
            return notes;
        const int first = notes.front().note;
        const int n = key.divisions();
        const int size = key.numDegrees();

        const auto diatonic = [&]
        {
            const int from = diatonicPosition (first, key).degree;
            const int to = diatonicPosition (placement.anchorNote, key).degree; // the scale note at or below the anchor
            return motif::transposedDiatonic (notes, to - from, key);
        };

        switch (placement.transposition)
        {
            case PatternTransposition::exact:
                return notes;

            case PatternTransposition::real:
                return motif::transposedReal (notes, placement.anchorNote - first);

            case PatternTransposition::diatonic:
                return diatonic();

            case PatternTransposition::followChord:
            {
                const auto* target = chordAt (chords, placement.start);
                if (! pattern.chordRoot || target == nullptr)
                    return diatonic();

                const auto from = pattern.chordRoot->convertedTo (n);
                const auto to = target->chord.root().convertedTo (n);
                const auto fromPosition = diatonicPosition (from.value(), key);
                const auto toPosition = diatonicPosition (to.value(), key);

                if (size > 0 && fromPosition.alteration == 0 && toPosition.alteration == 0)
                {
                    // Same role on the new chord: degrees of the key, in the octave nearest the anchor.
                    const int base = positiveMod (toPosition.degree - fromPosition.degree, size);
                    int bestDegrees = base, bestDistance = INT_MAX;
                    for (int k = -12; k <= 12; ++k)
                    {
                        const int degrees = base + k * size;
                        const int note = motif::transposedDiatonic ({ { first, 0, 1 } }, degrees, key).front().note;
                        const int distance = std::abs (note - placement.anchorNote);
                        if (distance < bestDistance)
                        {
                            bestDegrees = degrees;
                            bestDistance = distance;
                        }
                    }
                    return motif::transposedDiatonic (notes, bestDegrees, key);
                }

                // A chromatic root: the exact interval between the roots.
                const int base = positiveMod (to.value() - from.value(), n);
                return motif::transposedReal (notes, nearestTo (first, base, n, placement.anchorNote));
            }
        }
        return notes;
    }
} // namespace

MelodyPattern makePattern (Motif notes, std::string name, std::optional<PitchClass> chordRoot, int beatTicks, bool bass)
{
    std::erase_if (notes, [] (const MotifNote& m) { return m.length <= 0; });
    sortByStart (notes);

    // One note at a time: a note stops where the next one starts (a chord keeps its first note).
    Motif mono;
    for (const auto& m : notes)
    {
        if (! mono.empty() && mono.back().start == m.start)
            continue;
        if (! mono.empty() && mono.back().end() > m.start)
            mono.back().length = m.start - mono.back().start;
        mono.push_back (m);
    }

    MelodyPattern p;
    p.name = std::move (name);
    p.notes = motif::normalised (std::move (mono));
    p.chordRoot = chordRoot;
    p.bass = bass;
    const int beat = std::max (1, beatTicks);
    p.length = std::max (beat, (p.span() + beat - 1) / beat * beat);
    return p;
}

int placedTransposition (const MelodyPattern& pattern, const PatternPlacement& placement, const Scale& key,
                         const std::vector<PatternChord>& chords)
{
    if (pattern.notes.empty())
        return 0;
    return transposed (pattern, placement, key, chords).front().note - pattern.notes.front().note;
}

Motif placePattern (const MelodyPattern& pattern, const PatternPlacement& placement, const Scale& key,
                    const std::vector<PatternChord>& chords)
{
    auto notes = transposed (pattern, placement, key, chords);
    const int n = key.divisions();
    const int beat = std::max (1, placement.beatTicks);

    for (auto& m : notes)
    {
        m.start += placement.start;
        if (! placement.fitToChords || m.start % beat != 0)
            continue;
        const auto* c = chordAt (chords, m.start);
        if (c == nullptr)
            continue;
        const auto tones = c->chord.pitchClasses();
        if (tones.contains (PitchClass::fromNote (m.note, n)))
            continue;
        // The nearest chord tone, below on a tie (a tone in the tuning of the key).
        for (int d = 1; d <= n; ++d)
        {
            if (tones.contains (PitchClass::fromNote (m.note - d, n)))
            {
                m.note -= d;
                break;
            }
            if (tones.contains (PitchClass::fromNote (m.note + d, n)))
            {
                m.note += d;
                break;
            }
        }
    }
    return notes;
}

Motif pasteIntoLine (Motif line, const Motif& placed, int regionEnd)
{
    if (placed.empty())
    {
        sortByStart (line);
        return line;
    }
    int from = placed.front().start, to = placed.front().end();
    for (const auto& m : placed)
    {
        from = std::min (from, m.start);
        to = std::max (to, m.end());
    }
    to = std::max (to, regionEnd);

    Motif out;
    for (auto m : line)
    {
        if (m.start >= from && m.start < to)
            continue;
        if (m.start < from && m.end() > from)
            m.length = from - m.start;
        out.push_back (m);
    }
    out.insert (out.end(), placed.begin(), placed.end());
    sortByStart (out);
    return out;
}

std::string nextPatternName (const std::vector<MelodyPattern>& patterns)
{
    for (int i = 1;; ++i)
    {
        auto name = trf ("Bloc {0}", std::to_string (i));
        if (std::none_of (patterns.begin(), patterns.end(), [&name] (const MelodyPattern& p) { return p.name == name; }))
            return name;
    }
}

std::string describePattern (const MelodyPattern& pattern, const Scale& key, int beatTicks)
{
    const int count = static_cast<int> (pattern.notes.size());
    std::string text = std::to_string (count) + (i18n::isPlural (count) ? trf (" notes", count) : tr (" note"));

    // Length in beats: "2 temps", "1,5 temps".
    const int beat = std::max (1, beatTicks);
    const int whole = pattern.length / beat, rest = pattern.length % beat;
    std::string beats = std::to_string (whole);
    if (rest != 0)
    {
        const int tenths = (rest * 10 + beat / 2) / beat;
        beats += tenths == 10 ? "" : i18n::decimalSeparator() + std::to_string (tenths);
        if (tenths == 10)
            beats = std::to_string (whole + 1);
    }
    text += trf (" · {0} temps", beats);

    if (count >= 2)
    {
        const auto [lo, hi] = std::minmax_element (pattern.notes.begin(), pattern.notes.end(),
                                                   [] (const MotifNote& a, const MotifNote& b) { return a.note < b.note; });
        const int degrees = diatonicPosition (hi->note, key).degree - diatonicPosition (lo->note, key).degree;
        text += tr (" · ambitus ");
        text += degrees == 0 ? (hi->note == lo->note ? std::string (tr ("unisson")) : trf ("{0} pas", std::to_string (hi->note - lo->note)))
                             : degreeIntervalName (degrees, key.numDegrees());
    }
    return text;
}

} // namespace mbox::theory
