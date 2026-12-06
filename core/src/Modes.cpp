#include "mbox/theory/Modes.h"

#include "mbox/theory/NoteNaming.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <optional>
#include <utility>

namespace mbox::theory::modes
{

namespace
{
    constexpr std::array kMajorCents { 0, 200, 400, 500, 700, 900, 1100 };
    constexpr std::array kChromaticNames { "1", "b2", "2", "b3", "3", "4", "#4", "5", "b6", "6", "b7", "7" };
    constexpr std::array kRomanUpper { "I", "II", "III", "IV", "V", "VI", "VII" };
    constexpr std::array kRomanLower { "i", "ii", "iii", "iv", "v", "vi", "vii" };

    std::string accidentals (int halfSemitones)
    {
        // halfSemitones: signed count of quarter tones (2 = one sharp).
        std::string s;
        if (std::abs (halfSemitones) % 2 == 1)
            s += halfSemitones < 0 ? "\xC2\xBD" "b" : "\xC2\xBD" "#"; // ½b / ½#
        const int whole = std::abs (halfSemitones) / 2;
        for (int i = 0; i < whole; ++i)
            s += halfSemitones < 0 ? "b" : "#";
        return s;
    }

    std::string centsSuffix (double rest)
    {
        const int c = static_cast<int> (std::lround (rest));
        if (std::abs (c) < 6)
            return {};
        return (c > 0 ? "+" : "-") + std::to_string (std::abs (c)) + "\xC2\xA2"; // ¢
    }

    double centsOf (int steps, int divisions) { return 1200.0 * steps / divisions; }

    /** Chromatic semitone of the tuning in steps (7 fifths - 4 octaves), <= 0 when the fifth chain does not spell it. */
    int chroma (int divisions)
    {
        return 7 * edo::fifth (divisions) - 4 * divisions;
    }

    int naturalStep (int letter, int divisions)
    {
        constexpr std::array kFifths { 0, 2, 4, -1, 1, 3, 5 }; // C D E F G A B on the chain of fifths
        return modN (kFifths[static_cast<std::size_t> (modN (letter, 7))] * edo::fifth (divisions), divisions);
    }

    /** Accidental for a signed offset in steps, empty optional when it cannot be written; cost in half accidentals. */
    std::optional<std::pair<std::string, int>> accidentalFor (int offset, int divisions)
    {
        const int c = chroma (divisions);
        if (c <= 0)
            return std::nullopt;
        if (offset % c == 0 && std::abs (offset / c) <= 2)
            return std::pair { accidentals (2 * offset / c), 2 * std::abs (offset / c) };
        if (c % 2 == 0 && offset % (c / 2) == 0 && std::abs (offset / (c / 2)) <= 3)
            return std::pair { accidentals (offset / (c / 2)), std::abs (offset / (c / 2)) };
        return std::nullopt;
    }

    int signedOffset (int from, int to, int divisions)
    {
        int d = modN (to - from, divisions);
        if (d > divisions / 2)
            d -= divisions;
        return d;
    }
} // namespace

std::string noteName (PitchClass pc)
{
    const int n = pc.divisions();
    std::optional<std::pair<std::string, int>> best;
    int bestLetter = 0;
    for (int letter = 0; letter < 7; ++letter)
        if (const auto acc = accidentalFor (signedOffset (naturalStep (letter, n), pc.value(), n), n))
            if (! best || acc->second < best->second
                || (acc->second == best->second && acc->first.find ('#') != std::string::npos))
            {
                best = acc;
                bestLetter = letter;
            }

    if (! best)
        return pc.name();
    return letterName (bestLetter) + best->first;
}

std::vector<std::string> noteNames (const Scale& scale)
{
    std::vector<std::string> out;
    const int n = scale.divisions();
    if (scale.numDegrees() == 7 && chroma (n) > 0)
    {
        std::optional<int> bestCost;
        for (int tonicLetter = 0; tonicLetter < 7; ++tonicLetter)
        {
            std::vector<std::string> names;
            int cost = 0;
            for (int i = 0; i < 7; ++i)
            {
                const int letter = tonicLetter + i;
                const auto acc = accidentalFor (signedOffset (naturalStep (letter, n), scale.degree (i).value(), n), n);
                if (! acc || acc->second > 2) // a double accidental means the scale is not read on 7 letters
                {
                    cost = -1;
                    break;
                }
                cost += acc->second;
                names.push_back (letterName (letter) + acc->first);
            }
            if (cost >= 0 && (! bestCost || cost < *bestCost))
            {
                bestCost = cost;
                out = std::move (names);
            }
        }
        if (bestCost)
            return out;
    }

    for (int i = 0; i < scale.numDegrees(); ++i)
        out.push_back (noteName (scale.degree (i)));
    return out;
}

std::string intervalLabel (int steps, int divisions, int degreeIndex)
{
    divisions = clampDivisions (divisions);
    const double cents = centsOf (modN (steps, divisions), divisions);
    steps = modN (steps, divisions);

    // Tunings spelled on their chain of fifths (12, 19, 24, 31...): accidentals in the tuning's own
    // chromatic semitone, relative to its own major scale, so the 19-TET major third is "3", not "3-21¢".
    if (chroma (divisions) > 0)
    {
        const auto major = scales::major.stepsIn (divisions);
        auto spell = [&] (int degree) -> std::optional<std::pair<std::string, int>>
        {
            if (auto acc = accidentalFor (steps - major[static_cast<std::size_t> (degree)], divisions))
                return std::pair { acc->first + std::to_string (degree + 1), acc->second };
            return std::nullopt;
        };

        if (degreeIndex >= 0 && degreeIndex < 7)
        {
            if (const auto s = spell (degreeIndex))
                return s->first;
        }
        else
        {
            // Simplest degree; on ties flats win, except #4 (over b5).
            std::optional<std::pair<std::string, int>> best;
            for (int d = 0; d < 7; ++d)
                if (const auto s = spell (d))
                {
                    const bool better = ! best || s->second < best->second
                                     || (s->second == best->second && best->first.find ('#') != std::string::npos
                                         && best->first != "#4")
                                     || (s->second == best->second && s->first == "#4");
                    if (better)
                        best = s;
                }
            if (best && best->second <= 2)
                return best->first;
        }
    }

    if (degreeIndex >= 0 && degreeIndex < 7)
    {
        const double diff = cents - kMajorCents[static_cast<std::size_t> (degreeIndex)];
        const int quarters = static_cast<int> (std::lround (diff / 50.0));
        // Quarter tones only count when they are close (neutral intervals); otherwise whole accidentals + cents.
        int q = quarters;
        if (std::abs (q) % 2 == 1 && std::abs (diff - q * 50.0) > 15.0)
            q = static_cast<int> (std::lround (diff / 100.0)) * 2;
        return accidentals (q) + std::to_string (degreeIndex + 1) + centsSuffix (diff - q * 50.0);
    }

    // By the nearest chromatic interval.
    const int quarters = static_cast<int> (std::lround (cents / 50.0));
    if (quarters % 2 != 0 && std::abs (cents - quarters * 50.0) <= 15.0)
    {
        // Neutral interval: half flat of the natural step above ("½b3" = 350 cents), else half sharp of the one below.
        const int above = (quarters + 1) / 2, below = above - 1;
        const auto aboveName = std::string (kChromaticNames[static_cast<std::size_t> (modN (above, 12))]);
        const std::string label = (above < 12 && aboveName.size() == 1)
                                    ? "\xC2\xBD" "b" + aboveName
                                    : "\xC2\xBD" "#" + std::string (kChromaticNames[static_cast<std::size_t> (modN (below, 12))]);
        return label + centsSuffix (cents - quarters * 50.0);
    }
    const int semis = static_cast<int> (std::lround (cents / 100.0));
    return std::string (kChromaticNames[static_cast<std::size_t> (modN (semis, 12))]) + centsSuffix (cents - semis * 100.0);
}

std::vector<Degree> degrees (const Scale& scale)
{
    const auto steps = scale.steps();
    const int n = scale.divisions();
    auto build = [&] (bool byDegree)
    {
        std::vector<Degree> out;
        for (std::size_t i = 0; i < steps.size(); ++i)
            out.push_back ({ steps[i], centsOf (steps[i], n), intervalLabel (steps[i], n, byDegree ? static_cast<int> (i) : -1) });
        return out;
    };

    if (steps.size() != 7)
        return build (false);

    // Read by degree number (Lydian #4, Altered b4) unless the scale needs many double accidentals
    // or cents for that: then it is not a 7-letter scale (19-TET kleismic...).
    auto out = build (true);
    int awkward = 0;
    for (const auto& d : out)
        if (d.label.find ("bb") != std::string::npos || d.label.find ("##") != std::string::npos
            || d.label.find ("\xC2\xA2") != std::string::npos)
            ++awkward;
    return awkward > 1 ? build (false) : out;
}

std::vector<int> stepPattern (const Scale& scale)
{
    const auto steps = scale.steps();
    std::vector<int> out;
    for (std::size_t i = 0; i < steps.size(); ++i)
        out.push_back ((i + 1 < steps.size() ? steps[i + 1] : scale.divisions()) - steps[i]);
    return out;
}

std::vector<int> characteristicDegrees (const Scale& scale)
{
    if (scale.numDegrees() != 7)
        return {};

    const auto steps = scale.steps();
    const int n = scale.divisions();
    const auto major = scales::major.stepsIn (n);
    const auto minor = scales::naturalMinor.stepsIn (n);

    auto differences = [&] (const std::vector<int>& ref)
    {
        std::vector<int> d;
        for (std::size_t i = 0; i < 7; ++i)
            if (steps[i] != ref[i])
                d.push_back (static_cast<int> (i));
        return d;
    };

    const auto fromMajor = differences (major);
    const auto fromMinor = differences (minor);
    // The reference shares the third when possible (Dorian is a minor mode, Lydian a major one).
    // Only meaningful for modes close to major / minor (at most three altered degrees).
    const bool majorThird = steps[2] == major[2];
    const bool minorThird = steps[2] == minor[2];
    auto limited = [] (std::vector<int> d) { return d.size() <= 3 ? d : std::vector<int> {}; };
    if (majorThird && ! minorThird) return limited (fromMajor);
    if (minorThird && ! majorThird) return limited (fromMinor);
    return limited (fromMajor.size() <= fromMinor.size() ? fromMajor : fromMinor);
}

double brightness (const std::vector<int>& steps, int divisions)
{
    if (steps.empty())
        return 0.0;
    double sum = 0.0;
    for (const int s : steps)
        sum += centsOf (s, divisions);
    return sum / static_cast<double> (steps.size());
}

std::vector<Rotation> modesOf (const ScaleType& type, int divisions)
{
    std::vector<Rotation> out;
    const auto steps = type.stepsIn (divisions);
    if (steps.empty())
        return out;

    for (int r = 0; r < static_cast<int> (steps.size()); ++r)
    {
        auto rot = scales::rotated (steps, r, divisions);
        if (std::any_of (out.begin(), out.end(), [&] (const Rotation& m) { return m.steps == rot; }))
            continue;
        Rotation m;
        m.rotation = r;
        m.type = &scales::modeOf (type, r);
        m.brightness = brightness (rot, divisions);
        m.steps = std::move (rot);
        out.push_back (std::move (m));
    }
    return out;
}

std::vector<DegreeChord> chordsOnDegrees (const Scale& scale, int size)
{
    std::vector<DegreeChord> out;
    if (scale.numDegrees() != 7 || size < 2)
        return out;

    const int n = scale.divisions();
    for (int d = 0; d < 7; ++d)
    {
        DegreeChord dc;
        dc.degree = d;
        auto set = PitchClassSet::withDivisions (n);
        for (int k = 0; k < size; ++k)
        {
            const auto pc = scale.degree (d + 2 * k);
            dc.notes.push_back (pc);
            set.insert (pc);
        }

        const auto root = dc.notes.front();
        for (const auto& c : identifyChords (set, root))
            if (c.root() == root)
            {
                dc.chord = c;
                break;
            }
        if (dc.chord)
        {
            dc.symbol = dc.chord->symbol();
        }
        else
        {
            // No usual name (microtonal chords): its notes, spelled in the tuning.
            for (const auto& pc : dc.notes)
                dc.symbol += (dc.symbol.empty() ? "" : " ") + noteName (pc);
        }

        // Numeral: case from the third (major-ish = upper), ° / + from the fifth.
        const double third = centsOf (root.intervalTo (dc.notes[1]), n);
        const double fifth = size >= 3 ? centsOf (root.intervalTo (dc.notes[2]), n) : 700.0;
        const auto idx = static_cast<std::size_t> (d);
        dc.numeral = third >= 350.0 ? kRomanUpper[idx] : kRomanLower[idx];
        if (fifth < 670.0)       dc.numeral += third < 350.0 && size >= 4 && centsOf (root.intervalTo (dc.notes[3]), n) > 950.0
                                               ? "\xC3\xB8" : "\xC2\xB0"; // ø (m7b5) / °
        else if (fifth > 740.0)  dc.numeral += "+";
        if (size >= 4)
        {
            const double seventh = centsOf (root.intervalTo (dc.notes[3]), n);
            dc.numeral += seventh > 1050.0 && third >= 350.0 ? "M7" : "7";
        }
        out.push_back (std::move (dc));
    }
    return out;
}

} // namespace mbox::theory::modes
