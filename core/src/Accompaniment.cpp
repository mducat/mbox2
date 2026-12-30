#include "mbox/theory/Accompaniment.h"

#include "mbox/theory/Meter.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>

namespace mbox::theory
{

namespace
{
    struct StyleInfo
    {
        AccompanimentStyle style;
        std::string_view id;
        std::string_view name;
    };

    constexpr StyleInfo kStyles[] {
        { AccompanimentStyle::block,          "block",       "Accords plaqu\xc3\xa9s" },
        { AccompanimentStyle::repeated,       "repeated",    "Accords r\xc3\xa9p\xc3\xa9t\xc3\xa9s (noires)" },
        { AccompanimentStyle::arpeggioUp,     "arpeggioUp",  "Arp\xc3\xa8ge montant" },
        { AccompanimentStyle::arpeggioUpDown, "arpeggioUpDown", "Arp\xc3\xa8ge montant-descendant" },
        { AccompanimentStyle::alberti,        "alberti",     "Basse d'Alberti" },
        { AccompanimentStyle::bassChord,      "bassChord",   "Basse et accords (pompe)" },
        { AccompanimentStyle::comping,        "comping",     "Comping jazz (Charleston)" },
        { AccompanimentStyle::strumming,      "strumming",   "Strumming guitare" },
        { AccompanimentStyle::rolled,         "rolled",      "Accords arp\xc3\xa9g\xc3\xa9s (\xc3\xa9gren\xc3\xa9s)" },
        { AccompanimentStyle::tremolo,        "tremolo",     "Tr\xc3\xa9molo" },
        { AccompanimentStyle::written,        "written",     "Rythme du morceau" },
    };

    constexpr double kEps = 1e-9;

    // Holds every event until the next event that strikes one of its notes again
    // (or the end of the chord): an arpeggio "with the pedal".
    void holdUntilRepeated (std::vector<AccompanimentEvent>& events, double beats)
    {
        for (std::size_t i = 0; i < events.size(); ++i)
        {
            double end = beats;
            for (std::size_t j = i + 1; j < events.size(); ++j)
            {
                const auto& later = events[j].notes;
                const bool again = std::any_of (events[i].notes.begin(), events[i].notes.end(),
                                                [&] (int n) { return std::find (later.begin(), later.end(), n) != later.end(); });
                if (again)
                {
                    end = events[j].start;
                    break;
                }
            }
            events[i].length = end - events[i].start;
        }
    }

    // Holds every event until the next one starts (or the end of the chord).
    void holdUntilNext (std::vector<AccompanimentEvent>& events, double beats)
    {
        for (std::size_t i = 0; i < events.size(); ++i)
            events[i].length = (i + 1 < events.size() ? events[i + 1].start : beats) - events[i].start;
    }

    // The chord's fifth an octave lower than its place above the bass (C - G below), when the
    // voicing has a note a perfect fifth above the bass (nearest step of the tuning).
    int alternateBass (const std::vector<int>& notes, int divisions)
    {
        const int bass = notes.front();
        if (divisions <= 0 || notes.size() < 2)
            return bass;

        const int fifth = static_cast<int> (std::lround (divisions * std::log2 (1.5)));
        const int tolerance = divisions / 24; // 0 in 12-TET: the exact fifth only
        for (std::size_t i = 1; i < notes.size(); ++i)
        {
            const int interval = ((notes[i] - bass) % divisions + divisions) % divisions;
            if (std::abs (interval - fifth) <= tolerance)
                return bass + interval - divisions;
        }
        return bass;
    }

    std::vector<int> upperVoices (const std::vector<int>& notes)
    {
        auto upper = notes;
        if (upper.size() >= 2)
            upper.erase (upper.begin());
        return upper;
    }

    // Strong beat of a 4-beat cell (beat 1), medium (beat 3), weak (others).
    float accent (double start, float strong, float medium, float weak)
    {
        const double inCell = std::fmod (start, 4.0);
        if (std::abs (inCell) < kEps)
            return strong;
        if (std::abs (inCell - 2.0) < kEps)
            return medium;
        return weak;
    }
} // namespace

std::string_view accompanimentName (AccompanimentStyle style)
{
    for (const auto& s : kStyles)
        if (s.style == style)
            return s.name;
    return kStyles[0].name;
}

std::string_view accompanimentId (AccompanimentStyle style)
{
    for (const auto& s : kStyles)
        if (s.style == style)
            return s.id;
    return kStyles[0].id;
}

AccompanimentStyle accompanimentFromId (std::string_view id)
{
    for (const auto& s : kStyles)
        if (s.id == id)
            return s.style;
    return AccompanimentStyle::block;
}

std::vector<AccompanimentEvent> realiseStrokes (const std::vector<int>& voicing, double beats, const std::vector<ChordStroke>& strokes,
                                                double tremoloStep)
{
    std::vector<AccompanimentEvent> events;
    for (const auto& s : strokes)
    {
        const double start = static_cast<double> (s.start) / kTicksPerQuarter;
        if (s.start < 0 || s.length <= 0 || start >= beats - kEps)
            continue;
        std::vector<int> struck;
        for (std::size_t i = 0; i < voicing.size() && i < 32; ++i)
            if (s.notes == 0 || (s.notes >> i & 1u) != 0)
                struck.push_back (voicing[i]);
        if (struck.empty())
            continue;
        const double length = static_cast<double> (s.length) / kTicksPerQuarter;
        if (s.gesture == ChordGesture::tremolo)
        {
            const auto strikes = realiseTremolo (struck, start, length, tremoloStep);
            events.insert (events.end(), strikes.begin(), strikes.end());
        }
        else
            events.push_back ({ std::move (struck), start, length, 0.55f, false, s.gesture == ChordGesture::rolled });
    }
    std::stable_sort (events.begin(), events.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    return events;
}

double tremoloStepFor (double quartersPerMinute) noexcept
{
    // A pianist plays about a dozen strokes a second.
    for (const double step : { 0.125, 1.0 / 6.0, 0.25 })
        if (quartersPerMinute <= 14.0 * 60.0 * step)
            return step;
    return 1.0 / 3.0;
}

std::vector<AccompanimentEvent> realiseTremolo (const std::vector<int>& notes, double start, double length, double tremoloStep, float velocity)
{
    std::vector<AccompanimentEvent> events;
    if (notes.empty() || ! (tremoloStep > kEps))
        return events;
    auto sorted = notes;
    std::sort (sorted.begin(), sorted.end());
    const auto middle = sorted.begin() + static_cast<std::ptrdiff_t> (sorted.size() / 2);
    const std::vector<int> low (sorted.begin(), middle), high (middle, sorted.end());
    const int strokes = std::max (1, static_cast<int> (std::lround (length / tremoloStep)));
    const double step = length / strokes;
    for (int i = 0; i < strokes; ++i)
        events.push_back ({ i % 2 == 0 && ! low.empty() ? low : high, start + i * step, step, i == 0 ? velocity * 1.15f : velocity, false });
    return events;
}

std::vector<AccompanimentEvent> realiseAccompaniment (const std::vector<int>& voicing, double beats,
                                                      AccompanimentStyle style, int divisions, double tremoloStep)
{
    std::vector<AccompanimentEvent> events;
    if (voicing.empty() || ! (beats > kEps))
        return events;

    auto notes = voicing;
    std::sort (notes.begin(), notes.end());
    notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
    const auto n = notes.size();

    auto add = [&] (std::vector<int> struck, double start, double length, float velocity, bool up = false)
    {
        if (start < beats - kEps && ! struck.empty())
            events.push_back ({ std::move (struck), start, std::min (length, beats - start), velocity, up });
    };

    switch (style)
    {
        case AccompanimentStyle::block:
        case AccompanimentStyle::written: // the strokes are the caller's: see realiseStrokes
            add (notes, 0.0, beats, 0.75f);
            break;

        case AccompanimentStyle::rolled:
            add (notes, 0.0, beats, 0.75f);
            events.back().rolled = true;
            break;

        case AccompanimentStyle::tremolo:
            events = realiseTremolo (notes, 0.0, beats, tremoloStep, 0.6f);
            break;

        case AccompanimentStyle::repeated:
            for (double b = 0.0; b < beats - kEps; b += 1.0)
                add (notes, b, 1.0, accent (b, 0.78f, 0.7f, 0.64f));
            break;

        case AccompanimentStyle::arpeggioUp:
        case AccompanimentStyle::arpeggioUpDown:
        {
            // Index sequence of one cycle: 0 1 2 3 (up) or 0 1 2 3 2 1 (up and down).
            std::vector<std::size_t> cycle;
            for (std::size_t i = 0; i < n; ++i)
                cycle.push_back (i);
            if (style == AccompanimentStyle::arpeggioUpDown)
                for (std::size_t i = n >= 2 ? n - 2 : 0; i >= 1 && i < n; --i)
                    cycle.push_back (i);

            std::size_t k = 0;
            for (double t = 0.0; t < beats - kEps; t += 0.5, ++k)
            {
                const auto index = cycle[k % cycle.size()];
                add ({ notes[index] }, t, 0.5, index == 0 ? accent (t, 0.8f, 0.72f, 0.66f) : 0.6f);
            }
            holdUntilRepeated (events, beats);
            break;
        }

        case AccompanimentStyle::alberti:
        {
            const int low = notes.front(), high = notes.back();
            const int middle = n >= 3 ? notes[n / 2] : low;
            const int figure[] { low, high, middle, high };
            int k = 0;
            for (double t = 0.0; t < beats - kEps; t += 0.5, ++k)
                add ({ figure[k % 4] }, t, 0.5, k % 4 == 0 ? accent (t, 0.74f, 0.68f, 0.64f) : 0.56f);
            break;
        }

        case AccompanimentStyle::bassChord:
        {
            const int altBass = alternateBass (notes, divisions);
            const auto upper = upperVoices (notes);
            int beat = 0;
            for (double b = 0.0; b < beats - kEps; b += 1.0, ++beat)
            {
                if (n == 1 || beat % 2 == 0)
                    add ({ beat % 4 == 2 ? altBass : notes.front() }, b, 1.0, 0.8f);
                else
                    add (upper, b, 0.8, 0.62f);
            }
            break;
        }

        case AccompanimentStyle::comping:
            // Charleston: beat 1, then the "and" of 2 anticipating beat 3; beats 3 and 4 left to breathe.
            for (double cell = 0.0; cell < beats - kEps; cell += 4.0)
            {
                add (notes, cell, 0.9, 0.68f);
                add (notes, cell + 1.5, 1.0, 0.76f);
            }
            break;

        case AccompanimentStyle::strumming:
        {
            // D . D U . U D U  (eighth notes), down strokes accented on the beat.
            struct Stroke { double at; bool up; };
            constexpr Stroke pattern[] { { 0.0, false }, { 1.0, false }, { 1.5, true }, { 2.5, true }, { 3.0, false }, { 3.5, true } };
            const auto upper = upperVoices (notes);
            for (double cell = 0.0; cell < beats - kEps; cell += 4.0)
                for (const auto& s : pattern)
                    add (s.up ? upper : notes, cell + s.at, 0.5,
                         s.up ? 0.55f : (s.at == 0.0 ? 0.82f : 0.7f), s.up);
            holdUntilNext (events, beats);
            break;
        }
    }

    std::stable_sort (events.begin(), events.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    return events;
}

} // namespace mbox::theory
