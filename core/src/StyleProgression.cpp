#include "mbox/theory/StyleProgression.h"
#include "mbox/i18n/Translation.h"

#include "mbox/theory/FourPartWriting.h"
#include "mbox/theory/Spelling.h"
#include "mbox/theory/Voicing.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string_view>

namespace mbox::theory
{

namespace
{
    constexpr std::array<int, 7> kMajorSteps { 0, 2, 4, 5, 7, 9, 11 };
    constexpr std::array<int, 7> kMinorSteps { 0, 2, 3, 5, 7, 8, 10 };

    using Degree = GridChord::Degree;

    int mod (int v, int n) noexcept { return ((v % n) + n) % n; }

    /** The degree `index` (any int) whose pitch is `semitones` above the tonic. */
    Degree degreeAt (int index, int semitones) noexcept
    {
        const int i = mod (index, 7);
        return { i, mod (semitones - kMajorSteps[static_cast<std::size_t> (i)] + 6, 12) - 6 };
    }

    /** Small deterministic generator, the same on every platform (std distributions are not). */
    class Random
    {
    public:
        explicit Random (std::uint64_t seed) noexcept : state (seed) {}

        std::uint64_t next() noexcept
        {
            state += 0x9e3779b97f4a7c15ull;
            auto z = state;
            z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
            z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
            return z ^ (z >> 31);
        }

        int below (int n) noexcept { return n <= 1 ? 0 : static_cast<int> (next() % static_cast<std::uint64_t> (n)); }
        bool chance (int percent) noexcept { return below (100) < percent; }

        template <typename T>
        const T& pick (const std::vector<T>& v) noexcept { return v[static_cast<std::size_t> (below (static_cast<int> (v.size())))]; }

    private:
        std::uint64_t state;
    };

    // -- Chords written as text ---------------------------------------------------
    //
    // [b|#]ROMAN[quality][:figure][@bass][/target], e.g.
    //   "IM7"  "ii%7" (half diminished)  "viio7" (diminished)  "V7:65/V"
    //   "subV7/ii" (tritone substitute of V7/ii)  "V@7" (bass on the 7th degree)
    // A capital numeral has a major third, a small one a minor third.

    struct Token
    {
        std::string accidental, roman, quality, figure, bass, target;
        bool sub = false;
        bool minorPedal = false; // "@1" under a minor tonic

        bool isMinor() const noexcept { return ! roman.empty() && (roman[0] == 'i' || roman[0] == 'v'); }
        bool plain() const noexcept { return target.empty() && ! sub && accidental.empty(); }

        /** A dominant seventh on V (of the key or of a target), in root position. */
        bool isDominant() const { return roman == "V" && accidental.empty() && figure.empty() && bass.empty() && (quality.empty() || quality[0] == '7'); }
    };

    using Bar = std::vector<Token>;
    using Bars = std::vector<Bar>;

    Token token (std::string_view text)
    {
        Token t;
        if (const auto slash = text.find ('/'); slash != text.npos)
        {
            t.target = std::string (text.substr (slash + 1));
            text = text.substr (0, slash);
        }
        if (const auto at = text.find ('@'); at != text.npos)
        {
            t.bass = std::string (text.substr (at + 1));
            text = text.substr (0, at);
        }
        if (const auto colon = text.find (':'); colon != text.npos)
        {
            t.figure = std::string (text.substr (colon + 1));
            text = text.substr (0, colon);
        }
        if (text.substr (0, 3) == "sub")
        {
            t.sub = true;
            text = text.substr (3);
        }
        std::size_t i = 0;
        while (i < text.size() && (text[i] == 'b' || text[i] == '#'))
            t.accidental += text[i++];
        while (i < text.size() && (text[i] == 'i' || text[i] == 'v' || text[i] == 'I' || text[i] == 'V'))
            t.roman += text[i++];
        t.quality = std::string (text.substr (i));
        if (t.quality.empty() && t.figure.size() == 2 && t.figure != "64")
            t.quality = "7"; // 65, 43 and 42 are figures of seventh chords
        return t;
    }

    /** "IM7 | ii7 V7" */
    Bars parseBars (std::string_view text)
    {
        Bars bars (1);
        std::size_t i = 0;
        while (i < text.size())
        {
            if (text[i] == ' ')
                ++i;
            else if (text[i] == '|')
            {
                bars.emplace_back();
                ++i;
            }
            else
            {
                const auto end = std::min (text.find_first_of (" |", i), text.size());
                bars.back().push_back (token (text.substr (i, end - i)));
                i = end;
            }
        }
        return bars;
    }

    int romanIndex (const std::string& roman)
    {
        static constexpr std::array<std::string_view, 7> names { "I", "II", "III", "IV", "V", "VI", "VII" };
        std::string upper;
        for (const char c : roman)
            upper += c == 'i' ? 'I' : c == 'v' ? 'V' : c;
        for (std::size_t i = 0; i < names.size(); ++i)
            if (names[i] == upper)
                return static_cast<int> (i);
        return 0;
    }

    /** Root of a numeral without its target, `minor`: III, VI and VII are those of the natural minor. */
    Degree plainRoot (const std::string& accidental, const std::string& roman, bool leadingTone, bool minor)
    {
        const int index = romanIndex (roman);
        const auto& steps = minor && ! leadingTone ? kMinorSteps : kMajorSteps;
        int semitones = steps[static_cast<std::size_t> (index)];
        for (const char c : accidental)
            semitones += c == 'b' ? -1 : 1;
        return degreeAt (index, semitones);
    }

    /** "b7", "2": a degree of the major scale. */
    Degree bassDegree (const std::string& text)
    {
        int alteration = 0, index = 0;
        for (const char c : text)
            if (c == 'b')
                --alteration;
            else if (c == '#')
                ++alteration;
            else
                index = c - '1';
        return { mod (index, 7), alteration };
    }

    std::string suffixOf (const Token& t)
    {
        const auto& q = t.quality;
        if (q == "o")   return "dim";
        if (q == "o7")  return "dim7";
        if (q == "%7")  return "m7b5";
        if (q == "+")   return "aug";
        if (t.isMinor())
            return q == "M7" ? "m(maj7)" : "m" + q;
        if (! q.empty() && q[0] == 'M')
            return "maj" + q.substr (1);
        return q;
    }

    std::string numeralQuality (std::string q)
    {
        if (! q.empty() && q[0] == 'o') q.replace (0, 1, "\xC2\xB0");
        else if (! q.empty() && q[0] == '%') q.replace (0, 1, "\xC3\xB8");
        return q;
    }

    int inversionOf (const std::string& figure)
    {
        if (figure == "6" || figure == "65")  return 1;
        if (figure == "64" || figure == "43") return 2;
        if (figure == "42")                   return 3;
        return 0;
    }

    GridChord gridChord (const Token& t, int bar, bool minor)
    {
        GridChord c;
        c.bar = bar;

        // In minor the diminished chord on the seventh degree is on the leading tone.
        const bool diminished = ! t.quality.empty() && t.quality[0] == 'o';
        const bool leadingTone = diminished && romanIndex (t.roman) == 6;
        if (t.target.empty() && ! t.sub)
            c.root = plainRoot (t.accidental, t.roman, leadingTone, minor);
        else
        {
            Degree target;
            if (! t.target.empty())
            {
                const auto goal = token (t.target);
                target = plainRoot (goal.accidental, goal.roman, false, minor);
            }
            // Read in the target's major key, except a section moved as a whole, which keeps its own degrees.
            const bool moved = t.target == "bII";
            const auto within = t.sub ? Degree { 1, -1 } : plainRoot (t.accidental, t.roman, leadingTone || ! moved, minor && moved);
            c.root = degreeAt (target.index + within.index, target.semitones() + within.semitones());
        }

        c.suffix = suffixOf (t);
        c.bass = c.root;
        const int inversion = inversionOf (t.figure);
        if (inversion > 0)
        {
            if (const auto symbol = parseChordSymbol ("C" + c.suffix, nullptr, NoteNaming::English);
                symbol && inversion < static_cast<int> (symbol->intervals.size()))
                c.bass = degreeAt (c.root.index + 2 * inversion,
                                   c.root.semitones() + symbol->intervals[static_cast<std::size_t> (inversion)]);
        }
        else if (! t.bass.empty())
            c.bass = bassDegree (t.bass);

        // Numeral: figures replace the 7 of an inverted seventh chord.
        std::string figure = t.figure;
        if (figure.size() == 2)
            figure = { figure[0], '/', figure[1] };
        std::string quality = numeralQuality (t.quality);
        if (! figure.empty() && ! quality.empty() && quality.back() == '7')
            quality.pop_back();
        if (t.accidental == "b" && t.roman == "II" && t.figure == "6")
            c.numeral = "N6";
        else
            c.numeral = (t.sub ? "sub" : "") + t.accidental + t.roman + quality + figure;
        if (! t.target.empty())
            c.numeral += "/" + t.target;
        if (! t.bass.empty())
        {
            // A chord tone in the bass is an inversion, the tonic a pedal.
            if (t.bass == "1")
                c.numeral += t.minorPedal ? "/i" : "/I";
            else if (t.quality.empty())
                c.numeral += "6";
        }
        return c;
    }

    // -- Cells -------------------------------------------------------------------

    /**
        A few bars and what they are. `from` says what may come before, `to` what
        the last chord calls for: 'x' anything (a dominant or the tonic), 'S' the
        subdominant (after V7/IV), 'M' the mediant (after the minor subdominant), 'R' the relative major.
    */
    struct Cell
    {
        const char* bars;
        const char* idea; // "" = nothing worth a word
        char from = 'x', to = 'x';
    };
    using Cells = std::vector<Cell>;

    struct Grid
    {
        Bars bars;
        std::vector<GridSection> sections;
        std::vector<std::string> ideas;

        void idea (std::string text)
        {
            text = tr (std::string_view (text)); // the ideas of the cells are written in French in the tables
            if (! text.empty() && std::find (ideas.begin(), ideas.end(), text) == ideas.end())
                ideas.push_back (std::move (text));
        }
        void section (const char* label) { sections.push_back ({ label, static_cast<int> (bars.size()) }); }
        void add (const Bars& b) { bars.insert (bars.end(), b.begin(), b.end()); }
        void add (const Cell& c)
        {
            add (parseBars (c.bars));
            idea (c.idea);
        }
    };

    const Cell& pickCell (const Cells& cells, Random& random, char from = 'x', const Cell* except = nullptr)
    {
        std::vector<const Cell*> fitting;
        for (const auto& c : cells)
            if (c.from == from && &c != except)
                fitting.push_back (&c);
        return fitting.empty() ? cells.front() : *random.pick (fitting);
    }

    /** The other cell of the same list, when it has one. */
    const Cell& pickOther (const Cells& cells, Random& random, const Cell& except) { return pickCell (cells, random, 'x', &except); }

    struct Context
    {
        const ScaleType* mode;
        bool minor;
        int bars;
        ProgressionColour colour;

        bool usual() const noexcept { return colour != ProgressionColour::Simple; }
        bool rich() const noexcept { return colour == ProgressionColour::Rich; }
    };

    /** The chord heard after bars[bar][index], nullptr at the end. */
    const Token* following (const Bars& bars, std::size_t bar, std::size_t index)
    {
        if (index + 1 < bars[bar].size())
            return &bars[bar][index + 1];
        return bar + 1 < bars.size() ? &bars[bar + 1].front() : nullptr;
    }

    int rootOf (const Token& t, bool minor) { return gridChord (t, 0, minor).root.semitones(); }

    bool fallsAFifth (const Token& a, const Token& b, bool minor) { return mod (rootOf (b, minor) - rootOf (a, minor), 12) == 5; }

    // -- Jazz ----------------------------------------------------------------------

    const Cells& jazzOpenings (bool minor)
    {
        static const Cells major {
            { "IM7 | vi7 | ii7 | V7",                          "anatole" },
            { "IM7 | V7/ii | ii7 | V7",                        "dominante secondaire vers ii" },
            { "IM7 | IM7 | ii7 | V7",                          "" },
            { "IM7 | V7/V | ii7 | V7",                         "dominante de la dominante" },
            { "iii7 | V7/ii | ii7 | V7",                       "départ sur iii, sans la tonique" },
            { "ii7 | V7 | IM7 | vi7",                          "départ sur ii – V" },
            { "vi7 | ii7 | V7 | IM7",                          "cycle des quintes" },
            { "IM7 | ii%7/vi V7/vi | vi7 | ii7/IV V7/IV",      "ii – V enchaînés vers vi puis IV", 'x', 'S' },
            { "IM7 | ii7/IV V7/IV | IVM7 | iv6",               "ii – V vers IV, puis IV mineur", 'x', 'M' },
            { "IM7 | IM7 | ii7/IV | V7/IV",                    "ii – V vers IV", 'x', 'S' },
        };
        static const Cells minorCells {
            { "i7 | i7 | ii%7 | V7",                           "" },
            { "i7 | vi%7 | ii%7 | V7",                         "anatole mineur" },
            { "i7 | iv7 | ii%7 | V7",                          "" },
            { "i7 | VI7 | ii%7 | V7",                          "" },
            { "i7 | i7 | iv7 | V7",                            "" },
            { "iv7 | VII7 | IIIM7 | VIM7",                     "cycle des quintes par le relatif majeur" },
            { "i7 | ii%7/iv V7/iv | iv7 | VII7",               "ii – V vers iv, puis vers le relatif", 'x', 'R' },
            { "i7 | i7 | ii7/III | V7/III",                    "ii – V vers le relatif majeur", 'x', 'R' },
        };
        return minor ? minorCells : major;
    }

    const Cells& jazzClosings (bool minor)
    {
        static const Cells major {
            { "ii7 | V7 | IM7 | IM7",                          "ii – V – I" },
            { "iii7 V7/ii | ii7 V7 | IM7 | IM7",               "iii – VI – ii – V" },
            { "ii7 | iv7 bVII7 | IM7 | IM7",                   "cadence backdoor (iv7 – bVII7)" },
            { "V7/V | ii7 V7 | IM7 | IM7",                     "dominante de la dominante" },
            { "IVM7 iv6 | iii7 V7/ii | ii7 V7 | IM7",          "IV mineur puis iii – VI – ii – V", 'S' },
            { "IVM7 | iv7 bVII7 | IM7 | IM7",                  "cadence backdoor (iv7 – bVII7)", 'S' },
            { "IVM7 #ivo7 | iii7 V7/ii | ii7 V7 | IM7",        "basse chromatique par #iv°7", 'S' },
            { "iii7 | V7/ii | ii7 V7 | IM7",                   "iii – VI – ii – V", 'M' },
            { "IM7 V7/ii | ii7 V7 | IM7 | IM7",                "dominante secondaire vers ii", 'M' },
        };
        static const Cells minorCells {
            { "ii%7 | V7 | i7 | i7",                           "ii – V – i" },
            { "VI7 | V7 | i7 | i7",                            "VI7 – V7, descente d'un demi-ton" },
            { "iv7 | ii%7 V7 | i7 | i7",                       "ii – V – i" },
            { "VIM7 | ii%7 V7 | i7 | i7",                      "ii – V – i" },
            { "IIIM7 VIM7 | ii%7 V7 | i7 | i7",                "passage par le relatif majeur", 'R' },
            { "IIIM7 | ii%7 V7 | i7 | i7",                     "passage par le relatif majeur", 'R' },
        };
        return minor ? minorCells : major;
    }

    const Cells& jazzBridges (bool minor)
    {
        static const Cells major {
            { "V7/vi | V7/vi | V7/ii | V7/ii | V7/V | V7/V | V7 | V7",           "pont en cycle de dominantes" },
            { "ii7/IV | V7/IV | IVM7 | IVM7 | ii7/V | V7/V | ii7 | V7",          "pont par IV puis V" },
            { "ii%7/vi | V7/vi | vi7 | vi7 | vi7 | V7/V | ii7 | V7",             "pont au relatif mineur" },
            { "ii7/bIII | V7/bIII | bIIIM7 | bIIIM7 | ii7/bVI | V7/bVI | ii7 | V7", "pont vers bIII, une tierce au-dessus" },
            { "IVM7 | iv7 bVII7 | IM7 | IM7 | vi7 | V7/V | ii7 | V7",            "pont à la sous-dominante" },
        };
        static const Cells minorCells {
            { "iv7 | VII7 | IIIM7 | IIIM7 | VIM7 | VIM7 | ii%7 | V7",            "pont en cycle de quintes" },
            { "ii7/III | V7/III | IIIM7 | VIM7 | ii7/III | V7/III | ii%7 | V7",  "pont au relatif majeur" },
            { "ii%7/iv | V7/iv | iv7 | iv7 | ii7/III | V7/III | ii%7 | V7",      "pont par iv puis le relatif majeur" },
            { "ii7/VI | V7/VI | VIM7 | VIM7 | ii%7/v | V7/v | ii%7 | V7",        "pont vers VI" },
        };
        return minor ? minorCells : major;
    }

    const Cells& jazzTurnarounds (bool minor)
    {
        static const Cells major {
            { "IM7 | vi7 | ii7 | V7",              "anatole" },
            { "IM7 vi7 | ii7 V7 | iii7 V7/ii | ii7 V7", "anatole, deux accords par mesure" },
            { "iii7 | V7/ii | ii7 | V7",           "iii – VI – ii – V" },
            { "ii7 | V7 | IM7 | V7/ii",            "ii – V – I et relance vers ii" },
            { "IM7 | bIIIM7 | bVIM7 | bIIM7",      "turnaround en accords majeurs 7 empruntés" },
            { "IM7 #io7 | ii7 #iio7 | iii7 V7/ii | ii7 V7", "basse chromatique par accords diminués" },
        };
        static const Cells minorCells {
            { "i7 | vi%7 | ii%7 | V7",             "anatole mineur" },
            { "i7 | VI7 | ii%7 | V7",              "" },
            { "ii%7 | V7 | i7 | V7/iv",            "ii – V – i et relance vers iv" },
            { "i7 | VII7 | VI7 | V7",              "descente de dominantes" },
            { "i7 VI7 | ii%7 V7 | i7 vi%7 | ii%7 V7", "deux accords par mesure" },
        };
        return minor ? minorCells : major;
    }

    void jazzBlues (Grid& grid, Random& random, const Context& context)
    {
        static const std::array<Cells, 3> firstMajor { {
            { { "I7 | I7 | I7 | I7", "" }, { "I7 | IV7 | I7 | I7", "" } },
            { { "I7 | IV7 | I7 | ii7/IV V7/IV", "ii – V vers IV" }, { "I7 | IV7 #ivo7 | I7 | ii7/IV V7/IV", "diminué de passage" } },
            { { "IM7 | ii%7/vi V7/vi | ii7/V V7/V | ii7/IV V7/IV", "descente de ii – V (blues be-bop)" }, { "I7 | IV7 #ivo7 | I7 | ii7/IV subV7/IV", "diminué de passage" } },
        } };
        static const std::array<Cells, 3> secondMajor { {
            { { "IV7 | IV7 | I7 | I7", "" }, { "IV7 | IV7 | I7 | V7/ii", "dominante secondaire vers ii" } },
            { { "IV7 | #ivo7 | I7 | V7/ii", "diminué de passage" }, { "IV7 | IV7 | I7 | iii%7 V7/ii", "ii – V vers ii" } },
            { { "IV7 | iv7 bVII7 | iii7 | V7/ii", "IV mineur" }, { "IV7 | iv7 bVII7 | iii7 | biii7 bVI7", "ii – V descendant par demi-tons" } },
        } };
        static const std::array<Cells, 3> thirdMajor { {
            { { "V7 | IV7 | I7 | I7", "" }, { "V7 | IV7 | I7 | V7", "" } },
            { { "ii7 | V7 | I7 V7/ii | ii7 V7", "turnaround" }, { "ii7 | V7 | I7 | V7", "" } },
            { { "ii7 | V7 | iii7 V7/ii | ii7 V7", "turnaround" }, { "ii7 | V7 | I7 bIII7 | bVI7 subV7", "turnaround en substitutions tritoniques" } },
        } };
        static const std::array<Cells, 3> firstMinor { {
            { { "i7 | i7 | i7 | i7", "" }, { "i7 | iv7 | i7 | i7", "" } },
            { { "i7 | iv7 | i7 | V7/iv", "dominante secondaire vers iv" }, { "i7 | ii%7 V7 | i7 | V7/iv", "dominante secondaire vers iv" } },
            { { "i7 | ii%7 V7 | i7 | ii%7/iv V7/iv", "ii – V vers iv" }, { "i7 | iv7 | i7 | ii%7/iv subV7/iv", "ii – V vers iv" } },
        } };
        static const std::array<Cells, 3> thirdMinor { {
            { { "VI7 | V7 | i7 | i7", "VI7 – V7, descente d'un demi-ton" }, { "iv7 | V7 | i7 | i7", "" } },
            { { "VI7 | V7 | i7 | ii%7 V7", "VI7 – V7, descente d'un demi-ton" }, { "ii%7 | V7 | i7 | V7", "" } },
            { { "VI7 | V7 | i7 vi%7 | ii%7 V7", "VI7 – V7, descente d'un demi-ton" }, { "ii%7 | V7 | i7 VI7 | ii%7 V7", "turnaround" } },
        } };
        static const Cells secondMinor { { "iv7 | iv7 | i7 | i7", "" }, { "iv7 | VII7 | i7 | i7", "" } };

        const auto level = static_cast<std::size_t> (context.colour);
        grid.idea (context.minor ? tr ("blues mineur de 12 mesures") : tr ("blues de 12 mesures"));
        grid.add (random.pick ((context.minor ? firstMinor : firstMajor)[level]));
        grid.add (random.pick (context.minor ? secondMinor : secondMajor[level]));
        grid.add (random.pick ((context.minor ? thirdMinor : thirdMajor)[level]));
    }

    void jazzSkeleton (Grid& grid, Random& random, const Context& context)
    {
        const bool minor = context.minor;
        if (context.bars == 4)
        {
            grid.add (random.pick (jazzTurnarounds (minor)));
            return;
        }
        if (context.bars == 12)
        {
            jazzBlues (grid, random, context);
            return;
        }

        const auto& opening = pickCell (jazzOpenings (minor), random);
        const auto& closing = pickCell (jazzClosings (minor), random, opening.to);
        const auto turnaround = parseBars (minor ? "ii%7 V7" : "ii7 V7");

        // The last bar leads back to the top, except at the very end of the piece.
        const auto phrase = [&] (const Cell& a, const Cell& b, bool again)
        {
            grid.add (a);
            grid.add (b);
            if (again)
                grid.bars.back() = turnaround.front();
        };

        if (context.bars == 8)
            phrase (opening, closing, false);
        else if (context.bars == 16)
        {
            grid.section ("A");
            phrase (opening, closing, true);
            grid.section ("A'");
            phrase (opening, pickCell (jazzClosings (minor), random, opening.to, &closing), false);
        }
        else
        {
            grid.section ("A");
            phrase (opening, closing, true);
            grid.section ("A");
            phrase (opening, closing, false);
            grid.section ("B");
            grid.add (random.pick (jazzBridges (minor)));
            grid.section ("A");
            phrase (opening, closing, false);
        }
    }

    void jazzColour (Grid& grid, Random& random, const Context& context)
    {
        const bool minor = context.minor;
        auto& bars = grid.bars;

        // A section that comes back is dressed once: these bars copy an earlier one at the end.
        std::vector<std::size_t> source (bars.size());
        for (std::size_t b = 0; b < bars.size(); ++b)
        {
            source[b] = b;
            if (context.bars == 16 && b >= 8 && b < 12)
                source[b] = b - 8; // A': the same opening
            else if (context.bars == 32 && ((b >= 8 && b < 14) || (b >= 24 && b < 30)))
                source[b] = b % 8; // A A B A, but for the end of the first one
            else if (context.bars == 32 && b >= 30)
                source[b] = b - 16;
        }

        if (context.rich())
        {
            for (std::size_t b = 0; b < bars.size(); ++b)
            {
                auto& bar = bars[b];
                if (source[b] != b)
                    continue;
                const auto* next = following (bars, b, bar.size() - 1);
                if (bar.size() != 1 || next == nullptr)
                    continue;
                const auto only = bar.front();
                const auto* before = b > 0 ? &bars[b - 1].back() : nullptr;

                // A whole bar of dominant: its own ii first, when it is not already there.
                if (only.isDominant() && ! only.sub && fallsAFifth (only, *next, minor)
                    && ! (before != nullptr && fallsAFifth (*before, only, minor)) && random.chance (60))
                {
                    const bool toMinor = next->isMinor();
                    auto two = token (toMinor ? "ii%7" : "ii7");
                    two.target = only.target;
                    bar = { two, only };
                    grid.idea (tr ("dominantes préparées par leur ii"));
                }
                // The tonic, then ii: a passing diminished chord between them.
                else if (! minor && only.plain() && only.roman == "I" && only.quality == "M7" && next->plain() && next->roman == "ii" && random.chance (50))
                {
                    bar.push_back (token ("#io7"));
                    grid.idea (tr ("diminué de passage"));
                }
            }

            int left = std::max (1, context.bars / 8);
            for (std::size_t b = 0; b < bars.size() && left > 0; ++b)
                for (std::size_t i = 0; source[b] == b && i < bars[b].size() && left > 0; ++i)
                {
                    auto& t = bars[b][i];
                    const auto* next = following (bars, b, i);
                    if (next != nullptr && t.isDominant() && ! t.sub && fallsAFifth (t, *next, minor) && random.chance (45))
                    {
                        t.sub = true;
                        --left;
                        grid.idea (tr ("substitution tritonique"));
                    }
                }
        }

        if (! context.usual())
            return;

        for (std::size_t b = 0; b < bars.size(); ++b)
            for (std::size_t i = 0; i < bars[b].size(); ++i)
            {
                auto& t = bars[b][i];
                const auto* next = following (bars, b, i);
                const bool rich = context.rich();
                if (t.sub)
                    t.quality = random.chance (50) ? "7" : "9";
                else if (t.quality == "7" && ! t.isMinor())
                {
                    if (t.roman == "V" && next != nullptr && next->isMinor() && fallsAFifth (t, *next, minor))
                        t.quality = rich && random.chance (50) ? "7alt" : "7b9";
                    else if (t.accidental.empty() && random.chance (rich ? 75 : 45))
                        t.quality = random.chance (50) ? "9" : "13";
                }
                else if (t.quality == "M7")
                {
                    if (t.roman == "I" && t.plain())
                        t.quality = random.pick (rich ? std::vector<std::string> { "M9", "69", "M7" } : std::vector<std::string> { "M7", "M7", "M9", "6" });
                    else if (rich && (t.accidental == "b" || t.roman == "IV" || t.roman == "VI") && random.chance (60))
                        t.quality = "M9#11";
                }
                else if (t.quality == "7" && t.roman != "iii" && random.chance (rich ? 60 : 30))
                    t.quality = rich && random.chance (35) ? "11" : "9";
            }

        for (std::size_t b = 0; b < bars.size(); ++b)
            bars[b] = bars[source[b]];

        // Minor: the last tonic is a minor sixth chord, the colour of the melodic minor.
        if (auto& last = bars.back().back(); minor && last.plain() && last.roman == "i")
            last.quality = context.rich() ? "69" : "6";
    }

    // -- Pop -----------------------------------------------------------------------

    struct Motion
    {
        const char* from;
        const char* to;
        int weight;
    };

    const std::vector<Motion>& popMotions (bool minor)
    {
        static const std::vector<Motion> major {
            { "I", "V", 6 },  { "I", "IV", 6 },  { "I", "vi", 6 },   { "I", "iii", 2 },  { "I", "ii", 2 },
            { "ii", "V", 6 }, { "ii", "IV", 2 }, { "ii", "I", 2 },   { "ii", "vi", 1 },
            { "iii", "IV", 6 }, { "iii", "vi", 5 },
            { "IV", "I", 6 }, { "IV", "V", 6 },  { "IV", "vi", 2 },  { "IV", "ii", 1 },
            { "V", "vi", 5 }, { "V", "I", 5 },   { "V", "IV", 4 },
            { "vi", "IV", 7 }, { "vi", "V", 3 }, { "vi", "ii", 2 },  { "vi", "iii", 1 }, { "vi", "I", 1 },
        };
        static const std::vector<Motion> minorMotions {
            { "i", "VI", 6 },  { "i", "VII", 5 }, { "i", "iv", 4 },  { "i", "III", 3 }, { "i", "v", 1 },
            { "III", "VII", 6 }, { "III", "iv", 2 }, { "III", "VI", 2 },
            { "iv", "i", 4 },  { "iv", "VII", 4 }, { "iv", "VI", 2 }, { "iv", "v", 2 },
            { "v", "VI", 4 },  { "v", "iv", 2 },  { "v", "i", 3 },
            { "VI", "VII", 6 }, { "VI", "III", 6 }, { "VI", "iv", 2 }, { "VI", "i", 2 },
            { "VII", "i", 5 }, { "VII", "VI", 4 }, { "VII", "III", 3 }, { "VII", "iv", 1 },
        };
        return minor ? minorMotions : major;
    }

    using Loop = std::vector<std::string>;

    /** A loop of four chords that leads back to its first one. */
    Loop popLoop (Random& random, bool minor, const std::vector<std::string>& starts, const Loop& except)
    {
        const auto& motions = popMotions (minor);
        const std::string tonic = minor ? "i" : "I";
        for (int attempt = 0; attempt < 400; ++attempt)
        {
            Loop loop { random.pick (starts) };
            while (loop.size() < 4)
            {
                int total = 0;
                for (const auto& m : motions)
                    total += loop.back() == m.from ? m.weight : 0;
                int at = random.below (total);
                for (const auto& m : motions)
                    if (loop.back() == m.from && (at -= m.weight) < 0)
                    {
                        loop.push_back (m.to);
                        break;
                    }
            }
            auto distinct = loop;
            std::sort (distinct.begin(), distinct.end());
            distinct.erase (std::unique (distinct.begin(), distinct.end()), distinct.end());
            const bool closes = std::any_of (motions.begin(), motions.end(), [&] (const Motion& m) { return loop.back() == m.from && loop.front() == m.to; });
            // Four different chords, or three once in a while.
            if (closes && (distinct.size() == 4 || (distinct.size() == 3 && random.chance (20))) && std::find (loop.begin(), loop.end(), tonic) != loop.end()
                && (except.empty() || loop.front() != except.front()))
                return loop;
        }
        return minor ? Loop { "VI", "VII", "i", "i" } : Loop { "IV", "V", "I", "vi" };
    }

    std::string loopText (const Loop& loop)
    {
        std::string text;
        for (const auto& c : loop)
            text += (text.empty() ? "" : " \xe2\x80\x93 ") + c;
        return text;
    }

    void popSkeleton (Grid& grid, Random& random, const Context& context)
    {
        const bool minor = context.minor;
        const std::vector<std::string> verseStarts = minor ? std::vector<std::string> { "i", "i", "VI" } : std::vector<std::string> { "I", "I", "vi" };
        const std::vector<std::string> chorusStarts = minor ? std::vector<std::string> { "VI", "III", "i", "iv" } : std::vector<std::string> { "IV", "I", "vi" };
        const auto verse = popLoop (random, minor, verseStarts, {});
        const auto chorus = popLoop (random, minor, chorusStarts, verse);
        const std::string dominant = minor ? "VII" : "V";

        const auto addLoop = [&] (const Loop& loop)
        {
            for (const auto& c : loop)
                grid.bars.push_back ({ token (c) });
        };
        // Twice; the second time stops on the dominant to call for what follows.
        const auto twice = [&] (const Loop& loop, bool open)
        {
            addLoop (loop);
            addLoop (loop);
            if (open && loop[2] != dominant)
                grid.bars.back() = { token (dominant) };
        };

        const auto name = [&] (const char* what, const Loop& loop) { grid.idea (std::string (what) + " " + loopText (loop)); };
        const auto ending = [&]
        {
            const auto size = grid.bars.size();
            grid.bars[size - 2] = { token (random.chance (50) ? dominant : minor ? "iv" : "IV") };
            if (grid.bars[size - 3].front().roman == grid.bars[size - 2].front().roman)
                grid.bars[size - 2] = { token (grid.bars[size - 3].front().roman == dominant ? (minor ? "iv" : "IV") : dominant) };
            grid.bars[size - 1] = { token (minor ? "i" : "I") };
            grid.idea (tr ("fin sur la tonique"));
        };

        switch (context.bars)
        {
            case 4:
                addLoop (verse);
                name (tr ("boucle"), verse);
                break;
            case 8:
                twice (verse, true);
                name (tr ("boucle"), verse);
                break;
            case 12:
            {
                grid.section ("Couplet");
                addLoop (verse);
                name (tr ("couplet"), verse);
                grid.section ("Pré-refrain");
                grid.add (parseBars (minor ? "iv | iv | VI | VII" : (random.chance (50) ? "ii | ii | IV | V" : "IV | IV | ii | V")));
                grid.section ("Refrain");
                addLoop (chorus);
                name (tr ("refrain"), chorus);
                break;
            }
            case 16:
                grid.section ("Couplet");
                twice (verse, true);
                name (tr ("couplet"), verse);
                grid.section ("Refrain");
                twice (chorus, false);
                name (tr ("refrain"), chorus);
                ending();
                break;
            default:
            {
                grid.section ("Couplet");
                twice (verse, true);
                name (tr ("couplet"), verse);
                grid.section ("Refrain");
                twice (chorus, false);
                name (tr ("refrain"), chorus);
                grid.section ("Pont");
                grid.add (parseBars (minor ? (random.chance (50) ? "iv | iv | III | III | VI | VI | VII | VII" : "VI | VI | iv | iv | III | III | VII | VII")
                                           : (random.chance (50) ? "ii | ii | vi | vi | IV | IV | V | V" : "IV | IV | iii | iii | ii | ii | V | V")));
                grid.idea (tr ("pont deux fois plus lent"));
                grid.section ("Refrain");
                twice (chorus, false);
                ending();
                break;
            }
        }
    }

    void popColour (Grid& grid, Random& random, const Context& context)
    {
        if (! context.usual())
            return;
        const bool minor = context.minor, rich = context.rich();
        auto& bars = grid.bars;

        // The same chord of a loop is dressed the same way each time: decided once per motion.
        std::vector<std::pair<std::string, bool>> decided;
        const auto decide = [&] (const std::string& what, int percent)
        {
            for (const auto& [key, yes] : decided)
                if (key == what)
                    return yes;
            decided.emplace_back (what, random.chance (percent));
            return decided.back().second;
        };

        const auto skeleton = bars;
        for (std::size_t b = 0; b < bars.size(); ++b)
        {
            const auto now = skeleton[b].front().roman;
            const auto next = b + 1 < bars.size() ? skeleton[b + 1].front().roman : skeleton.front().front().roman;
            const bool last = b + 1 == bars.size();
            if (last && context.bars >= 16)
                continue; // the final tonic
            if (! minor)
            {
                if (now == "I" && next == "vi" && decide ("walk", 60))
                {
                    bars[b].push_back (token ("V@7"));
                    grid.idea (tr ("basse qui descend de I à vi"));
                }
                else if (now == "IV" && next == "I" && decide ("iv", rich ? 75 : 30))
                {
                    bars[b].push_back (token ("iv"));
                    grid.idea (tr ("IV mineur emprunté"));
                }
                else if (now == "V" && next == "vi" && decide ("III7", rich ? 65 : 0))
                {
                    bars[b].push_back (token ("V7/vi"));
                    grid.idea (tr ("dominante secondaire vers vi"));
                }
                else if (now == "V" && next == "IV" && decide ("bVII", rich ? 60 : 0))
                {
                    bars[b] = { token ("bVII") };
                    grid.idea (tr ("bVII emprunté"));
                }
                else if (now == "V" && next == "I" && decide ("sus", 55))
                {
                    bars[b] = { token ("Vsus4"), token ("V") };
                    grid.idea (tr ("quarte suspendue sur V"));
                }
            }
            else
            {
                if ((now == "v" || now == "VII") && next == "i" && decide ("V", rich ? 60 : 35))
                {
                    bars[b] = now == "v" ? Bar { token ("V") } : Bar { token ("VII"), token ("V") };
                    grid.idea (tr ("dominante majeure (sensible)"));
                }
                else if (now == "iv" && next != "i" && decide ("IV", rich ? 50 : 0))
                {
                    bars[b] = { token ("IV") };
                    grid.idea (tr ("IV majeur, couleur dorienne"));
                }
                else if (now == "i" && next == "VI" && decide ("walk", 50))
                {
                    bars[b].push_back (token ("i@b7"));
                    grid.idea (tr ("basse qui descend de i à VI"));
                }
            }
        }

        std::vector<std::pair<std::string, std::string>> dressed;
        for (auto& bar : bars)
            for (auto& t : bar)
            {
                if (! t.quality.empty() || ! t.bass.empty() || ! t.target.empty())
                    continue;
                const auto id = t.accidental + t.roman;
                auto found = std::find_if (dressed.begin(), dressed.end(), [&] (const auto& d) { return d.first == id; });
                if (found == dressed.end())
                {
                    std::vector<std::string> choices { "" };
                    if (id == "I" || id == "IV" || id == "VI" || id == "III")
                        choices = rich ? std::vector<std::string> { "add9", "M7", "M9" } : std::vector<std::string> { "", "add9", "M7" };
                    else if (id == "i" || id == "ii" || id == "vi" || id == "iv" || id == "iii")
                        choices = rich ? std::vector<std::string> { "7", id == "iii" ? "7" : "9", id == "iii" ? "7" : "add9" } : std::vector<std::string> { "", "7" };
                    else if (id == "VII" || id == "bVII")
                        choices = rich ? std::vector<std::string> { "add9", "" } : std::vector<std::string> { "" };
                    dressed.emplace_back (id, random.pick (choices));
                    found = dressed.end() - 1;
                }
                t.quality = found->second;
            }
    }

    // -- Modal ---------------------------------------------------------------------

    struct ModalChord
    {
        const char* roman;
        std::array<const char*, 3> qualities; // simple, usual, rich
        bool characteristic;                  // holds the note that makes the mode
    };

    struct ModalPalette
    {
        const ScaleType* mode;
        std::vector<ModalChord> chords; // the tonic first
        const char* idea;
    };

    const std::vector<ModalPalette>& modalPalettes()
    {
        static const std::vector<ModalPalette> palettes {
            { &scales::dorian,
              { { "i", { "", "7", "9" }, false }, { "IV", { "", "7", "9" }, true }, { "ii", { "", "7", "7" }, true },
                { "bVII", { "", "M7", "M7" }, false }, { "bIII", { "", "M7", "M9#11" }, false }, { "v", { "", "7", "7" }, false } },
              "la sixte majeure (IV, ii) fait le dorien" },
            { &scales::phrygian,
              { { "i", { "", "7", "add11" }, false }, { "bII", { "", "M7", "M9#11" }, true }, { "bvii", { "", "7", "9" }, true },
                { "bVI", { "", "M7", "M9" }, false }, { "iv", { "", "7", "9" }, false }, { "bIII", { "", "", "6" }, false } },
              "la seconde mineure (bII) fait le phrygien" },
            { &scales::lydian,
              { { "I", { "", "M7", "M9#11" }, false }, { "II", { "", "", "add9" }, true }, { "vii", { "", "7", "7" }, true },
                { "iii", { "", "7", "9" }, false }, { "V", { "", "M7", "M9" }, true }, { "vi", { "", "7", "9" }, false } },
              "la quarte augmentée (II, vii) fait le lydien" },
            { &scales::mixolydian,
              { { "I", { "", "add9", "9" }, false }, { "bVII", { "", "add9", "M9#11" }, true }, { "v", { "", "7", "9" }, true },
                { "IV", { "", "M7", "M9" }, false }, { "ii", { "", "7", "9" }, false }, { "vi", { "", "7", "7" }, false } },
              "la septième mineure (bVII, v) fait le mixolydien" },
            { &scales::naturalMinor,
              { { "i", { "", "7", "9" }, false }, { "VI", { "", "M7", "M9#11" }, true }, { "iv", { "", "7", "9" }, true },
                { "VII", { "", "", "add9" }, false }, { "v", { "", "7", "7" }, false }, { "III", { "", "M7", "M9" }, false } },
              "la sixte mineure (VI, iv) fait l'éolien, sans sensible" },
        };
        return palettes;
    }

    const ModalPalette& modalPalette (const ScaleType* mode)
    {
        for (const auto& p : modalPalettes())
            if (p.mode == mode)
                return p;
        return modalPalettes().front();
    }

    void modalSkeleton (Grid& grid, Random& random, const Context& context)
    {
        const auto& palette = modalPalette (context.mode);
        grid.idea (palette.idea);

        std::vector<std::string> own, other;
        for (std::size_t i = 1; i < palette.chords.size(); ++i)
            (palette.chords[i].characteristic ? own : other).push_back (palette.chords[i].roman);
        const std::string tonic = palette.chords.front().roman;

        // T: tonic, C: a characteristic chord, D: another one, X: another chord.
        const auto phrase = [&] (const char* shape)
        {
            const auto c = random.pick (own);
            auto d = c;
            for (int k = 0; k < 8 && d == c; ++k)
                d = random.pick (own);
            const auto x = random.pick (other);
            Bars bars;
            for (const char* s = shape; *s != 0; ++s)
                bars.push_back ({ token (*s == 'T' ? tonic : *s == 'C' ? c : *s == 'D' ? d : x) });
            return bars;
        };
        static const std::vector<const char*> openings { "TTCT", "TCTC", "TXCT", "TCXT", "TTCC", "TCDT", "TCTX", "TXTC" };
        static const std::vector<const char*> answers { "TXCT", "TCDT", "XCTT", "TCTT", "DCTT", "XXCT" };
        static const std::vector<const char*> contrasts { "CCXX", "XCXC", "CDCX", "XXCC", "CXDC" };

        if (context.bars == 4)
        {
            grid.add (phrase (random.pick (openings)));
            return;
        }

        const auto a = phrase (random.pick (openings));
        const auto answer = phrase (random.pick (answers));
        if (context.bars == 8)
        {
            grid.add (a);
            grid.add (answer);
            return;
        }
        if (context.bars == 12)
        {
            grid.section ("A");
            grid.add (a);
            grid.section ("B");
            grid.add (phrase (random.pick (contrasts)));
            grid.section ("A'");
            grid.add (answer);
            return;
        }
        if (context.bars == 16)
        {
            grid.section ("A");
            grid.add (a);
            grid.add (answer);
            grid.section ("B");
            grid.add (phrase (random.pick (contrasts)));
            grid.section ("A");
            grid.add (answer);
            return;
        }

        const auto section = [&] { grid.section ("A"); grid.add (a); grid.add (answer); };
        section();
        section();
        grid.section ("B");
        if (random.chance (40))
        {
            // The whole section a semitone higher.
            auto shifted = a;
            shifted.insert (shifted.end(), answer.begin(), answer.end());
            for (auto& bar : shifted)
                for (auto& t : bar)
                    t.target = "bII";
            grid.add (shifted);
            grid.idea (tr ("pont : la même chose un demi-ton plus haut"));
        }
        else
        {
            grid.add (phrase (random.pick (contrasts)));
            grid.add (phrase (random.pick (contrasts)));
        }
        section();
    }

    void modalColour (Grid& grid, Random& random, const Context& context)
    {
        const auto& palette = modalPalette (context.mode);
        const auto level = static_cast<std::size_t> (context.colour);
        // Only chords with a perfect fifth keep their colour over the tonic pedal.
        const bool pedal = random.chance (35) && context.usual();
        bool used = false;
        for (auto& bar : grid.bars)
            for (auto& t : bar)
                for (const auto& c : palette.chords)
                    if (c.roman == t.accidental + t.roman)
                    {
                        t.quality = c.qualities[level];
                        if (pedal && &c != &palette.chords.front() && t.target.empty() && ! t.isMinor())
                        {
                            t.quality.clear();
                            t.bass = "1";
                            t.minorPedal = palette.chords.front().roman[0] == 'i';
                            used = true;
                        }
                        break;
                    }
        if (used)
            grid.idea (tr ("pédale de tonique"));
    }

    // -- Baroque -------------------------------------------------------------------

    struct BaroqueCells
    {
        Cells openings, sequences, halfCadences, neighbourCadences, thirdCadences, returns, finals;
    };

    const BaroqueCells& baroqueCells (bool minor)
    {
        static const BaroqueCells major {
            { { "I V:6 | I V", "" }, { "I IV:64 | viio:6 I", "" }, { "I V7:43 | I:6 V", "" }, { "I IV | V7:65 I", "" } },
            { { "I IV | viio iii | vi ii | V7 I", "marche par quintes descendantes" },
              { "I V | vi iii | IV I | IV V", "romanesca" },
              { "I V:6 | vi iii:6 | IV I:6 | ii:65 V", "basse descendante par degrés" },
              { "I V7:65/IV | IV V7:65/V | V V7:65/vi | vi V", "marche montante chromatique" },
              { "I IV:6 | viio:6 iii | vi:6 ii | V7:65 I", "quintes descendantes à la sixte" } },
            { { "IV:6 V7/V | V", "demi-cadence" }, { "ii:65 V7:65/V | V", "demi-cadence" } },
            { { "ii:65/V V7/V | V", "cadence au ton de la dominante" }, { "IV/V V7/V | V", "cadence au ton de la dominante" } },
            { { "iio:6/vi V7/vi | vi", "cadence au relatif mineur" }, { "iv/vi V7/vi | vi", "cadence au relatif mineur" } },
            { { "V7:65/ii ii | V7:65 I", "fonte (ii puis I)" }, { "V7:42 I:6 | V7:43 I", "" }, { "V7:65/IV IV | V7:65 I", "" } },
            { { "ii:65 V7 | I", "cadence parfaite" }, { "IV I:64 V7 | I", "cadence parfaite avec quarte et sixte" },
              { "ii:6 V7 | I", "cadence parfaite" }, { "IV:6 V7 | I", "cadence parfaite" } },
        };
        static const BaroqueCells minorCells {
            { { "i V:6 | i V", "" }, { "i iv:64 | viio:6 i", "" }, { "i V7:43 | i:6 V", "" }, { "i v:6 | iv:6 V", "lamento (basse 8 – 7 – 6 – 5)" } },
            { { "i iv | VII III | VI iio:6 | V7 i", "marche par quintes descendantes" },
              { "i V | i VII | III VII | i V", "folia" },
              { "i V:6 | v:6 IV:6 | iv:6 i:64 | V V7", "lamento chromatique" },
              { "i v:6 | VI III:6 | iv i:6 | iio:6 V", "basse descendante par degrés" },
              { "i V7:65/iv | iv VII | III VI | iio:6 V", "quintes descendantes" } },
            { { "iv:6 V7:65/V | V", "demi-cadence" }, { "iv:6 iio:6 | V", "demi-cadence phrygienne" } },
            { { "ii:65/III V7/III | III", "cadence au relatif majeur" }, { "IV/III V7/III | III", "cadence au relatif majeur" } },
            { { "iio:6/iv V7/iv | iv", "cadence à la sous-dominante" }, { "iio:6/v V7/v | v", "cadence au ton de la dominante mineure" } },
            { { "V7:65/iv iv | V7:65 i", "fonte (iv puis i)" }, { "V7:42 i:6 | V7:43 i", "" } },
            { { "iio:6 V7 | i", "cadence parfaite" }, { "iv i:64 V7 | i", "cadence parfaite avec quarte et sixte" }, { "iv V7 | i", "cadence parfaite" } },
        };
        return minor ? minorCells : major;
    }

    void baroqueSkeleton (Grid& grid, Random& random, const Context& context)
    {
        const auto& cells = baroqueCells (context.minor);
        const auto& opening = random.pick (cells.openings);
        const auto& sequence = random.pick (cells.sequences);
        const auto& other = pickOther (cells.sequences, random, sequence);
        const auto& back = random.pick (cells.returns);
        const auto& final = random.pick (cells.finals);

        switch (context.bars)
        {
            case 4:
                grid.add (opening);
                grid.add (final);
                break;
            case 8:
                grid.add (opening);
                grid.add (sequence);
                grid.add (final);
                break;
            case 12:
                grid.add (opening);
                grid.add (sequence);
                grid.add (random.pick (cells.neighbourCadences));
                grid.add (back);
                grid.add (final);
                break;
            case 16:
                grid.section ("A");
                grid.add (opening);
                grid.add (sequence);
                grid.add (random.pick (cells.neighbourCadences));
                grid.section ("B");
                grid.add (back);
                grid.add (other);
                grid.add (final);
                break;
            default:
                grid.section ("A");
                grid.add (opening);
                grid.add (sequence);
                grid.add (random.pick (cells.halfCadences));
                grid.add (opening);
                grid.add (sequence);
                grid.add (random.pick (cells.neighbourCadences));
                grid.section ("B");
                grid.add (back);
                grid.add (other);
                grid.add (random.pick (cells.thirdCadences));
                grid.add (pickOther (cells.returns, random, back));
                grid.add (other);
                grid.add (final);
                break;
        }
    }

    void baroqueColour (Grid& grid, Random& random, const Context& context)
    {
        auto& bars = grid.bars;
        const bool minor = context.minor;

        if (! context.usual())
        {
            // Triads, except the dominant sevenths of the cadences.
            for (auto& bar : bars)
                for (auto& t : bar)
                    if (t.quality == "7" && (t.isMinor() || ! t.figure.empty()))
                    {
                        t.quality.clear();
                        t.figure = t.figure == "65" ? "6" : t.figure == "43" ? "64" : t.figure;
                        if (t.figure == "42")
                            t.quality = "7"; // its seventh is in the bass
                    }
            return;
        }

        // The final cadence.
        auto& before = bars[bars.size() - 2];
        if (context.rich())
        {
            if (minor && before.front().roman.substr (0, 2) != "V" && random.chance (50))
            {
                before.front() = token ("bII:6");
                grid.idea (tr ("sixte napolitaine"));
            }
            if (before.size() == 2 && random.chance (70))
            {
                before = { before[0], token ("V7sus4"), token ("V7") };
                grid.idea (tr ("retard de la quarte sur la dominante"));
            }
        }
        if (minor && random.chance (context.rich() ? 60 : 35))
        {
            bars.back() = { token ("I") };
            grid.idea (tr ("tierce picarde"));
        }

        // Diminished sevenths instead of some inverted dominants, sevenths in the sequences.
        for (std::size_t b = 0; b + 2 < bars.size(); ++b)
            for (std::size_t i = 0; i < bars[b].size(); ++i)
            {
                auto& t = bars[b][i];
                const auto* next = following (bars, b, i);
                if (context.rich() && t.roman == "V" && t.figure == "65" && next != nullptr && next->isMinor() && random.chance (55))
                {
                    auto dim = token ("viio7");
                    dim.target = t.target;
                    t = dim;
                    grid.idea (tr ("septièmes diminuées"));
                }
                else if (context.rich() && next != nullptr && t.target.empty() && t.figure.empty() && t.quality.empty()
                         && (t.roman == "vi" || t.roman == "ii" || t.roman == "iii" || t.roman == "iv")
                         && fallsAFifth (t, *next, minor))
                {
                    t.quality = "7";
                    grid.idea (tr ("septièmes en marche"));
                }
            }
    }

    // -- Putting it together --------------------------------------------------------

    std::uint64_t seedOf (const StyleProgressionSettings& s, const ScaleType& mode, int bars, int salt)
    {
        std::uint64_t h = 1469598103934665603ull;
        const auto mix = [&h] (std::uint64_t v) { h = (h ^ v) * 1099511628211ull; };
        mix (static_cast<std::uint64_t> (s.style));
        for (const char c : mode.name)
            mix (static_cast<unsigned char> (c));
        mix (static_cast<std::uint64_t> (bars));
        mix (static_cast<std::uint64_t> (static_cast<std::int64_t> (s.variant)));
        mix (static_cast<std::uint64_t> (salt));
        return h;
    }

    int closestLength (int bars)
    {
        int best = kProgressionLengths[0];
        for (const int n : kProgressionLengths)
            if (std::abs (n - bars) < std::abs (best - bars))
                best = n;
        return best;
    }

    /** Name of a degree above a spelled tonic, in English ("Eb"); double accidentals are simplified. */
    std::string degreeName (const Degree& d, const SpelledPitchClass& tonic)
    {
        const auto letter = letterAt (static_cast<int> (tonic.letter) + d.index);
        const auto pc = tonic.pitchClass().transposed (d.semitones());
        auto spelled = SpelledPitchClass::withLetter (letter, pc);
        if (std::abs (spelled.alter) > 1)
            spelled = SpelledPitchClass::withLetter (letterAt (static_cast<int> (letter) + (spelled.alter < 0 ? -1 : 1)), pc);
        return letterName (static_cast<int> (spelled.letter), NoteNaming::English)
             + (spelled.alter < 0 ? std::string (static_cast<std::size_t> (-spelled.alter), 'b')
                                  : std::string (static_cast<std::size_t> (spelled.alter), '#'));
    }

    std::vector<std::string> englishSymbols (const StyleProgression& p, PitchClass tonic)
    {
        const auto spelledTonic = SpelledKey::fromScale (Scale (tonic.convertedTo (kDefaultDivisions), *p.mode)).tonic;
        std::vector<std::string> out;
        for (const auto& c : p.chords)
        {
            auto text = degreeName (c.root, spelledTonic) + c.suffix;
            if (! (c.bass == c.root))
                text += "/" + degreeName (c.bass, spelledTonic);
            out.push_back (std::move (text));
        }
        return out;
    }
} // namespace

int GridChord::Degree::semitones() const noexcept
{
    return mod (kMajorSteps[static_cast<std::size_t> (mod (index, 7))] + alteration, 12);
}

PitchClass GridChord::Degree::in (PitchClass tonic) const noexcept
{
    const int n = tonic.divisions();
    // The chromatic semitone: seven fifths up, four octaves down.
    const int chroma = 7 * edo::fifth (n) - 4 * n;
    if (chroma < 1)
        return tonic.transposed (edo::fromSemitones (semitones(), n));
    return tonic.transposed (edo::fromSemitones (kMajorSteps[static_cast<std::size_t> (mod (index, 7))], n) + alteration * chroma);
}

const char* progressionStyleName (ProgressionStyle style) noexcept
{
    switch (style)
    {
        case ProgressionStyle::Jazz:    return tr ("Jazz");
        case ProgressionStyle::Pop:     return "Pop";
        case ProgressionStyle::Modal:   return tr ("Modal");
        case ProgressionStyle::Baroque: return tr ("Baroque");
    }
    return "";
}

const std::vector<const ScaleType*>& progressionModes (ProgressionStyle style)
{
    static const std::vector<const ScaleType*> tonal { &scales::major, &scales::naturalMinor };
    static const std::vector<const ScaleType*> modal { &scales::dorian, &scales::phrygian, &scales::lydian,
                                                       &scales::mixolydian, &scales::naturalMinor };
    return style == ProgressionStyle::Modal ? modal : tonal;
}

const ScaleType& closestProgressionMode (ProgressionStyle style, const ScaleType& keyType)
{
    const auto& modes = progressionModes (style);
    for (const auto* m : modes)
        if (m == &keyType)
            return *m;
    const auto steps = keyType.stepsIn (kDefaultDivisions);
    const auto has = [&] (int step) { return std::find (steps.begin(), steps.end(), step) != steps.end(); };
    const bool minor = has (3) && ! has (4);
    if (style == ProgressionStyle::Modal)
        return minor ? scales::dorian : scales::mixolydian;
    return minor ? scales::naturalMinor : scales::major;
}

StyleProgression generateStyleProgression (const StyleProgressionSettings& settings)
{
    const auto& mode = closestProgressionMode (settings.style, settings.mode != nullptr ? *settings.mode : scales::major);
    const Context context { &mode, &mode == &scales::naturalMinor, closestLength (settings.bars), settings.colour };

    // The colour has its own generator: the skeleton stays when it changes.
    Random random (seedOf (settings, mode, context.bars, 0));
    Random dress (seedOf (settings, mode, context.bars, 1));

    Grid grid;
    switch (settings.style)
    {
        case ProgressionStyle::Jazz:
            jazzSkeleton (grid, random, context);
            jazzColour (grid, dress, context);
            break;
        case ProgressionStyle::Pop:
            popSkeleton (grid, random, context);
            popColour (grid, dress, context);
            break;
        case ProgressionStyle::Modal:
            modalSkeleton (grid, random, context);
            modalColour (grid, dress, context);
            break;
        case ProgressionStyle::Baroque:
            baroqueSkeleton (grid, random, context);
            baroqueColour (grid, dress, context);
            break;
    }

    StyleProgression out;
    out.style = settings.style;
    out.mode = &mode;
    out.bars = static_cast<int> (grid.bars.size());
    for (std::size_t b = 0; b < grid.bars.size(); ++b)
        for (const auto& t : grid.bars[b])
            out.chords.push_back (gridChord (t, static_cast<int> (b), context.minor));
    out.sections = std::move (grid.sections);
    out.ideas = std::move (grid.ideas);
    return out;
}

std::vector<StyleProgression> generateStyleProgressions (const StyleProgressionSettings& settings, int count)
{
    std::vector<StyleProgression> out;
    auto s = settings;
    for (int tries = 0; static_cast<int> (out.size()) < count && tries < 16 * count; ++tries, ++s.variant)
    {
        auto p = generateStyleProgression (s);
        if (std::none_of (out.begin(), out.end(), [&] (const StyleProgression& o) { return o.chords == p.chords; }))
            out.push_back (std::move (p));
    }
    return out;
}

std::vector<std::string> StyleProgression::symbols (PitchClass tonic) const
{
    auto out = englishSymbols (*this, tonic);
    for (auto& s : out)
        s = convertNoteNames (s, NoteNaming::English, noteNaming());
    return out;
}

std::vector<RealisedGridChord> realiseStyleProgression (const StyleProgression& progression, PitchClass tonic,
                                                        const TimeSignature& meter, std::vector<int> previous)
{
    const int n = tonic.divisions();
    const auto symbols = englishSymbols (progression, tonic);

    // Read back as text: the chords of a bar share it like typed ones.
    std::string text;
    int bar = -1;
    for (std::size_t i = 0; i < symbols.size(); ++i)
    {
        text += progression.chords[i].bar != bar ? "| " : "";
        bar = progression.chords[i].bar;
        text += symbols[i] + " ";
    }
    const auto parsed = parseChordProgression (text + "|", meter, NoteNaming::English);
    std::vector<RealisedGridChord> out;
    if (parsed.chords.size() != symbols.size())
        return out;

    const int upperLow = 5 * n;                                    // C4
    const double centre = upperLow + edo::fromSemitones (7, n);    // G4
    for (std::size_t i = 0; i < symbols.size(); ++i)
    {
        const auto& entry = parsed.chords[i];
        const auto root = progression.chords[i].root.in (tonic);
        const auto bass = progression.chords[i].bass.in (tonic);

        // The voicings are built on the closest step to the 12-TET root: moved to the spelled one.
        const int closest = entry.symbol.root.convertedTo (n).value();
        const int shift = mod (root.value() - closest + n / 2, n) - n / 2;
        const int bassNote = 4 * n + bass.value(); // octave 3
        auto voicings = chordSymbolVoicings (entry.symbol, n, bassNote, upperLow);
        for (auto& v : voicings)
            for (std::size_t k = 1; k < v.size(); ++k)
                v[k] += shift;

        std::vector<int> notes;
        if (! voicings.empty())
        {
            std::size_t best = 0;
            if (! previous.empty())
                best = static_cast<std::size_t> (std::max (0, closestVoicingIndex (voicings, previous)));
            else
            {
                double bestDistance = 1e9;
                for (std::size_t k = 0; k < voicings.size(); ++k)
                {
                    double sum = 0.0;
                    for (std::size_t v = 1; v < voicings[k].size(); ++v)
                        sum += voicings[k][v];
                    const double distance = std::abs (sum / std::max<double> (1.0, static_cast<double> (voicings[k].size()) - 1.0) - centre);
                    if (distance < bestDistance)
                    {
                        bestDistance = distance;
                        best = k;
                    }
                }
            }
            notes = voicings[best];
        }
        previous = notes;
        out.push_back ({ Chord (root, *entry.symbol.quality), std::move (notes), progression.chords[i].numeral,
                         convertNoteNames (symbols[i], NoteNaming::English, noteNaming()),
                         entry.ticks > 0 ? entry.ticks : meter.barTicks() });
    }

    // Baroque: four real voices, without parallel fifths or octaves.
    if (progression.style == ProgressionStyle::Baroque)
    {
        std::vector<FourPartChord> four;
        std::vector<PitchClassSet> allowed;
        for (std::size_t i = 0; i < out.size(); ++i)
        {
            FourPartChord c { out[i].chord, progression.chords[i].bass.in (tonic), {}, std::nullopt };
            const auto core = out[i].chord.pitchClasses();
            auto tones = PitchClassSet::withDivisions (n);
            for (const int step : parsed.chords[i].symbol.stepsIn (n))
            {
                const auto pc = out[i].chord.root().transposed (step);
                tones.insert (pc);
                if (! core.contains (pc))
                    c.extraTones.push_back (pc);
            }
            four.push_back (std::move (c));
            allowed.push_back (tones);
        }
        FourPartSettings settings;
        settings.key = Scale (tonic, *progression.mode);
        if (const auto written = realiseFourParts (four, n, settings); written && written->voices.size() == out.size())
            for (std::size_t i = 0; i < out.size(); ++i)
            {
                const auto& v = written->voices[i];
                if (std::all_of (v.begin(), v.end(), [&] (int note) { return allowed[i].contains (PitchClass (note, n)); }))
                    out[i].notes.assign (v.begin(), v.end());
            }
    }
    return out;
}

std::vector<FormSection> formSections (const StyleProgression& progression)
{
    std::vector<FormSection> out;
    for (const auto& s : progression.sections)
        for (std::size_t i = 0; i < progression.chords.size(); ++i)
            if (progression.chords[i].bar == s.bar)
            {
                out.push_back ({ s.label, static_cast<int> (i), 1 });
                break;
            }
    return out;
}

} // namespace mbox::theory
