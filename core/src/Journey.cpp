#include "mbox/theory/Journey.h"

#include <algorithm>

namespace mbox::theory
{

namespace
{
    bool sameHarmony (const RomanChord& a, const RomanChord& b) noexcept
    {
        return a.chord.root() == b.chord.root() && a.targetDegree == b.targetDegree && a.special == b.special
            && a.origin == b.origin && a.degree == b.degree && a.alteration == b.alteration;
    }

    JourneyMove moveBetween (const ChordFunction& from, const ChordFunction& to)
    {
        // In another key, the chord left is heard in the new one when it belongs there.
        std::optional<RomanChord> before = from.roman;
        const bool sameKey = from.key == to.key;
        if (! sameKey)
            before = spellInKey (to.key, from.roman.chord);

        if (before && sameHarmony (*before, to.roman))
            return JourneyMove::Same;
        if (sameKey && from.resolves)
            return JourneyMove::Strong;
        if (! before || ! to.explained || (sameKey && ! from.explained))
            return JourneyMove::Free;

        if (const auto strength = motionStrength (*before, to.roman))
            switch (*strength)
            {
                case MotionStrength::Strong:    return JourneyMove::Strong;
                case MotionStrength::Common:    return JourneyMove::Common;
                case MotionStrength::Deceptive: return JourneyMove::Deceptive;
            }

        const bool plain = ! before->targetDegree && ! to.roman.targetDegree;
        return plain && before->function == HarmonicFunction::Dominant && to.function() == HarmonicFunction::Subdominant
                   ? JourneyMove::Retrograde
                   : JourneyMove::Free;
    }
} // namespace

Journey traceJourney (const std::vector<JourneyChord>& input, const Key& home, const TimeSignature& meter)
{
    Journey out;
    if (input.empty())
        return out;

    std::vector<AnalysisChord> forAnalysis;
    std::vector<Chord> chords;
    std::vector<int> ticks;
    for (const auto& c : input)
    {
        forAnalysis.push_back ({ c.chord, c.bass });
        chords.push_back (c.chord);
        ticks.push_back (c.ticks > 0 ? c.ticks : std::max (1, meter.barTicks()));
    }

    const auto analysis = analyseFunctions (forAnalysis, home);
    out.regions = analysis.regions;

    int tick = 0;
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        const auto& reading = analysis.chords[i];
        out.steps.push_back ({ reading, i == 0 ? JourneyMove::Start : moveBetween (analysis.chords[i - 1], reading), tick, ticks[i] });
        tick += ticks[i];
    }

    if (analysis.regions.size() >= 2)
        for (const auto& r : analysis.regions)
        {
            Passage p;
            p.first = r.first;
            p.last = r.last;
            p.key = r.key;
            out.passages.push_back (p);
        }

    std::vector<std::pair<int, int>> famousRanges;
    for (const auto& m : recogniseFamous (chords, ticks, meter))
    {
        Passage p;
        p.kind = PassageKind::Famous;
        p.first = m.first;
        p.last = m.last;
        p.key = m.key;
        p.famous = m.progression;
        p.repeats = m.repeats;
        p.exact = m.exact;
        famousRanges.emplace_back (m.first, m.last);
        out.passages.push_back (p);
    }

    // The library has the ii-V-I too: it is listed once.
    for (const auto& t : analysis.twoFives)
    {
        if (std::find (famousRanges.begin(), famousRanges.end(), std::pair (t.first, t.last)) != famousRanges.end())
            continue;
        Passage p;
        p.kind = PassageKind::TwoFive;
        p.first = t.first;
        p.last = t.last;
        p.key = analysis.chords[static_cast<std::size_t> (t.last)].key;
        p.label = t.label;
        out.passages.push_back (p);
    }

    for (const auto& c : analysis.cadences)
    {
        Passage p;
        p.kind = PassageKind::Cadence;
        p.first = std::max (0, c.index - 1);
        p.last = c.index;
        p.key = analysis.chords[static_cast<std::size_t> (c.index)].key;
        p.cadence = c.kind;
        out.passages.push_back (p);
    }
    return out;
}

std::array<double, 3> Journey::functionShares (int first, int last) const
{
    std::array<double, 3> shares {};
    double total = 0.0;
    for (int i = std::max (0, first); i <= last && i < static_cast<int> (steps.size()); ++i)
    {
        const auto& s = steps[static_cast<std::size_t> (i)];
        shares[static_cast<std::size_t> (s.reading.function())] += s.ticks;
        total += s.ticks;
    }
    if (total > 0.0)
        for (auto& s : shares)
            s /= total;
    return shares;
}

std::optional<RomanChord> placeOnMap (const JourneyStep& step, const Key& mapKey)
{
    const auto& rc = step.reading.roman;
    if (rc.key == mapKey && step.reading.explained)
        for (const auto& c : chordsInKey (mapKey))
            if (sameHarmony (c, rc))
                return rc;
    return spellInKey (mapKey, rc.chord);
}

} // namespace mbox::theory
