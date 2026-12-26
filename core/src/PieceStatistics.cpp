#include "mbox/theory/PieceStatistics.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cstdlib>

namespace mbox::theory
{

namespace
{
    int wrap (int v, int n) noexcept { return ((v % n) + n) % n; }

    std::vector<int> chordNotes (const StatsChord& c, int divisions)
    {
        if (! c.notes.empty())
            return c.notes;
        const auto root = c.chord.root().convertedTo (divisions);
        return Chord (root, c.chord.quality()).voicing (4 * divisions + root.value());
    }

    /** The numeral of an analysed chord without its inversion figure ("V7", "ii", "V7/bVI"). */
    std::string rootNumeral (const ChordFunction& f)
    {
        if (f.numeral != f.roman.numeral())
            return f.numeral; // applied chord written by the analysis itself
        if (f.roman.special != RomanChord::Special::None || f.roman.origin == ChordOrigin::Cadential)
            return f.roman.numeral();
        return f.roman.withInversion (0).numeral();
    }

    template <typename Map>
    std::vector<std::pair<std::string, int>> sortedCounts (const Map& m)
    {
        std::vector<std::pair<std::string, int>> v (m.begin(), m.end());
        std::stable_sort (v.begin(), v.end(), [] (const auto& a, const auto& b) { return a.second > b.second; });
        return v;
    }

    std::vector<Succession> successions (const std::vector<std::string>& numerals, std::size_t length)
    {
        std::vector<Succession> out;
        if (numerals.size() < length)
            return out;
        for (std::size_t i = 0; i + length <= numerals.size(); ++i)
        {
            std::vector<std::string> key (numerals.begin() + static_cast<std::ptrdiff_t> (i),
                                          numerals.begin() + static_cast<std::ptrdiff_t> (i + length));
            auto it = std::find_if (out.begin(), out.end(), [&] (const Succession& s) { return s.numerals == key; });
            if (it == out.end())
            {
                out.push_back ({ std::move (key), 0, {} });
                it = out.end() - 1;
            }
            ++it->count;
            it->at.push_back (static_cast<int> (i));
        }
        std::stable_sort (out.begin(), out.end(), [] (const Succession& a, const Succession& b) { return a.count > b.count; });
        return out;
    }
} // namespace

const char* rootMotionName (RootMotion m) noexcept
{
    switch (m)
    {
        case RootMotion::fifthDown: return tr ("quinte descendante");
        case RootMotion::thirdDown: return tr ("tierce descendante");
        case RootMotion::stepUp:    return tr ("seconde montante");
        case RootMotion::stepDown:  return tr ("seconde descendante");
        case RootMotion::fifthUp:   return tr ("quinte montante");
        case RootMotion::thirdUp:   return tr ("tierce montante");
        case RootMotion::tritone:   return tr ("triton");
        case RootMotion::same:      return tr ("même fondamentale");
        case RootMotion::count:     break;
    }
    return "";
}

int rootMotionStrength (RootMotion m) noexcept
{
    switch (m)
    {
        case RootMotion::fifthDown:
        case RootMotion::thirdDown: return 0;
        case RootMotion::stepUp:
        case RootMotion::stepDown:  return 1;
        case RootMotion::fifthUp:
        case RootMotion::thirdUp:   return 2;
        default:                    return 3;
    }
}

RootMotion rootMotion (PitchClass from, PitchClass to) noexcept
{
    const auto a = from.convertedTo (kDefaultDivisions), b = to.convertedTo (kDefaultDivisions);
    switch (a.intervalTo (b))
    {
        case 0:  return RootMotion::same;
        case 1:
        case 2:  return RootMotion::stepUp;
        case 3:
        case 4:  return RootMotion::thirdUp;
        case 5:  return RootMotion::fifthDown;
        case 6:  return RootMotion::tritone;
        case 7:  return RootMotion::fifthUp;
        case 8:
        case 9:  return RootMotion::thirdDown;
        default: return RootMotion::stepDown; // 10, 11
    }
}

std::vector<double> PieceStatistics::allPitches() const
{
    std::vector<double> sum (static_cast<std::size_t> (divisions), 0.0);
    for (const auto* v : { &chordPitches, &melodyPitches, &bassPitches })
        for (std::size_t i = 0; i < v->size() && i < sum.size(); ++i)
            sum[i] += (*v)[i];
    return sum;
}

IntervalStatistics intervalStatistics (const std::vector<int>& notes, int divisions)
{
    IntervalStatistics s;
    const int wholeTone = edo::fromSemitones (2, divisions);
    double sizeSum = 0.0;
    for (std::size_t i = 1; i < notes.size(); ++i)
    {
        const int d = notes[i] - notes[i - 1];
        ++s.counts[d];
        ++s.total;
        sizeSum += std::abs (d);
        if (d == 0)
            ++s.repeated;
        else if (std::abs (d) <= wholeTone)
            ++s.steps;
        else
            ++s.leaps;
        if (d > 0)
            ++s.up;
        else if (d < 0)
            ++s.down;
        if (std::abs (d) > std::abs (s.largest))
            s.largest = d;
    }
    if (s.total > 0)
        s.meanSize = sizeSum / s.total;
    return s;
}

PieceStatistics computePieceStatistics (const PieceInput& in)
{
    PieceStatistics s;
    const int n = std::max (1, in.divisions);
    s.divisions = n;
    const auto bins = static_cast<std::size_t> (n);
    s.chordPitches.assign (bins, 0.0);
    s.melodyPitches.assign (bins, 0.0);
    s.bassPitches.assign (bins, 0.0);

    // -- Pitches and lines ------------------------------------------------------------

    std::vector<std::vector<int>> voicings;
    for (const auto& c : in.chords)
    {
        voicings.push_back (chordNotes (c, n));
        for (int note : voicings.back())
            s.chordPitches[static_cast<std::size_t> (wrap (note, n))] += c.beats;
        s.totalBeats += c.beats;
        ++s.chordDurations[c.beats];
    }

    const auto readLine = [&] (const std::vector<StatsNote>& written, bool top, std::vector<double>& pitches,
                               bool& fromChords, int& lowest, int& highest)
    {
        std::vector<int> notes;
        if (! written.empty())
        {
            auto sorted = written;
            std::stable_sort (sorted.begin(), sorted.end(), [] (const StatsNote& a, const StatsNote& b) { return a.start < b.start; });
            for (const auto& note : sorted)
            {
                notes.push_back (note.note);
                pitches[static_cast<std::size_t> (wrap (note.note, n))] += note.length;
            }
            fromChords = false;
        }
        else
        {
            for (std::size_t i = 0; i < voicings.size(); ++i)
                if (! voicings[i].empty())
                {
                    const int note = top ? voicings[i].back() : voicings[i].front();
                    notes.push_back (note);
                    pitches[static_cast<std::size_t> (wrap (note, n))] += in.chords[i].beats;
                }
            fromChords = ! notes.empty();
        }
        if (! notes.empty())
        {
            lowest = *std::min_element (notes.begin(), notes.end());
            highest = *std::max_element (notes.begin(), notes.end());
        }
        return intervalStatistics (notes, n);
    };

    s.melodyIntervals = readLine (in.melody, true, s.melodyPitches, s.melodyFromChords, s.lowestMelody, s.highestMelody);
    s.bassIntervals = readLine (in.bass, false, s.bassPitches, s.bassFromChords, s.lowestBass, s.highestBass);
    for (const auto& note : in.melody)
        ++s.melodyDurations[note.length];

    if (in.chords.empty())
        return s;

    // -- Harmony ------------------------------------------------------------------------

    std::vector<AnalysisChord> chords;
    for (std::size_t i = 0; i < in.chords.size(); ++i)
    {
        std::optional<PitchClass> bass;
        if (! voicings[i].empty())
            bass = PitchClass::fromNote (voicings[i].front(), n);
        chords.push_back ({ in.chords[i].chord, bass });
    }
    s.analysis = analyseFunctions (chords, in.home);

    std::map<std::string, int> numeralCounts, qualityCounts;
    std::vector<std::string> numerals;
    for (std::size_t i = 0; i < s.analysis.chords.size(); ++i)
    {
        const auto& f = s.analysis.chords[i];
        numerals.push_back (rootNumeral (f));
        ++numeralCounts[numerals.back()];
        ++qualityCounts[std::string (in.chords[i].chord.quality().symbol)];
        ++s.origins[static_cast<std::size_t> (f.origin())];
        ++s.inversions[static_cast<std::size_t> (std::clamp (f.roman.inversion, 0, 3))];

        if (i > 0)
        {
            const auto& previous = s.analysis.chords[i - 1];
            ++s.rootMotions[static_cast<std::size_t> (rootMotion (in.chords[i - 1].chord.root(), in.chords[i].chord.root()))];
            ++s.functionMoves[static_cast<std::size_t> (previous.function())][static_cast<std::size_t> (f.function())];
            ++s.motionCount;
        }
    }

    s.numerals = sortedCounts (numeralCounts);
    s.qualities = sortedCounts (qualityCounts);
    s.pairs = successions (numerals, 2);
    s.triples = successions (numerals, 3);
    return s;
}

} // namespace mbox::theory
