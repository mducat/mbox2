#include <catch2/catch_test_macros.hpp>

#include "mbox/notation/ChordSheet.h"

#include <algorithm>
#include <sstream>

using namespace mbox;
using namespace mbox::notation;

namespace
{
    ChordSheetChord chord (std::string symbol, std::vector<int> frets, int ticks = 48)
    {
        ChordSheetChord c;
        c.symbol = std::move (symbol);
        c.shape = instrument::FrettedChord { { std::move (frets) }, {}, true, false };
        c.ticks = ticks;
        return c;
    }

    ChordSheet example()
    {
        ChordSheet s;
        s.title = "Été (essai)";
        s.subtitle = "Do majeur";
        s.stringNames = { "E", "A", "D", "G", "B", "e" };
        s.chords = { chord ("C", { -1, 3, 2, 0, 1, 0 }), chord ("G", { 3, 2, 0, 0, 0, 3 }, 24), chord ("F", { 1, 3, 3, 2, 1, 1 }, 24),
                     chord ("C", { -1, 3, 2, 0, 1, 0 }, 96) };
        s.sections = { { "A", 0, 2 } };
        return s;
    }

    bool contains (const std::string& text, const std::string& part) { return text.find (part) != std::string::npos; }

    int count (const std::string& text, const std::string& part)
    {
        int n = 0;
        for (auto at = text.find (part); at != std::string::npos; at = text.find (part, at + part.size()))
            ++n;
        return n;
    }
}

TEST_CASE ("Text tablature")
{
    const auto text = writeTextTab (example());
    CHECK (contains (text, "  C       x32010  doigts x32010\n"));
    CHECK (contains (text, "  F       133211  doigts 134211\n"));
    CHECK (count (text, "x32010  doigts") == 1); // each shape once
    CHECK (contains (text, "[A (x2)]"));
    CHECK (contains (text, "(C)")); // the last chord is held in a fourth bar
    CHECK (contains (text, "\ne|-0"));
    CHECK (contains (text, "\nE|--"));

    // The strings of a system have the same length, within the width asked for.
    for (const int columns : { 40, 80 })
    {
        std::istringstream lines (writeTextTab (example(), columns));
        std::size_t width = 0;
        int inSystem = 0;
        for (std::string line; std::getline (lines, line);)
        {
            if (line.size() > 2 && line[1] == '|')
            {
                if (inSystem++ > 0)
                    CHECK (line.size() == width);
                width = line.size();
                CHECK (static_cast<int> (width) <= columns);
            }
            else
            {
                inSystem = 0;
            }
        }
    }
}

TEST_CASE ("The sheet stays inside its pages")
{
    auto sheet = example();
    for (int i = 0; i < 120; ++i)
        sheet.chords.push_back (chord ("C" + std::to_string (i), { -1, 3, 2, 0, 1, 0 }, 12 + 12 * (i % 5)));

    const auto pages = layoutChordSheet (sheet);
    CHECK (pages.size() > 1);
    for (const auto& page : pages)
        for (const auto& i : page.items)
        {
            CHECK (i.x >= 0.0);
            CHECK (i.x <= page.width);
            CHECK (i.y >= 0.0);
            CHECK (i.y <= page.height);
        }

    const auto single = layoutChordSheet (sheet, 0.0);
    REQUIRE (single.size() == 1);
    CHECK (single.front().height > kPageHeight);
    for (const auto& i : single.front().items)
        CHECK (i.y <= single.front().height);
}

TEST_CASE ("PDF offsets and encoding")
{
    const auto sheet = example();
    const auto pdf = writePdf (layoutChordSheet (sheet), sheet.title);
    CHECK (pdf.starts_with ("%PDF-1.4"));
    CHECK (contains (pdf, "\xc9t\xe9 \\(essai\\)")); // Latin-1, escaped
    const auto xref = pdf.rfind ("startxref\n");
    REQUIRE (xref != std::string::npos);
    const auto table = static_cast<std::size_t> (std::stoul (pdf.substr (xref + 10)));
    CHECK (pdf.substr (table, 4) == "xref");

    // Every entry of the table points at its object.
    std::istringstream entries (pdf.substr (table));
    std::string word;
    int first = 0, size = 0;
    entries >> word >> first >> size;
    std::string offset, generation, kind;
    entries >> offset >> generation >> kind;
    for (int i = 1; i < size; ++i)
    {
        entries >> offset >> generation >> kind;
        const auto expected = std::to_string (i) + " 0 obj";
        CHECK (pdf.substr (std::stoul (offset), expected.size()) == expected);
    }
}

TEST_CASE ("SVG escapes its texts")
{
    auto sheet = example();
    sheet.title = "A & B <1>";
    const auto svg = writeSvg (layoutChordSheet (sheet, 0.0).front());
    CHECK (contains (svg, "A &amp; B &lt;1&gt;"));
    CHECK (contains (svg, "</svg>"));
}

TEST_CASE ("An unplayable chord and an empty piece are written too")
{
    ChordSheet sheet = example();
    sheet.chords.front().shape.reset();
    CHECK (contains (writeTextTab (sheet), "injouable"));
    CHECK (contains (writeSvg (layoutChordSheet (sheet, 0.0).front()), "injouable"));

    sheet.chords.clear();
    sheet.sections.clear();
    CHECK (layoutChordSheet (sheet).size() == 1);
    CHECK_FALSE (writeTextTab (sheet).empty());
}
