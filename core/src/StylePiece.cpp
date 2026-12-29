#include "mbox/theory/StylePiece.h"

#include "mbox/i18n/Translation.h"
#include "mbox/theory/LineWriter.h"
#include "mbox/theory/StyleProgression.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <limits>
#include <optional>
#include <random>

namespace mbox::theory
{

using i18n::tr;

namespace
{
    constexpr int kBar = 4 * kTicksPerQuarter;
    constexpr int kPhraseBars = 4;
    constexpr int kMelodyLow = 60, kMelodyHigh = 81; // C4 - A5
    constexpr int kBassLow = 33;                     // A1

    using Texts = std::vector<const char*>;

    /**
        What makes a style. Figures are one bar cut into 16 (sixteenths) or 12
        (triplet eighths): "x" a note, "-" its continuation, "." a rest. Bass
        figures name the note instead: R the bass of the chord, 3 5 7 8 above it
        (7 under it when there is room), "a" a step towards the next chord.
    */
    struct StyleRecipe
    {
        const char* id;
        const char* description;
        const char* groove;
        AccompanimentStyle accompaniment;
        int slowest, fastest;
        Texts majorKeys, minorKeys;
        Texts cells, cadences;
        Texts bass;                  // empty: walking bass
        Texts loops, minorLoops;     // "1:m7 | 4:7": degree and quality; empty: a grid of StyleProgression
        std::vector<int> scale;      // semitones above the tonic for the melody; empty: the key
        double repeatedNote;         // cost of playing the same note again
    };

    const StyleRecipe& recipeFor (PieceStyle style)
    {
        static const std::array<StyleRecipe, 7> recipes { {
            { "bossa", "Une mélodie syncopée sur des accords de jazz, et la basse fondamentale – quinte de la bossa nova.",
              "Bossa nova", AccompanimentStyle::block, 112, 140,
              { "C", "D", "F", "G", "Bb" }, { "A", "D", "E", "G" },
              { "..x-x-x-----x---", "x-----x-----x---", "..x---x-x-----x-", "..x-x-x-..x-x---", "x-x---x---x-x---" },
              { "x-----x-----....", "..x-x-------....", "x-x---------...." },
              { "R-----5-5-----R-", "R-----5-R-----5-" }, {}, {}, {}, 1.4 },
            { "funk", "Quelques accords qui tournent, des doubles croches et beaucoup de silences, sur une basse très découpée.",
              "Funk", AccompanimentStyle::block, 92, 110,
              {}, { "E", "A", "D", "G" },
              { "x.xx.xx..x..x...", "x..x..x...x.xx..", "..x.xx.x..x.....", "x.x...xx.x......", "x.xx..x.x..x...." },
              { "x..x..x---......", "xx.x--..........", "x.x.x---........" },
              { "RR..R..7R...5.7.", "R..R..R.7..75.R.", "R.R...8...7.5.R.", "R...R.7R..R...5." }, {},
              { "1:m7 | 4:7 | 1:m7 | 4:7", "1:m7 | 1:m7 | 4:9 | 4:9", "1:m9 | 1:m9 | 1:m9 | 4:7", "1:m7 | b7: | 1:m7 | 4:7",
                "b6:maj7 | b6:maj7 | 5:7#9 | 5:7#9", "b3:maj7 | b6:maj7 | 4:m7 | 5:7#9" },
              { 0, 3, 5, 7, 9, 10 }, 0.3 },
            { "pop", "Une boucle de couplet puis une boucle de refrain, avec une mélodie qui répète son motif.",
              "Rock", AccompanimentStyle::block, 84, 120,
              { "C", "D", "E", "G", "A" }, { "A", "B", "E" },
              { "x-x-x-x---x-x---", "x---x-x---x-x-x-", "x-----x-x---x---", "..x-x-x-x---x---", "x-x---x---x-x---" },
              { "x---x-------....", "x-x-x-------....", "x-----x-----...." },
              { "R-----R-R---5---", "R-R-R-R-R-R-R-R-", "R-----R-R---a---", "R-------R-----a-" }, {}, {}, {}, 0.7 },
            { "blues", "Une grille de douze mesures sur une walking bass, avec les notes de la gamme blues.",
              "Swing jazz", AccompanimentStyle::comping, 88, 126,
              { "A", "Bb", "C", "E", "F", "G" }, {},
              { "x-xx--x-xx--", "x-xx-xx--x--", "..xx-xx--x..", "...x-xx-xx--", "x-xx-xx-x..." },
              { "x--x-x---...", "x-xx--......", "x-----......" }, {}, {}, {}, { 0, 3, 5, 6, 7, 10 }, 0.9 },
            { "swing", "Des croches ternaires sur une walking bass, au-dessus d'une grille de jazz.",
              "Swing jazz", AccompanimentStyle::comping, 120, 168,
              { "F", "Bb", "C", "Eb", "G" }, { "C", "D", "G" },
              { "x-xx-xx-xx--", "...x-xx-xx--", "x--x-xx-x...", "..xx-xx--x--", "x-xx-x..xx-x" },
              { "x-xx-----...", "x-x------...", "x--x-----..." }, {}, {}, {}, {}, 1.4 },
            { "son", "Un motif syncopé qui tourne sur la clave, au-dessus d'une basse qui évite les temps.",
              "Son cubain", AccompanimentStyle::block, 84, 108,
              { "C", "F", "G", "D" }, { "A", "D", "E", "G" },
              { "x-xx-xx-x---x---", "x--x--x---x-x---", "..x-x-x---x-x-x-", "x-x--x-x--x-x---" },
              { "x--x--x-----....", "x-----------....", "x-x---------...." },
              { "R-----5-----8---", "R-----5-----R---", "R-----3-----5---" },
              { "1: | 4: | 5:7 | 1:", "1: | 4: | 5:7 | 4:", "1: 4: | 5:7 4: | 1: 4: | 5:7", "1: | 6:m | 2:m | 5:7" },
              { "1:m | 4:m | 5:7 | 1:m", "1:m | b7: | b6: | 5:7", "1:m | 5:7 | 5:7 | 1:m", "1:m 4:m | 5:7 | 1:m 4:m | 5:7" },
              {}, 0.9 },
            { "house", "La grosse caisse marque chaque temps, la basse répond, et quatre accords tournent en boucle.",
              "House (four on the floor)", AccompanimentStyle::comping, 120, 128,
              {}, { "F", "A", "C", "D", "G" },
              { "..x-x-x---x-x---", "x--x--x-------x-", "..x---x---x-x---", "x--x--x--x--x---" },
              { "x--x--x-----....", "..x---------....", "x--x--------...." },
              { "..R-..R-..R-..R-", "R-..R-R-..R-R-..", "..R-..R-..8-..R-", "..R-..R-..R-..5-" }, {},
              { "1:m9 | b6:maj7 | b3:maj7 | b7:", "4:m9 | 1:m7 | b6:maj7 | b7:", "1:m9 | 5:m7 | b6:maj7 | 4:m9", "1:m7 | 4:m7 | b7: | b3:maj7" },
              {}, 0.6 },
        } };
        return recipes[static_cast<std::size_t> (style)];
    }

    /** std::mt19937 gives the same numbers everywhere, the standard distributions do not. */
    class Dice
    {
    public:
        explicit Dice (unsigned seed) : engine (seed) {}

        int below (int n) { return n <= 1 ? 0 : static_cast<int> (engine() % static_cast<unsigned> (n)); }
        double unit() { return below (1000) / 1000.0; }

        template <typename T>
        const T& pick (const std::vector<T>& v) { return v[static_cast<std::size_t> (below (static_cast<int> (v.size())))]; }

    private:
        std::mt19937 engine;
    };

    /** Adds a loop such as "1:m7 | b6:maj7" after the last bar of a grid. */
    void addLoop (StyleProgression& grid, std::string_view loop)
    {
        for (std::size_t i = 0; i < loop.size();)
        {
            if (loop[i] == ' ' || loop[i] == '|')
            {
                grid.bars += loop[i] == '|' ? 1 : 0;
                ++i;
                continue;
            }
            const auto end = std::min (loop.find (' ', i), loop.size());
            const auto word = loop.substr (i, end - i);
            const bool flat = word.front() == 'b';
            GridChord chord;
            chord.bar = grid.bars;
            chord.root = chord.bass = { word[flat ? 1 : 0] - '1', flat ? -1 : 0 };
            chord.suffix = std::string (word.substr (word.find (':') + 1));
            grid.chords.push_back (std::move (chord));
            i = end;
        }
        ++grid.bars;
    }

    StyleProgression makeGrid (PieceStyle style, const StyleRecipe& recipe, bool minor, Dice& dice)
    {
        if (const auto& loops = minor ? recipe.minorLoops : recipe.loops; ! loops.empty())
        {
            StyleProgression grid;
            const int a = dice.below (static_cast<int> (loops.size()));
            const int b = (a + 1 + dice.below (static_cast<int> (loops.size()) - 1)) % static_cast<int> (loops.size());
            for (const int loop : { a, a, b, a })
                addLoop (grid, loops[static_cast<std::size_t> (loop)]);

            // It ends at home.
            std::erase_if (grid.chords, [&] (const GridChord& c) { return c.bar == grid.bars - 1; });
            GridChord last;
            last.bar = grid.bars - 1;
            last.suffix = minor ? (style == PieceStyle::Son ? "m" : "m7") : "";
            grid.chords.push_back (last);
            return grid;
        }

        StyleProgressionSettings settings;
        settings.style = style == PieceStyle::Pop ? ProgressionStyle::Pop : ProgressionStyle::Jazz;
        settings.mode = minor ? &scales::naturalMinor : &scales::major;
        settings.bars = style == PieceStyle::Blues ? 12 : 16;
        settings.colour = style == PieceStyle::Bossa && dice.below (2) == 0 ? ProgressionColour::Rich : ProgressionColour::Usual;
        settings.variant = dice.below (200);
        return generateStyleProgression (settings);
    }

    std::string chordText (const StyleProgression& grid, PitchClass tonic)
    {
        const ScopedNoteNaming english (NoteNaming::English);
        const auto symbols = grid.symbols (tonic);
        std::string text;
        for (std::size_t i = 0; i < symbols.size(); ++i)
            text += (i == 0 || grid.chords[i].bar != grid.chords[i - 1].bar ? "| " : "") + symbols[i] + " ";
        return text + "|";
    }

    /** A chord of the piece on the time line. */
    struct Harmony
    {
        int start = 0, end = 0;
        int root = 0, bass = 0; // pitch classes
        std::vector<int> intervals;

        bool holds (int note) const
        {
            const int above = mod12 (note - root);
            return std::any_of (intervals.begin(), intervals.end(), [above] (int i) { return mod12 (i) == above; });
        }

        /** The interval of the chord among these, in order of preference. */
        std::optional<int> intervalAmong (std::initializer_list<int> wanted) const
        {
            for (const int w : wanted)
                if (std::any_of (intervals.begin(), intervals.end(), [w] (int i) { return mod12 (i) == w; }))
                    return w;
            return std::nullopt;
        }
    };

    std::vector<Harmony> harmoniesOf (const LibraryPiece& piece)
    {
        std::vector<Harmony> harmonies;
        int start = 0;
        for (const auto& c : libraryChords (piece).chords)
        {
            const int root = c.symbol.root.value();
            harmonies.push_back ({ start, start + c.ticks, root, c.symbol.bass ? c.symbol.bass->value() : root, c.symbol.intervals });
            start += c.ticks;
        }
        return harmonies;
    }

    std::size_t harmonyAt (const std::vector<Harmony>& harmonies, int tick)
    {
        const auto it = std::find_if (harmonies.begin(), harmonies.end(), [tick] (const Harmony& h) { return tick < h.end; });
        return it != harmonies.end() ? static_cast<std::size_t> (it - harmonies.begin()) : harmonies.size() - 1;
    }

    /** Calls f (character, start, length) for each note of a figure. */
    template <typename Fn>
    void forEachNote (std::string_view figure, Fn&& f)
    {
        const int step = kBar / static_cast<int> (figure.size());
        for (std::size_t i = 0; i < figure.size(); ++i)
        {
            if (figure[i] == '.' || figure[i] == '-')
                continue;
            auto end = i + 1;
            while (end < figure.size() && figure[end] == '-')
                ++end;
            f (figure[i], static_cast<int> (i) * step, static_cast<int> (end - i) * step);
        }
    }

    std::vector<LibraryNote> figureBass (const std::vector<Harmony>& harmonies, std::string_view figure, const Scale& key)
    {
        // The last bar rests on the tonic.
        const int total = harmonies.back().end;
        std::vector<LibraryNote> notes;
        std::size_t previous = harmonies.size();
        const auto low = [] (int pc) { return 38 + mod12 (pc - 38); }; // D2 - C#3
        for (int bar = 0; bar < total / kBar; ++bar)
            forEachNote (bar == total / kBar - 1 ? std::string_view ("R-----------....") : figure,
                         [&] (char what, int at, int length)
            {
                const int start = bar * kBar + at;
                const auto index = harmonyAt (harmonies, start);
                const auto& h = harmonies[index];
                const int root = low (h.bass);
                const auto above = [&] (int interval) { return root + interval <= 53 ? root + interval : root + interval - 12; };
                int note = root;
                if (index != previous || h.bass != h.root)
                    what = 'R'; // a new chord starts from its bass, an inversion stays on it
                previous = index;
                if (what == '3')
                    note = above (h.intervalAmong ({ 4, 3, 5, 2 }).value_or (0));
                else if (what == '5')
                    note = above (h.intervalAmong ({ 7, 6, 8 }).value_or (0));
                else if (what == '7')
                    note = root + h.intervalAmong ({ 10, 11, 9 }).value_or (12) - 12;
                else if (what == '8')
                    note = root + 12;
                else if (what == 'a' && index + 1 < harmonies.size() && start + length >= h.end)
                {
                    // The step of the key under the next bass, or over it when coming down.
                    const int next = low (harmonies[index + 1].bass), way = next > root ? -1 : 1;
                    note = next + way;
                    if (! key.contains (PitchClass (mod12 (note))))
                        note += way;
                }
                notes.push_back ({ std::max (kBassLow, note), start, std::min (length, h.end - start) });
            });
        return notes;
    }

    std::vector<LibraryNote> walkingBass (const StyleProgression& grid, PitchClass tonic, const Scale& key, int variant)
    {
        std::vector<LineChord> chords;
        std::vector<int> starts;
        int tick = 0;
        for (const auto& c : realiseStyleProgression (grid, tonic, { 4, 4 }))
        {
            chords.push_back ({ c.chord, c.notes, c.ticks / kTicksPerQuarter });
            starts.push_back (tick);
            tick += c.ticks;
        }
        std::vector<LibraryNote> notes;
        for (const auto& n : writeLine (chords, key, { LineRole::bass, LineRhythm::quarters, variant }))
            notes.push_back ({ n.note, starts[static_cast<std::size_t> (n.chordIndex)] + n.beat * kTicksPerQuarter, n.beats * kTicksPerQuarter });
        return notes;
    }

    /** A note of the melody before it has a pitch. */
    struct Onset
    {
        int start = 0, length = 0;
        std::size_t model = 0; // the same place in the first bar with this rhythm, itself if there is none
        double height = 0;     // where the melody should be, a note number
        bool last = false;
    };

    std::vector<Onset> melodyRhythm (const StyleRecipe& recipe, int bars, bool blues, Dice& dice)
    {
        // Two cells and an answer for A, another cell for B: a b a c, d d b c.
        const int count = static_cast<int> (recipe.cells.size());
        const int a = dice.below (count), b = (a + 1 + dice.below (count - 1)) % count;
        int d = dice.below (count);
        while (d == a || d == b)
            d = (d + 1) % count;
        const std::string_view cells[] { recipe.cells[static_cast<std::size_t> (a)], recipe.cells[static_cast<std::size_t> (b)], recipe.cells[static_cast<std::size_t> (d)] };
        const std::string_view halfClose = dice.pick (recipe.cadences), close = dice.pick (recipe.cadences);
        const double centre = 69.0 + dice.below (4), span = 5.0 + dice.below (4);

        std::vector<Onset> onsets;
        std::vector<std::pair<std::string_view, std::size_t>> firstBars; // a rhythm and its first note
        const int phrases = bars / kPhraseBars;
        for (int bar = 0; bar < bars; ++bar)
        {
            const int phrase = bar / kPhraseBars, inPhrase = bar % kPhraseBars;
            const bool contrast = phrase == phrases - (blues ? 1 : 2);
            std::string_view cell;
            if (inPhrase == 3)
                cell = phrase == phrases - 1 ? close : halfClose;
            else if (blues) // call and answer
                cell = inPhrase == 1 ? halfClose : cells[contrast ? 2 : 0];
            else
                cell = contrast ? cells[inPhrase == 2 ? 1 : 2] : cells[inPhrase == 1 ? 1 : 0];

            const auto known = std::find_if (firstBars.begin(), firstBars.end(), [&] (const auto& f) { return f.first == cell; });
            const auto first = onsets.size();
            const auto model = known != firstBars.end() ? known->second : first;
            if (known == firstBars.end())
                firstBars.emplace_back (cell, first);
            forEachNote (cell, [&] (char, int at, int length)
            {
                // An arch over each phrase, higher in the contrasting one.
                const double place = (inPhrase * kBar + at) / static_cast<double> (kPhraseBars * kBar);
                onsets.push_back ({ bar * kBar + at, length, model + (onsets.size() - first),
                                    centre + (contrast ? 3.0 : 0.0) + span * (std::sin (place * 3.14159265358979) - 0.6), false });
            });
        }
        onsets.back().last = true;
        return onsets;
    }

    double intervalCost (int from, int to, double repeated) noexcept
    {
        static constexpr double costs[] { 0, 0, 0, 0.6, 0.8, 1.6, 5.0, 2.0, 3.5, 3.5, 6.0, 9.0, 4.0 };
        const int size = std::abs (to - from);
        return size == 0 ? repeated : size <= 12 ? costs[size] : 12.0;
    }

    /** One path through the candidates; `models` is a first melody whose repeated bars are echoed (empty for none). */
    std::vector<int> melodyPath (const std::vector<Onset>& onsets, const std::vector<Harmony>& harmonies, const std::vector<int>& scale,
                                 int tonic, double repeated, const std::vector<int>& models, const std::vector<double>& taste)
    {
        constexpr int count = kMelodyHigh - kMelodyLow + 1;
        constexpr double never = 1e9;

        const auto fits = [&] (const Onset& o, int note)
        {
            const auto first = harmonyAt (harmonies, o.start);
            const bool inScale = std::find (scale.begin(), scale.end(), mod12 (note - tonic)) != scale.end();
            double cost = inScale ? 0.0 : 0.8; // the colour of the scale first
            for (auto i = first; i < harmonies.size() && harmonies[i].start < o.start + o.length; ++i)
            {
                const auto& h = harmonies[i];
                if (h.holds (note))
                    continue;
                if (! inScale && i == first)
                    return never;
                const bool exposed = o.length >= kTicksPerQuarter || o.start % (2 * kTicksPerQuarter) == 0;
                cost += exposed ? 5.0 : 1.2;
                if (h.holds (note - 1)) // a semitone over a note of the chord
                    cost += exposed ? 4.0 : 1.0;
            }
            if (o.last)
                cost += mod12 (note - tonic) == 0 ? 0.0 : 3.0;
            return cost;
        };

        std::vector<std::array<double, count>> best (onsets.size());
        std::vector<std::array<int, count>> from (onsets.size());
        for (std::size_t i = 0; i < onsets.size(); ++i)
            for (int c = 0; c < count; ++c)
            {
                const auto& o = onsets[i];
                const int note = kMelodyLow + c;
                double cost = fits (o, note) + 0.3 * std::abs (note - o.height);
                cost += taste[(o.model * 7 + static_cast<std::size_t> (c)) % taste.size()];
                if (! models.empty())
                    cost += std::min (2.5, 0.8 * std::abs (note - models[o.model]));

                int origin = 0;
                double least = i == 0 ? 0.0 : never * 10;
                for (int p = 0; i > 0 && p < count; ++p)
                {
                    const int before = kMelodyLow + p;
                    double way = best[i - 1][static_cast<std::size_t> (p)] + intervalCost (before, note, repeated);
                    if (std::abs (note - before) > 2 && ! harmonies[harmonyAt (harmonies, onsets[i - 1].start)].holds (before))
                        way += 2.0; // a passing note goes on by step
                    if (way < least)
                    {
                        least = way;
                        origin = p;
                    }
                }
                best[i][static_cast<std::size_t> (c)] = least + cost;
                from[i][static_cast<std::size_t> (c)] = origin;
            }

        std::vector<int> notes (onsets.size());
        int c = static_cast<int> (std::min_element (best.back().begin(), best.back().end()) - best.back().begin());
        for (std::size_t i = onsets.size(); i-- > 0;)
        {
            notes[i] = kMelodyLow + c;
            c = from[i][static_cast<std::size_t> (c)];
        }
        return notes;
    }

    /** The notation of parseLibraryLine. */
    std::string lineText (const std::vector<LibraryNote>& notes, int total)
    {
        static constexpr std::pair<int, const char*> values[] { { 48, "w" }, { 36, "h." }, { 24, "h" }, { 18, "q." }, { 16, "ht" }, { 12, "q" },
                                                                { 9, "e." }, { 8, "qt" }, { 6, "e" }, { 4, "et" }, { 3, "s" }, { 2, "st" } };
        static constexpr const char* names[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        std::string text;
        int tick = 0;
        const auto write = [&] (std::string name, int until)
        {
            while (tick < until)
            {
                const int room = std::min (until, (tick / kBar + 1) * kBar) - tick;
                const auto* value = std::find_if (std::begin (values), std::end (values), [room] (const auto& v) { return v.first <= room; });
                if (value == std::end (values))
                    return; // no figure is that short
                text += name + value->second + " ";
                tick += value->first;
                if (tick % kBar == 0)
                    text += "| ";
                if (name != "r")
                    name = "-";
            }
        };
        for (const auto& n : notes)
        {
            write ("r", n.start);
            write (names[mod12 (n.note)] + std::to_string (n.note / 12 - 1), n.end());
        }
        write ("r", total);
        return text;
    }
} // namespace

const char* pieceStyleName (PieceStyle style) noexcept
{
    switch (style)
    {
        case PieceStyle::Bossa: return tr ("Bossa nova");
        case PieceStyle::Funk:  return tr ("Funk");
        case PieceStyle::Pop:   return tr ("Pop");
        case PieceStyle::Blues: return tr ("Blues");
        case PieceStyle::Swing: return tr ("Swing jazz");
        case PieceStyle::Son:   return tr ("Son cubain");
        case PieceStyle::House: return tr ("House");
    }
    return "";
}

LibraryPiece generateStylePiece (PieceStyle style, unsigned variant)
{
    const auto& recipe = recipeFor (style);
    Dice dice (variant * 16u + static_cast<unsigned> (style));

    const int key = dice.below (static_cast<int> (recipe.majorKeys.size() + recipe.minorKeys.size()));
    const bool minor = key >= static_cast<int> (recipe.majorKeys.size());

    LibraryPiece piece;
    piece.id = std::string ("generated-") + recipe.id + "-" + std::to_string (variant);
    piece.title = pieceStyleName (style);
    piece.genre = PieceGenre::Style;
    piece.author = "Morceau inventé par Music Box 2";
    piece.tonic = minor ? recipe.minorKeys[static_cast<std::size_t> (key) - recipe.majorKeys.size()] : recipe.majorKeys[static_cast<std::size_t> (key)];
    piece.mode = minor ? Mode::Minor : Mode::Major;
    piece.tempo = recipe.slowest + 2 * dice.below ((recipe.fastest - recipe.slowest) / 2 + 1);
    piece.accompaniment = recipe.accompaniment;
    piece.groove = recipe.groove;
    piece.description = recipe.description;

    const auto tonic = PitchClass::fromName (piece.tonic).value_or (PitchClass (0));
    const Scale scale (tonic, minor ? scales::naturalMinor : scales::major);
    const auto grid = makeGrid (style, recipe, minor, dice);
    piece.chords = chordText (grid, tonic);
    const auto harmonies = harmoniesOf (piece);
    const int total = harmonies.back().end;

    const auto bass = recipe.bass.empty() ? walkingBass (grid, tonic, scale, dice.below (20))
                                          : figureBass (harmonies, dice.pick (recipe.bass), scale);
    piece.bass = lineText (bass, total);

    auto steps = recipe.scale;
    if (steps.empty())
        steps = minor ? std::vector<int> { 0, 2, 3, 5, 7, 8, 10 } : std::vector<int> { 0, 2, 4, 5, 7, 9, 11 };
    const auto onsets = melodyRhythm (recipe, total / kBar, style == PieceStyle::Blues, dice);
    std::vector<double> taste (211); // what makes a variant lean towards some notes
    for (auto& t : taste)
        t = 1.8 * dice.unit();
    auto notes = melodyPath (onsets, harmonies, steps, tonic.value(), recipe.repeatedNote, {}, taste);
    notes = melodyPath (onsets, harmonies, steps, tonic.value(), recipe.repeatedNote, notes, taste);

    std::vector<LibraryNote> melody;
    for (std::size_t i = 0; i < onsets.size(); ++i)
        melody.push_back ({ notes[i], onsets[i].start, onsets[i].length });
    piece.melody = lineText (melody, total);
    return piece;
}

} // namespace mbox::theory
