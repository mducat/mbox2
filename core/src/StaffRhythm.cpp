#include "mbox/theory/StaffRhythm.h"

#include <algorithm>
#include <limits>
#include <numeric>

namespace mbox::theory
{

namespace
{
    struct Sound { StruckChord chord; int voice = 0; };

    double meanOf (const std::vector<int>& notes)
    {
        return std::accumulate (notes.begin(), notes.end(), 0.0) / static_cast<double> (std::max<std::size_t> (1, notes.size()));
    }

    void addNotes (std::vector<int>& notes, const std::vector<int>& more)
    {
        notes.insert (notes.end(), more.begin(), more.end());
        std::sort (notes.begin(), notes.end());
        notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
    }

    // The span of a beam: a beat, or the bar of a meter counted in eighths (3/8, 5/8).
    int beamSpan (const TimeSignature& meter)
    {
        return meter.beatTicks() < kTicksPerQuarter ? meter.barTicks() : meter.beatTicks();
    }
} // namespace

StaffRhythm writeStaffRhythm (std::vector<StruckChord> played, int end, const TimeSignature& meterIn)
{
    const auto meter = meterIn.isValid() ? meterIn : TimeSignature {};
    std::stable_sort (played.begin(), played.end(), [] (const auto& a, const auto& b)
                      { return a.start != b.start ? a.start < b.start : a.length > b.length; });

    std::vector<Sound> sounds;
    int last[2] { -1, -1 }; // the last sound of each voice
    const auto endOf = [&] (int voice)
    {
        if (last[voice] < 0)
            return 0;
        const auto& c = sounds[static_cast<std::size_t> (last[voice])].chord;
        return c.start + c.length;
    };

    for (auto& p : played)
    {
        p.start = std::max (0, p.start);
        p.length = std::min (p.length, end - p.start);
        if (p.length <= 0 || p.notes.empty())
            continue;
        std::sort (p.notes.begin(), p.notes.end());

        const auto sameStart = [&] (int voice) { return last[voice] >= 0 && sounds[static_cast<std::size_t> (last[voice])].chord.start == p.start; };

        // Struck with a sound of the same length: on its stem.
        bool merged = false;
        for (const int v : { 0, 1 })
            if (! merged && sameStart (v))
                if (auto& c = sounds[static_cast<std::size_t> (last[v])].chord; c.length == p.length && c.gesture == p.gesture)
                {
                    addNotes (c.notes, p.notes);
                    merged = true;
                }
        if (merged)
            continue;

        int voice = -1;
        for (const int v : { 0, 1 })
            if (endOf (v) <= p.start)
            {
                if (voice < 0)
                {
                    voice = v;
                    continue;
                }
                // Both free: go on with the one whose last sound is closer in pitch, when it has just ended.
                const auto distance = [&] (int w)
                {
                    if (last[w] < 0 || endOf (w) < p.start)
                        return 1000.0 + w;
                    return std::abs (meanOf (sounds[static_cast<std::size_t> (last[w])].chord.notes) - meanOf (p.notes));
                };
                if (distance (v) < distance (voice))
                    voice = v;
            }

        if (voice < 0)
        {
            // A third voice: shorten the sound struck first, or join the closest length when both start here.
            if (sameStart (0) && sameStart (1))
            {
                const auto gap = [&] (int v) { return std::abs (sounds[static_cast<std::size_t> (last[v])].chord.length - p.length); };
                addNotes (sounds[static_cast<std::size_t> (last[gap (1) < gap (0) ? 1 : 0])].chord.notes, p.notes);
                continue;
            }
            voice = sounds[static_cast<std::size_t> (last[1])].chord.start < sounds[static_cast<std::size_t> (last[0])].chord.start ? 1 : 0;
            auto& cut = sounds[static_cast<std::size_t> (last[voice])].chord;
            cut.length = p.start - cut.start;
        }
        last[voice] = static_cast<int> (sounds.size());
        sounds.push_back ({ std::move (p), voice });
    }

    StaffRhythm result;
    int beams = 0;
    for (const int voice : { 0, 1 })
    {
        const auto first = result.symbols.size();
        for (const auto& s : sounds)
        {
            if (s.voice != voice)
                continue;
            // Against the other voice: stems apart, the higher one up.
            auto stem = StaffSymbol::Stem::free;
            for (const auto& o : sounds)
                if (o.voice != voice && o.chord.start < s.chord.start + s.chord.length && s.chord.start < o.chord.start + o.chord.length)
                {
                    const double mine = meanOf (s.chord.notes), other = meanOf (o.chord.notes);
                    stem = mine > other || (mine == other && voice == 0) ? StaffSymbol::Stem::up : StaffSymbol::Stem::down;
                    break;
                }

            int at = s.chord.start;
            const auto pieces = splitDuration (at, s.chord.length, meter);
            for (std::size_t k = 0; k < pieces.size(); ++k)
            {
                result.symbols.push_back ({ at, pieces[k], s.chord.notes, s.chord.gesture, voice, stem, s.chord.start, k + 1 < pieces.size(), -1 });
                at += pieces[k].ticks;
            }
        }

        // Beams: eighths and shorter that follow each other in a beat.
        const int span = beamSpan (meter), bar = meter.barTicks();
        const auto groupOf = [&] (const StaffSymbol& s) { return std::pair { s.start / bar, s.start % bar / span }; };
        const auto isShort = [] (const StaffSymbol& s) { return s.value.base <= kTicksPerQuarter / 2; };
        for (auto i = first; i < result.symbols.size();)
        {
            auto j = i + 1;
            if (isShort (result.symbols[i]))
                while (j < result.symbols.size() && isShort (result.symbols[j]) && groupOf (result.symbols[j]) == groupOf (result.symbols[i])
                       && result.symbols[j].start == result.symbols[j - 1].start + result.symbols[j - 1].value.ticks)
                    ++j;
            if (j - i > 1)
            {
                // One side for the whole beam.
                auto stem = StaffSymbol::Stem::free;
                for (auto k = i; k < j && stem == StaffSymbol::Stem::free; ++k)
                    stem = result.symbols[k].stem;
                for (auto k = i; k < j; ++k)
                {
                    result.symbols[k].beam = beams;
                    result.symbols[k].stem = stem;
                }
                ++beams;
            }
            i = j;
        }
    }

    // Rests where neither voice sounds.
    std::vector<std::pair<int, int>> spans;
    for (const auto& s : sounds)
        spans.emplace_back (s.chord.start, s.chord.start + s.chord.length);
    spans.emplace_back (end, end);
    std::sort (spans.begin(), spans.end());
    int position = 0;
    for (const auto& [from, to] : spans)
    {
        if (from > position)
        {
            int at = position;
            for (const auto& v : splitDuration (position, from - position, meter))
            {
                result.rests.push_back ({ at, v });
                at += v.ticks;
            }
        }
        position = std::max (position, to);
    }
    return result;
}

int notesOnLowerStaff (const std::vector<int>& notes)
{
    constexpr int kMiddleC = 60;
    const int n = static_cast<int> (notes.size());
    int best = 0;
    double bestCost = std::numeric_limits<double>::max();
    for (int k = 0; k <= n; ++k)
    {
        // Every note on the wrong side of middle C costs its ledger lines; a gap between the two hands helps, and one hand helps more.
        double cost = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const int beyond = i < k ? notes[static_cast<std::size_t> (i)] - kMiddleC + 1 : kMiddleC - notes[static_cast<std::size_t> (i)];
            cost += beyond > 7 ? 100.0 : std::max (0, beyond);
        }
        cost -= k == 0 || k == n ? 10.0 : 0.6 * std::min (12, notes[static_cast<std::size_t> (k)] - notes[static_cast<std::size_t> (k - 1)]);
        if (cost < bestCost)
        {
            bestCost = cost;
            best = k;
        }
    }
    return best;
}

} // namespace mbox::theory
