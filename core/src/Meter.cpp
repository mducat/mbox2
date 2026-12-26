#include "mbox/theory/Meter.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <limits>

namespace mbox::theory
{

int TimeSignature::unitTicks() const noexcept
{
    return denominator > 0 ? 4 * kTicksPerQuarter / denominator : kTicksPerQuarter;
}

bool TimeSignature::isValid() const noexcept
{
    return numerator >= 1 && numerator <= 32
        && (denominator == 2 || denominator == 4 || denominator == 8 || denominator == 16);
}

std::string TimeSignature::text() const
{
    return std::to_string (numerator) + "/" + std::to_string (denominator);
}

TimeSignature TimeSignature::fromText (const std::string& text)
{
    TimeSignature t { 0, 0 };
    int* field = &t.numerator;
    bool digits = false;
    for (const char c : text)
    {
        if (std::isdigit (static_cast<unsigned char> (c)))
        {
            *field = *field * 10 + (c - '0');
            digits = true;
            if (*field > 1000)
                return {};
        }
        else if (c == '/' && field == &t.numerator && digits)
        {
            field = &t.denominator;
        }
        else if (! std::isspace (static_cast<unsigned char> (c)))
        {
            return {};
        }
    }
    return t.isValid() ? t : TimeSignature {};
}

const std::vector<TimeSignature>& commonTimeSignatures()
{
    static const std::vector<TimeSignature> all {
        { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 2, 2 },
        { 3, 8 }, { 6, 8 }, { 9, 8 }, { 12, 8 }, { 5, 8 }, { 7, 8 },
    };
    return all;
}

namespace
{
    // Every value written with one symbol, longest first, plain before dotted before triplet at equal length.
    constexpr std::array<NoteValue, 15> kValues {{
        { 96, 96, 0, false },
        { 72, 48, 1, false },
        { 48, 48, 0, false },
        { 36, 24, 1, false },
        { 32, 48, 0, true },
        { 24, 24, 0, false },
        { 18, 12, 1, false },
        { 16, 24, 0, true },
        { 12, 12, 0, false },
        { 9, 6, 1, false },
        { 8, 12, 0, true },
        { 6, 6, 0, false },
        { 4, 6, 0, true },
        { 3, 3, 0, false },
        { 2, 3, 0, true },
    }};
} // namespace

NoteValue noteValueOf (int ticks) noexcept
{
    for (const auto& v : kValues)
        if (v.ticks == ticks)
            return v;
    return { 0, 0, 0, false };
}

std::string noteValueName (int ticks)
{
    const auto v = noteValueOf (ticks);
    if (v.ticks == 0)
        return {};

    std::string name;
    switch (v.base)
    {
        case 96: name = tr ("carrée"); break;
        case 48: name = tr ("ronde"); break;
        case 24: name = tr ("blanche"); break;
        case 12: name = tr ("noire"); break;
        case 6:  name = tr ("croche"); break;
        default: name = tr ("double croche"); break;
    }
    if (v.dots > 0)
        name += tr (" pointée");
    if (v.triplet)
        name += tr (" de triolet");
    return name;
}

std::vector<NoteValue> splitDuration (int start, int length, const TimeSignature& meterIn)
{
    std::vector<NoteValue> result;
    if (length <= 0)
        return result;

    const auto meter = meterIn.isValid() ? meterIn : TimeSignature {};
    const int bar = meter.barTicks();
    const int beat = meter.beatTicks();

    const auto posInBar = [bar] (int t) { return ((t % bar) + bar) % bar; };

    for (int from = start, end = start + length; from < end;)
    {
        // One bar (or what is left of it) at a time.
        const int barEnd = from - posInBar (from) + bar;
        const int to = std::min (end, barEnd);
        const int n = to - from;

        // Fewest symbols, each on the grid of its value (triplets on their own grid), plain values preferred.
        constexpr double kUnreachable = std::numeric_limits<double>::max();
        std::vector<double> cost (static_cast<std::size_t> (n + 1), kUnreachable);
        std::vector<int> choice (static_cast<std::size_t> (n + 1), -1);
        cost[static_cast<std::size_t> (n)] = 0.0;
        for (int off = n - 1; off >= 0; --off)
        {
            const int p = posInBar (from + off);
            for (std::size_t k = 0; k < kValues.size(); ++k)
            {
                const auto& v = kValues[k];
                if (off + v.ticks > n || cost[static_cast<std::size_t> (off + v.ticks)] == kUnreachable)
                    continue;
                const int align = v.triplet ? v.ticks : std::min (v.base, beat);
                double c = 1.0 + cost[static_cast<std::size_t> (off + v.ticks)];
                if (p % align != 0)
                    c += 0.6;
                if (v.triplet)
                    c += 0.4;
                if (v.dots > 0)
                    c += 0.05;
                if (c < cost[static_cast<std::size_t> (off)])
                {
                    cost[static_cast<std::size_t> (off)] = c;
                    choice[static_cast<std::size_t> (off)] = static_cast<int> (k);
                }
            }
        }

        if (cost[0] == kUnreachable)
        {
            // Not writable with the usual values (a single tick...): one piece, drawn with the closest value below.
            NoteValue v { n, 3, 0, false };
            for (const auto& candidate : kValues)
                if (! candidate.triplet && candidate.dots == 0 && candidate.ticks <= n)
                {
                    v.base = candidate.base;
                    break;
                }
            result.push_back (v);
        }
        else
        {
            for (int off = 0; off < n;)
            {
                const auto& v = kValues[static_cast<std::size_t> (choice[static_cast<std::size_t> (off)])];
                result.push_back (v);
                off += v.ticks;
            }
        }
        from = to;
    }
    return result;
}

} // namespace mbox::theory
