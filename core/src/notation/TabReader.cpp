#include "mbox/notation/TabReader.h"
#include "mbox/i18n/Translation.h"

#include "mbox/theory/ChordSymbol.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <optional>
#include <set>

namespace mbox::notation
{

namespace
{
    constexpr int kShortest = theory::kTicksPerQuarter / 2; // an eighth note
    constexpr int kColumnTicks = 2;                         // written systems: an eighth note is three columns

    bool isDigit (char c) { return c >= '0' && c <= '9'; }
    bool isSpace (char c) { return std::isspace (static_cast<unsigned char> (c)) != 0; }

    int numSounding (const std::vector<int>& frets)
    {
        return static_cast<int> (std::count_if (frets.begin(), frets.end(), [] (int f) { return f >= 0; }));
    }

    /** One char per character: the dashes and bars of word processors in ASCII, "?" for any other character. */
    std::string toColumns (std::string_view line)
    {
        std::string out;
        for (std::size_t i = 0; i < line.size();)
        {
            const auto c = static_cast<unsigned char> (line[i]);
            const std::size_t length = c < 0x80 ? 1 : c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : c >= 0xC0 ? 2 : 1;
            const auto character = line.substr (i, length);
            i += length;
            if (length == 1)
                out += c >= 0x80 ? '?' : c == '\t' ? ' ' : static_cast<char> (c);
            else if (character == "\xe2\x80\x93" || character == "\xe2\x80\x94" || character == "\xe2\x80\x92" || character == "\xe2\x80\x90"
                     || character == "\xe2\x80\x91" || character == "\xe2\x88\x92" || character == "\xe2\x94\x80")
                out += '-';
            else if (character == "\xe2\x94\x82" || character == "\xe2\x94\x83" || character == "\xe2\x95\x91")
                out += '|';
            else if (character == "\xc2\xa0")
                out += ' ';
            else
                out += '?';
        }
        return out;
    }

    std::vector<std::string> linesOf (std::string_view text)
    {
        std::vector<std::string> lines (1);
        for (const char c : text)
        {
            if (c == '\n')
                lines.emplace_back();
            else if (c != '\r')
                lines.back() += c;
        }
        return lines;
    }

    // -- Systems ----------------------------------------------------------------

    /** A line of a system: the name of its string and its columns (the name blanked out). */
    struct StringLine
    {
        std::string label;
        std::string columns;
    };

    std::optional<StringLine> readStringLine (const std::string& line)
    {
        StringLine result { {}, toColumns (line) };
        auto& s = result.columns;
        const auto start = s.find_first_not_of (' ');
        if (start == std::string::npos)
            return std::nullopt;

        auto end = start;
        if (const char c = static_cast<char> (std::toupper (static_cast<unsigned char> (s[start]))); c >= 'A' && c <= 'G')
        {
            ++end;
            if (end < s.size() && (s[end] == '#' || s[end] == 'b'))
                ++end;
            result.label = s.substr (start, end - start);
            result.label[0] = c;
            while (end < s.size() && (isDigit (s[end]) || s[end] == ' ' || s[end] == ':') && s.find_first_of ("|-", end) != std::string::npos
                   && s[end] != '-' && s[end] != '|')
                ++end; // "E4|", "E |", "E:"
            if (end >= s.size() || (s[end] != '|' && s[end] != '-'))
                return std::nullopt;
            std::fill (s.begin(), s.begin() + static_cast<std::ptrdiff_t> (end), ' ');
        }

        // "--" or a bar line: "x-10-12-12-11-10" is a shape.
        const auto dashes = std::count (s.begin(), s.end(), '-');
        if (s.find ("--") == std::string::npos && (dashes == 0 || s.find ('|') == std::string::npos))
            return std::nullopt;
        // Words with a dash or two are not a tablature.
        const auto marks = std::count_if (s.begin(), s.end(), [] (char c) { return c == '-' || c == '|' || isDigit (c); });
        const auto filled = std::count_if (s.begin(), s.end(), [] (char c) { return c != ' '; });
        return marks * 2 >= filled ? std::optional (result) : std::nullopt;
    }

    int labelClass (const std::string& label)
    {
        constexpr int natural[] = { 9, 11, 0, 2, 4, 5, 7 }; // A to G
        const int accidental = label.size() < 2 ? 0 : label[1] == '#' ? 1 : -1;
        return instrument::wrap (natural[label[0] - 'A'] + accidental, 12);
    }

    bool labelsMatch (const std::vector<int>& fromLowest, const instrument::TuningPreset& tuning)
    {
        return std::equal (fromLowest.begin(), fromLowest.end(), tuning.openNotes.begin(), tuning.openNotes.end(),
                           [] (int pc, int note) { return pc == instrument::wrap (note, 12); });
    }

    struct NamedColumn
    {
        std::string name;
        int column = 0;
    };

    /** The chord symbols of the line above a system, or nothing when it holds anything else. */
    std::vector<NamedColumn> readNames (const std::string& line)
    {
        std::vector<NamedColumn> names;
        int column = 0;
        for (std::size_t i = 0; i < line.size();)
        {
            if (isSpace (line[i]) || line[i] == '|')
            {
                ++i;
                ++column;
                continue;
            }
            auto end = i;
            while (end < line.size() && ! isSpace (line[end]) && line[end] != '|')
                ++end;
            auto token = line.substr (i, end - i);
            const int width = static_cast<int> (toColumns (token).size());
            const bool held = token.size() > 2 && token.front() == '(' && token.back() == ')'; // held over the bar line
            if (! theory::parseChordSymbol (held ? token.substr (1, token.size() - 2) : token))
                return {};
            if (! held)
                names.push_back ({ std::move (token), column });
            column += width;
            i = end;
        }
        return names;
    }

    struct Event
    {
        std::vector<int> frets;
        int column = 0;
        bool picked = false; // has a note picked alone
        std::string name;
    };

    bool compatible (const std::vector<int>& a, const std::vector<int>& b)
    {
        for (std::size_t s = 0; s < a.size(); ++s)
            if (a[s] >= 0 && b[s] >= 0 && a[s] != b[s])
                return false;
        return true;
    }

    bool holds (const std::vector<int>& all, const std::vector<int>& part)
    {
        for (std::size_t s = 0; s < all.size(); ++s)
            if (part[s] >= 0 && part[s] != all[s])
                return false;
        return true;
    }

    /** `b`, played after `a`, belongs to the same chord. */
    bool sameChord (const Event& a, const Event& b)
    {
        return compatible (a.frets, b.frets) && (a.picked || b.picked || holds (a.frets, b.frets) || holds (b.frets, a.frets));
    }

    void merge (std::vector<Event>& events, Event next)
    {
        if (events.empty() || ! sameChord (events.back(), next))
        {
            events.push_back (std::move (next));
            return;
        }
        auto& last = events.back();
        for (std::size_t s = 0; s < last.frets.size(); ++s)
            last.frets[s] = std::max (last.frets[s], next.frets[s]);
        last.picked = last.picked || next.picked;
        if (last.name.empty())
            last.name = std::move (next.name);
    }

    struct Number
    {
        int string = 0, fret = 0, first = 0, last = 0; // columns
    };

    /** What is played between two bar lines (columns [from, to)), a chord per event. `strings`: from the lowest. */
    std::vector<Event> readBar (const std::vector<StringLine>& strings, int from, int to, int maxFret,
                                const std::vector<NamedColumn>& names, ParsedTab& out)
    {
        std::vector<Number> numbers;
        for (int s = 0; s < static_cast<int> (strings.size()); ++s)
        {
            const auto& columns = strings[static_cast<std::size_t> (s)].columns;
            const int end = std::min (to, static_cast<int> (columns.size()));
            for (int i = from; i < end; ++i)
            {
                if (! isDigit (columns[static_cast<std::size_t> (i)]))
                    continue;
                int j = i, value = 0;
                // "12" is the twelfth fret; "35" (above the neck) is two notes.
                while (j < end && isDigit (columns[static_cast<std::size_t> (j)])
                       && (j == i || (value > 0 && value * 10 + columns[static_cast<std::size_t> (j)] - '0' <= maxFret)))
                    value = value * 10 + columns[static_cast<std::size_t> (j++)] - '0';
                if (value <= maxFret)
                    numbers.push_back ({ s, value, i, j - 1 });
                i = j - 1;
            }
        }
        std::stable_sort (numbers.begin(), numbers.end(), [] (const Number& a, const Number& b) { return a.first < b.first; });

        // Numbers over the same columns are played together ("10" over "-9").
        std::vector<Event> strokes;
        int last = -1;
        for (const auto& number : numbers)
        {
            const auto string = static_cast<std::size_t> (number.string);
            if (strokes.empty() || number.first > last || strokes.back().frets[string] >= 0)
            {
                strokes.push_back ({ std::vector<int> (strings.size(), -1), number.first, false, {} });
                last = number.last;
            }
            strokes.back().frets[string] = number.fret;
            last = std::max (last, number.last);
        }
        for (auto& stroke : strokes)
            stroke.picked = numSounding (stroke.frets) == 1;

        std::vector<Event> chords;
        for (auto& stroke : strokes)
            merge (chords, std::move (stroke));

        // A note alone is not a chord: what is before it goes on.
        std::vector<Event> result;
        std::optional<int> pickup;
        for (auto& chord : chords)
        {
            if (numSounding (chord.frets) < 2)
            {
                ++out.loneNotes;
                if (result.empty() && ! pickup)
                    pickup = chord.column;
                continue;
            }
            if (result.empty() && pickup)
                chord.column = *pickup;
            merge (result, std::move (chord));
        }

        // Each name goes to the last chord that starts under it or before it.
        for (const auto& name : names)
        {
            if (name.column < from - 1 || name.column >= to || result.empty())
                continue;
            auto* target = &result.front();
            for (auto& chord : result)
                if (chord.column <= name.column + 1)
                    target = &chord;
            if (target->name.empty())
                target->name = name.name;
        }
        return result;
    }

    struct Bar
    {
        std::vector<Event> events;
        int from = 0, to = 0;
    };

    /** Start of each event in ticks: on the coarsest grid that the columns fit, else shared equally. */
    std::vector<int> onsets (const Bar& bar, int lead, const theory::TimeSignature& meter)
    {
        const int barTicks = meter.barTicks();
        const double columnTicks = static_cast<double> (barTicks) / std::max (1, bar.to - bar.from - lead);
        for (const int grid : { barTicks, meter.beatTicks(), meter.unitTicks(), kShortest })
            for (const double tolerance : { 1.01, grid == kShortest ? 1e9 : 1.01 }) // the finest grid takes what is left
            {
                if (grid < kShortest || barTicks % grid != 0)
                    continue;
                std::vector<int> result;
                bool fits = true;
                for (const auto& event : bar.events)
                {
                    const double ticks = std::max (0.0, (event.column - bar.from - lead) * columnTicks);
                    const int onset = static_cast<int> (std::lround (ticks / grid)) * grid;
                    fits = fits && std::abs (ticks - onset) <= tolerance * columnTicks && onset < barTicks
                        && (result.empty() || onset > result.back());
                    result.push_back (onset);
                }
                if (fits)
                    return result;
            }

        std::vector<int> result;
        for (std::size_t i = 0; i < bar.events.size(); ++i)
            result.push_back (static_cast<int> (i) * barTicks / static_cast<int> (bar.events.size()));
        return result;
    }

    /** Adds time to the last chord; past two bars it is written again. */
    void hold (std::vector<TabChord>& chords, int ticks, int barTicks)
    {
        if (chords.empty() || ticks <= 0)
            return;
        if (chords.back().ticks + ticks <= 2 * barTicks)
            chords.back().ticks += ticks;
        else
        {
            auto again = chords.back();
            again.ticks = ticks;
            chords.push_back (std::move (again));
        }
    }

    struct System
    {
        std::vector<StringLine> strings; // as written, from the top
        std::vector<NamedColumn> names;
    };

    /** The strings from the lowest, once their order is known from their names. */
    void orderStrings (System& system, const instrument::TuningPreset& tuning, ParsedTab& out)
    {
        auto& strings = system.strings;
        std::reverse (strings.begin(), strings.end());
        if (std::any_of (strings.begin(), strings.end(), [] (const StringLine& s) { return s.label.empty(); }))
            return;

        std::vector<int> classes;
        std::string written;
        for (const auto& s : strings)
        {
            classes.push_back (labelClass (s.label));
            written += s.label;
        }
        const std::vector<int> flipped (classes.rbegin(), classes.rend());
        if (labelsMatch (classes, tuning))
            return;
        if (labelsMatch (flipped, tuning))
        {
            std::reverse (strings.begin(), strings.end());
            return;
        }
        for (const bool upsideDown : { false, true })
            for (const auto* preset : instrument::stringTunings::presets())
                if (labelsMatch (upsideDown ? flipped : classes, *preset))
                {
                    if (upsideDown)
                        std::reverse (strings.begin(), strings.end());
                    out.writtenFor = preset;
                    return;
                }
        if (out.errors.empty() || out.errors.back().token != written)
            out.errors.push_back ({ written, tr ("accordage inconnu, lu dans celui de l'instrument choisi") });
    }

    void readSystems (std::vector<System> systems, const instrument::TuningPreset& tuning, const theory::TimeSignature& meter,
                      int maxFret, ParsedTab& out)
    {
        std::vector<Bar> bars;
        bool anyBarLine = false;
        for (auto& system : systems)
        {
            orderStrings (system, tuning, out);
            int width = 0;
            for (const auto& s : system.strings)
                width = std::max (width, static_cast<int> (s.columns.size()));

            const auto isBarLine = [&] (int column)
            {
                const auto count = std::count_if (system.strings.begin(), system.strings.end(), [&] (const StringLine& s)
                                                  { return column < static_cast<int> (s.columns.size()) && s.columns[static_cast<std::size_t> (column)] == '|'; });
                return 2 * count > static_cast<int> (system.strings.size());
            };
            int from = 0;
            for (int column = 0; column <= width; ++column)
            {
                const bool barLine = column < width && isBarLine (column);
                if (column < width && ! barLine)
                    continue;
                // The names of the strings, or "x2" after the last bar, are not a bar.
                const bool isBar = std::any_of (system.strings.begin(), system.strings.end(), [&] (const StringLine& s)
                                                { return s.columns.substr (std::min (s.columns.size(), static_cast<std::size_t> (from)),
                                                                           static_cast<std::size_t> (column - from)).find ('-') != std::string::npos; });
                if (isBar)
                {
                    while (from < column && std::all_of (system.strings.begin(), system.strings.end(), [&] (const StringLine& s)
                                                         { return from >= static_cast<int> (s.columns.size()) || s.columns[static_cast<std::size_t> (from)] == ' '; }))
                        ++from;
                    bars.push_back ({ readBar (system.strings, from, column, maxFret, system.names, out), from, column });
                    anyBarLine = anyBarLine || (barLine && column + 1 < width);
                }
                from = column + 1;
            }
        }

        if (! anyBarLine && systems.size() == 1)
        {
            // No bar to share: a bar per chord.
            for (auto& bar : bars)
                if (bar.events.size() > 1)
                {
                    for (auto& e : bar.events)
                        out.chords.push_back ({ std::move (e.frets), std::move (e.name), 0 });
                    bar.events.clear();
                }
            if (! out.chords.empty())
                return;
        }

        int lead = 1000; // columns between a bar line and the first beat
        for (const auto& bar : bars)
            if (! bar.events.empty())
                lead = std::min (lead, bar.events.front().column - bar.from);

        const int barTicks = meter.barTicks();
        for (auto& bar : bars)
        {
            if (bar.events.empty())
            {
                hold (out.chords, barTicks, barTicks);
                continue;
            }
            auto starts = onsets (bar, lead, meter);
            if (out.chords.empty())
                starts.front() = 0;
            hold (out.chords, starts.front(), barTicks);
            starts.push_back (barTicks);
            for (std::size_t i = 0; i < bar.events.size(); ++i)
                out.chords.push_back ({ std::move (bar.events[i].frets), std::move (bar.events[i].name), starts[i + 1] - starts[i] });
        }
        for (auto& chord : out.chords)
            if (chord.ticks == barTicks)
                chord.ticks = 0;
    }

    // -- Shapes -------------------------------------------------------------------

    /** "x", "0", "12", "(10)". */
    std::optional<int> readFret (std::string_view s)
    {
        if (s.size() > 2 && s.front() == '(' && s.back() == ')')
            s = s.substr (1, s.size() - 2);
        if (s == "x" || s == "X")
            return -1;
        if (s == "o" || s == "O")
            return 0;
        if (s.empty() || s.size() > 3 || ! std::all_of (s.begin(), s.end(), isDigit))
            return std::nullopt;
        return std::stoi (std::string (s));
    }

    std::vector<std::string_view> split (std::string_view s, std::string_view separators)
    {
        std::vector<std::string_view> parts;
        for (std::size_t from = 0; from <= s.size();)
        {
            const auto to = std::min (s.size(), s.find_first_of (separators, from));
            parts.push_back (s.substr (from, to - from));
            from = to + 1;
        }
        return parts;
    }

    /** The frets of a token: "x02210", "x(10)(12)(12)(11)(10)", "x-10-12-12-11-10"; nothing when it is not made of frets. */
    std::optional<std::vector<int>> readShape (std::string_view token)
    {
        std::vector<int> frets;
        if (token.find_first_of ("-,") != std::string_view::npos)
        {
            for (const auto part : split (token, "-,"))
                if (const auto fret = readFret (part))
                    frets.push_back (*fret);
                else
                    return std::nullopt;
            return frets;
        }
        for (std::size_t i = 0; i < token.size();)
        {
            const auto close = token[i] == '(' ? token.find (')', i) : i;
            const auto fret = close == std::string_view::npos ? std::nullopt : readFret (token.substr (i, close - i + 1));
            if (! fret)
                return std::nullopt;
            frets.push_back (*fret);
            i = close + 1;
        }
        return frets.empty() ? std::nullopt : std::optional (frets);
    }

    struct Item
    {
        TabChord chord;
        int shares = 1;
    };

    void readShapes (std::string_view text, int numStrings, const theory::TimeSignature& meter, int maxFret, ParsedTab& out)
    {
        std::vector<std::string> tokens;
        for (const char c : text)
        {
            if (isSpace (c) || c == ';')
                tokens.emplace_back();
            else if (c == '|')
            {
                tokens.emplace_back ("|");
                tokens.emplace_back();
            }
            else if (tokens.empty())
                tokens.emplace_back (1, c);
            else
                tokens.back() += c;
        }
        for (auto& t : tokens)
            while (! t.empty() && t.back() == ',')
                t.pop_back();
        std::erase_if (tokens, [] (const std::string& t) { return t.empty(); });

        const bool hasBars = std::find (tokens.begin(), tokens.end(), "|") != tokens.end();
        std::vector<std::vector<Item>> bars (1);
        std::string name;
        const auto dropName = [&]
        {
            if (! name.empty())
                out.errors.push_back ({ name, tr ("pas de doigté après ce nom") });
            name.clear();
        };
        const auto add = [&] (std::vector<int> frets, const std::string& token)
        {
            if (static_cast<int> (frets.size()) != numStrings)
                out.errors.push_back ({ token, std::to_string (frets.size()) + (i18n::isPlural (frets.size()) ? trf (" cordes au lieu de ", frets.size()) : tr (" corde au lieu de ")) + std::to_string (numStrings) });
            else if (*std::max_element (frets.begin(), frets.end()) > maxFret)
                out.errors.push_back ({ token, tr ("case au-delà du manche") });
            else if (numSounding (frets) < 2)
                out.errors.push_back ({ token, tr ("il faut au moins deux notes") });
            else
                bars.back().push_back ({ { std::move (frets), name, 0 }, 1 });
            name.clear();
        };

        for (std::size_t i = 0; i < tokens.size(); ++i)
        {
            const auto& token = tokens[i];
            auto& bar = bars.back();
            if (token == "|")
            {
                dropName();
                if (! bar.empty())
                    bars.emplace_back();
                continue;
            }
            if (token == "%" || token == "/" || token == "." || token == "-" || token == "_")
            {
                dropName();
                const auto* before = bars.size() > 1 ? &bars[bars.size() - 2] : nullptr;
                if (token == "%" && hasBars && bar.empty() && before != nullptr)
                {
                    auto same = *before;
                    bar = std::move (same);
                }
                else if (token == "%" && ! hasBars && ! bar.empty())
                    bar.push_back (Item (bar.back()));
                else if (token != "%" && ! bar.empty())
                    ++bar.back().shares;
                else if (token != "%" && before != nullptr)
                {
                    auto held = before->back();
                    held.shares = 1;
                    bar.push_back (std::move (held));
                }
                else
                    out.errors.push_back ({ token, tr ("rien à prolonger ou à répéter") });
                continue;
            }

            // "x 0 2 2 1 0": a string per token.
            std::vector<int> spaced;
            while (i + spaced.size() < tokens.size() && static_cast<int> (spaced.size()) < numStrings)
                if (const auto fret = readFret (tokens[i + spaced.size()]))
                    spaced.push_back (*fret);
                else
                    break;
            if (static_cast<int> (spaced.size()) == numStrings)
            {
                i += spaced.size() - 1;
                add (std::move (spaced), token);
                continue;
            }

            if (auto frets = readShape (token))
            {
                add (std::move (*frets), token);
                continue;
            }

            // "Am:x02210", "Am=x02210", or the name alone before its shape.
            if (const auto at = token.find_first_of (":="); at != std::string::npos && at + 1 < token.size())
                if (auto frets = readShape (std::string_view (token).substr (at + 1)); frets && theory::parseChordSymbol (token.substr (0, at)))
                {
                    dropName();
                    name = token.substr (0, at);
                    add (std::move (*frets), token);
                    continue;
                }
            auto symbol = token;
            if (symbol.back() == ':' || symbol.back() == '=')
                symbol.pop_back();
            dropName();
            if (theory::parseChordSymbol (symbol))
                name = symbol;
            else
                out.errors.push_back ({ token, tr ("ni un doigté ni un accord") });
        }
        dropName();

        for (const auto& bar : bars)
        {
            std::vector<int> parts;
            if (hasBars && ! bar.empty())
            {
                int shares = 0;
                for (const auto& item : bar)
                    shares += item.shares;
                parts = theory::barShares (meter, shares);
            }
            std::size_t part = 0;
            for (const auto& item : bar)
            {
                auto chord = item.chord;
                if (! hasBars)
                    chord.ticks = item.shares == 1 ? 0 : item.shares * meter.barTicks();
                else if (bar.size() > 1)
                    for (int k = 0; k < item.shares; ++k)
                        chord.ticks += parts[part++];
                out.chords.push_back (std::move (chord));
            }
        }
    }
} // namespace

std::vector<std::string> tabStringNames (const instrument::TuningPreset& tuning)
{
    constexpr const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    std::vector<std::string> result;
    for (const int note : tuning.openNotes)
        result.emplace_back (names[instrument::wrap (note, 12)]);
    if (result.size() > 1 && result.front() == result.back())
        for (auto& c : result.back())
            c = static_cast<char> (std::tolower (static_cast<unsigned char> (c)));
    return result;
}

ParsedTab parseTab (std::string_view text, const instrument::TuningPreset& tuning, const theory::TimeSignature& meter, int maxFret)
{
    ParsedTab out;
    const auto lines = linesOf (text);

    // Lines of strings one under the other, by blocks. An instrument whose name is written on them may have another number of strings.
    std::vector<System> systems;
    bool anyBlock = false;
    for (std::size_t i = 0; i < lines.size();)
    {
        std::vector<StringLine> block;
        while (i + block.size() < lines.size())
            if (auto line = readStringLine (lines[i + block.size()]))
                block.push_back (std::move (*line));
            else
                break;
        if (block.size() < 3)
        {
            i += block.size() + 1;
            continue;
        }
        anyBlock = true;

        // Several systems without a blank line between them.
        std::size_t height = tuning.openNotes.size();
        if (block.size() % height != 0)
            for (const auto* preset : instrument::stringTunings::presets())
                if (preset->openNotes.size() == block.size())
                    height = block.size();
        if (block.size() % height != 0 || (height != tuning.openNotes.size() && std::any_of (block.begin(), block.end(), [] (const StringLine& s) { return s.label.empty(); })))
        {
            out.errors.push_back ({ trf ("tablature de {0} lignes", std::to_string (block.size())),
                                    trf ("l'instrument choisi a {0} cordes", std::to_string (tuning.openNotes.size())) });
            i += block.size();
            continue;
        }
        for (std::size_t first = 0; first < block.size(); first += height)
            systems.push_back ({ { block.begin() + static_cast<std::ptrdiff_t> (first), block.begin() + static_cast<std::ptrdiff_t> (first + height) },
                                 first == 0 && i > 0 ? readNames (lines[i - 1]) : std::vector<NamedColumn> {} });
        i += block.size();
    }

    if (! systems.empty())
        readSystems (std::move (systems), tuning, meter, maxFret, out);
    else if (! anyBlock)
        readShapes (text, static_cast<int> (tuning.openNotes.size()), meter, maxFret, out);

    // Read for another instrument than asked: the shapes only make sense on that one.
    const auto expected = out.writtenFor != nullptr ? out.writtenFor->openNotes.size() : tuning.openNotes.size();
    if (std::erase_if (out.chords, [&] (const TabChord& c) { return c.frets.size() != expected; }) > 0)
        out.errors.push_back ({ tr ("tablature"), tr ("tous les systèmes n'ont pas le même nombre de cordes") });
    return out;
}

std::string writeTab (const std::vector<TabChord>& chords, const instrument::TuningPreset& tuning, const theory::TimeSignature& meter, int columns)
{
    const auto numStrings = tuning.openNotes.size();
    const int barTicks = meter.barTicks();
    const auto barWidth = static_cast<std::size_t> (1 + barTicks / kColumnTicks);

    struct Written
    {
        std::string names;
        std::vector<std::string> strings;
    };
    std::vector<Written> bars;
    const auto addBar = [&] { bars.push_back ({ {}, std::vector<std::string> (numStrings, std::string (barWidth, '-')) }); };

    int tick = 0;
    for (const auto& chord : chords)
    {
        if (chord.frets.size() != numStrings || numSounding (chord.frets) == 0)
            continue;
        const auto bar = static_cast<std::size_t> (tick / barTicks);
        while (bars.size() <= bar)
            addBar();
        const auto column = static_cast<std::size_t> (1 + tick % barTicks / kColumnTicks);
        auto& written = bars[bar];
        for (std::size_t s = 0; s < numStrings; ++s)
            if (chord.frets[s] >= 0)
            {
                const auto text = std::to_string (chord.frets[s]);
                written.strings[s].replace (column, text.size(), text);
            }
        if (! chord.name.empty())
        {
            // A name too long for its place pushes the next one a little to the right.
            const auto width = toColumns (written.names).size();
            written.names += std::string (width < column ? column - width : width > 0 ? 1u : 0u, ' ') + chord.name;
        }
        tick += chord.ticks > 0 ? chord.ticks : barTicks;
    }
    while (static_cast<int> (bars.size()) * barTicks < tick)
        addBar();

    // A fret of two digits at the very end of a bar, or a long name, makes the bar wider.
    for (auto& bar : bars)
        for (auto& s : bar.strings)
            s.resize (std::max (barWidth, s.size()), '-');

    auto labels = tabStringNames (tuning);
    std::size_t margin = 1;
    for (const auto& l : labels)
        margin = std::max (margin, l.size());

    std::string out;
    const auto perLine = std::max<std::size_t> (1, (static_cast<std::size_t> (std::max (1, columns)) - margin - 1) / (barWidth + 1));
    for (std::size_t first = 0; first < bars.size(); first += perLine)
    {
        const auto end = std::min (bars.size(), first + perLine);
        std::string names;
        for (std::size_t b = first; b < end; ++b)
            if (! bars[b].names.empty())
            {
                const auto column = margin + 1 + (b - first) * (barWidth + 1);
                const auto width = toColumns (names).size();
                names += std::string (width < column ? column - width : 1u, ' ') + bars[b].names;
            }
        if (first > 0)
            out += "\n";
        if (names.find_first_not_of (' ') != std::string::npos)
            out += names + "\n";
        for (std::size_t s = numStrings; s-- > 0;)
        {
            out += labels[s] + std::string (margin - labels[s].size(), ' ') + "|";
            for (std::size_t b = first; b < end; ++b)
                out += bars[b].strings[s] + "|";
            out += "\n";
        }
    }
    return out;
}

} // namespace mbox::notation
