#include "mbox/notation/ChordSheet.h"
#include "mbox/i18n/Translation.h"

#include "mbox/notation/MusicXml.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace mbox::notation
{

namespace
{
    using Kind = SheetItem::Kind;
    using Align = SheetItem::Align;

    // ---- Text ---------------------------------------------------------------

    /** Characters of a UTF-8 text. */
    std::vector<char32_t> codePoints (const std::string& text)
    {
        std::vector<char32_t> result;
        for (std::size_t i = 0; i < text.size();)
        {
            const auto lead = static_cast<unsigned char> (text[i]);
            const std::size_t length = lead < 0x80 ? 1 : lead < 0xe0 ? 2 : lead < 0xf0 ? 3 : 4;
            char32_t c = length == 1 ? lead : lead & (0xff >> (length + 1));
            for (std::size_t k = 1; k < length && i + k < text.size(); ++k)
                c = (c << 6) | (static_cast<unsigned char> (text[i + k]) & 0x3f);
            result.push_back (c);
            i += length;
        }
        return result;
    }

    /** The text in WinAnsi (Latin-1 with a few more signs), the encoding of the PDF's fonts. */
    std::string toWinAnsi (const std::string& text)
    {
        std::string result;
        for (const char32_t c : codePoints (text))
        {
            if ((c >= 0x20 && c < 0x7f) || (c >= 0xa0 && c <= 0xff))
                result += static_cast<char> (static_cast<unsigned char> (c));
            else if (c == 0x266f) result += '#';          // sharp
            else if (c == 0x266d) result += 'b';          // flat
            else if (c == 0x2212) result += '-';          // minus
            else if (c == 0x2032) result += '\'';         // prime
            else if (c == 0x0394 || c == 0x25b3) result += "maj";
            else if (c == 0x2019) result += '\'';
            else if (c == 0x2013) result += '\x96';
            else if (c == 0x2014) result += '\x97';
            else if (c == 0x2026) result += '\x85';
            else if (c == 0x0153) result += '\x9c';
            else result += '?';
        }
        return result;
    }

    // Advance widths of Helvetica and Helvetica-Bold, characters 32 to 126, in thousandths of the size.
    constexpr std::array<int, 95> kRegular {
        278, 278, 355, 556, 556, 889, 667, 191, 333, 333, 389, 584, 278, 333, 278, 278, 556, 556, 556, 556, 556, 556, 556, 556,
        556, 556, 278, 278, 584, 584, 584, 556, 1015, 667, 667, 722, 722, 667, 611, 778, 722, 278, 500, 667, 556, 833, 722, 778,
        667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 278, 278, 278, 469, 556, 333, 556, 556, 500, 556, 556, 278, 556,
        556, 222, 222, 500, 222, 833, 556, 556, 556, 556, 333, 500, 278, 556, 500, 722, 500, 500, 500, 334, 260, 334, 584
    };
    constexpr std::array<int, 95> kBold {
        278, 333, 474, 556, 556, 889, 722, 238, 333, 333, 389, 584, 278, 333, 278, 278, 556, 556, 556, 556, 556, 556, 556, 556,
        556, 556, 333, 333, 584, 584, 584, 611, 975, 722, 722, 722, 722, 667, 611, 778, 722, 278, 556, 722, 611, 833, 722, 778,
        667, 778, 722, 667, 611, 722, 667, 944, 667, 667, 611, 333, 278, 333, 584, 556, 333, 556, 611, 556, 611, 556, 333, 611,
        611, 278, 278, 556, 278, 889, 611, 611, 611, 611, 389, 556, 333, 611, 556, 778, 556, 556, 500, 389, 280, 389, 584
    };

    double winAnsiWidth (const std::string& encoded, double size, bool bold)
    {
        int total = 0;
        for (const char ch : encoded)
        {
            const auto c = static_cast<unsigned char> (ch);
            if (c >= 32 && c < 127)
                total += (bold ? kBold : kRegular)[c - 32u];
            else if (c == 0xb7 || c == 0xec || c == 0xed || c == 0xee || c == 0xef) // middle dot, accented i
                total += 278;
            else
                total += c == 0x97 || c == 0x85 ? 1000 : c == 0xb0 ? 400 : c >= 0xc0 && c < 0xe0 ? 700 : 556;
        }
        return total * size / 1000.0;
    }

    double textWidth (const std::string& text, double size, bool bold) { return winAnsiWidth (toWinAnsi (text), size, bold); }

    std::string number (double value)
    {
        // No printf: its decimal separator follows the host's locale.
        const long long hundredths = std::llround (value * 100.0);
        const long long positive = std::llabs (hundredths);
        std::string s = (hundredths < 0 ? "-" : "") + std::to_string (positive / 100);
        if (const auto rest = positive % 100; rest != 0)
        {
            s += rest < 10 ? ".0" : ".";
            s += std::to_string (rest % 10 == 0 ? rest / 10 : rest);
        }
        return s;
    }

    // ---- Marks --------------------------------------------------------------

    struct Pen
    {
        std::vector<SheetItem>& items;

        void line (double x, double y, double x2, double y2, double thickness, double grey = 0.0, bool round = false)
        {
            SheetItem i;
            i.x = x; i.y = y; i.x2 = x2; i.y2 = y2;
            i.size = thickness; i.grey = grey; i.round = round;
            items.push_back (std::move (i));
        }
        void disc (double x, double y, double radius, double grey = 0.0)
        {
            SheetItem i;
            i.kind = Kind::disc;
            i.x = x; i.y = y; i.size = radius; i.grey = grey;
            items.push_back (std::move (i));
        }
        void ring (double x, double y, double radius, double thickness, double grey = 0.0)
        {
            SheetItem i;
            i.kind = Kind::ring;
            i.x = x; i.y = y; i.size = radius; i.thickness = thickness; i.grey = grey;
            items.push_back (std::move (i));
        }
        void text (const std::string& t, double x, double baseline, double size, Align align = Align::left, bool bold = false, double grey = 0.0)
        {
            if (t.empty())
                return;
            SheetItem i;
            i.kind = Kind::text;
            i.x = x; i.y = baseline; i.size = size; i.align = align; i.bold = bold; i.grey = grey; i.text = t;
            items.push_back (std::move (i));
        }
        /** The text, made smaller when it is wider than `room`. */
        void fitted (const std::string& t, double x, double baseline, double size, double room, Align align = Align::left, bool bold = false, double grey = 0.0)
        {
            const double width = textWidth (t, size, bold);
            text (t, x, baseline, width > room && width > 0.0 ? size * room / width : size, align, bold, grey);
        }
    };

    // ---- Content shared by the drawn sheet and the text -----------------------

    struct Diagram
    {
        const ChordSheetChord* chord;
        int uses = 0;
    };

    /** Every chord with its shape, once, in the order of the piece. */
    std::vector<Diagram> diagramsOf (const ChordSheet& sheet)
    {
        std::vector<Diagram> result;
        for (const auto& c : sheet.chords)
        {
            const auto same = std::find_if (result.begin(), result.end(), [&] (const Diagram& d)
            {
                return d.chord->symbol == c.symbol && d.chord->shape.has_value() == c.shape.has_value()
                    && (! c.shape || d.chord->shape->voicing == c.shape->voicing);
            });
            if (same == result.end())
                result.push_back ({ &c, 1 });
            else
                ++same->uses;
        }
        return result;
    }

    struct Onset
    {
        int chord = 0;
        int tick = 0;      // from the start of the bar
        bool held = false; // started in an earlier bar: only its name is written again
    };

    struct Bar
    {
        int index = 0;
        std::vector<Onset> onsets;
        std::vector<std::pair<int, std::string>> sections; // tick, label ("A x2")
    };

    theory::TimeSignature meterOf (const ChordSheet& sheet) { return sheet.meter.isValid() ? sheet.meter : theory::TimeSignature {}; }

    std::vector<Bar> barsOf (const ChordSheet& sheet)
    {
        const int barTicks = meterOf (sheet).barTicks();
        std::vector<Bar> bars;
        const auto barAt = [&] (int index) -> Bar&
        {
            while (static_cast<int> (bars.size()) <= index)
                bars.push_back ({ static_cast<int> (bars.size()), {}, {} });
            return bars[static_cast<std::size_t> (index)];
        };

        int start = 0;
        for (std::size_t i = 0; i < sheet.chords.size(); ++i)
        {
            const int chord = static_cast<int> (i);
            const int end = start + std::max (1, sheet.chords[i].ticks);
            barAt (start / barTicks).onsets.push_back ({ chord, start % barTicks, false });
            for (int b = start / barTicks + 1; b * barTicks < end; ++b)
                barAt (b).onsets.push_back ({ chord, 0, true });
            for (const auto& s : sheet.sections)
                if (s.first == chord)
                    barAt (start / barTicks).sections.emplace_back (start % barTicks, s.label + (s.repeats > 1 ? " (x" + std::to_string (s.repeats) + ")" : ""));
            start = end;
        }
        return bars;
    }

    std::string droppedText (const ChordSheetChord& c)
    {
        std::string s;
        for (const auto& d : c.dropped)
            s += (s.empty() ? std::string (tr ("sans ")) : std::string (", ")) + d;
        return s;
    }

    int fretAt (const ChordSheetChord& c, std::size_t string)
    {
        return c.shape && string < c.shape->voicing.frets.size() ? c.shape->voicing.frets[string] : -1;
    }

    // Proportions of a diagram, in string gaps.
    constexpr double kTopRow = 1.3, kFretArea = 5.2, kDegreesRow = 1.25, kSide = 1.6;
} // namespace

// ---------------------------------------------------------------------------

DiagramSize diagramSize (int numStrings, double stringGap)
{
    return { (std::max (1, numStrings) - 1 + 2.0 * kSide) * stringGap, (kTopRow + kFretArea + kDegreesRow) * stringGap };
}

void drawDiagram (std::vector<SheetItem>& items, double x, double y, double gap,
                  const instrument::GuitarVoicing& shape, int stepsPerOctave, const std::vector<std::string>& degrees)
{
    Pen pen { items };
    const int numStrings = static_cast<int> (shape.frets.size());
    if (numStrings == 0)
        return;

    const int n = std::max (1, stepsPerOctave);
    const int usualRows = std::max (1, instrument::pitchFromTwelveTet (4, n));
    const int highest = shape.highestFret();
    const bool fromNut = highest <= usualRows;
    const int firstFret = fromNut ? 1 : shape.lowestFret();
    const int rows = std::max (usualRows, highest - firstFret + 1);

    const double left = x + kSide * gap, right = left + (numStrings - 1) * gap;
    const double top = y + kTopRow * gap, bottom = top + kFretArea * gap;
    const double rowHeight = kFretArea * gap / rows;
    const auto stringX = [&] (int s) { return left + s * gap; };
    const auto fretY = [&] (int fret) { return top + (fret - firstFret + 0.5) * rowHeight; };

    for (int r = 0; r <= rows; ++r)
        pen.line (left, top + r * rowHeight, right, top + r * rowHeight, 0.06 * gap, n > 12 ? 0.6 : 0.35);
    for (int s = 0; s < numStrings; ++s)
        pen.line (stringX (s), top, stringX (s), bottom, 0.08 * gap, 0.2);
    if (fromNut)
        pen.line (left - 0.05 * gap, top, right + 0.05 * gap, top, 0.3 * gap);
    else
        pen.text (std::to_string (firstFret), left - 0.7 * gap, top + 0.5 * rowHeight + 0.35 * gap, 0.95 * gap, Align::right, true);

    // Frets of a finer temperament are closer together than the discs are wide: the discs stay readable.
    const double radius = std::max (0.3 * gap, std::min (0.44 * gap, 0.46 * rowHeight));
    const auto fingering = instrument::fingerVoicing (shape.frets, n);
    if (fingering && fingering->barre)
    {
        const auto& b = *fingering->barre;
        pen.line (stringX (b.firstString), fretY (b.fret), stringX (b.lastString), fretY (b.fret), 2.0 * radius, 0.0, true);
    }

    for (int s = 0; s < numStrings; ++s)
    {
        const auto i = static_cast<std::size_t> (s);
        const int fret = shape.frets[i];
        const double markY = top - 0.65 * gap, mark = 0.24 * gap;
        if (fret < 0)
        {
            pen.line (stringX (s) - mark, markY - mark, stringX (s) + mark, markY + mark, 0.1 * gap, 0.3);
            pen.line (stringX (s) - mark, markY + mark, stringX (s) + mark, markY - mark, 0.1 * gap, 0.3);
            continue;
        }
        if (fret == 0)
        {
            pen.ring (stringX (s), markY, 0.27 * gap, 0.1 * gap);
        }
        else
        {
            pen.disc (stringX (s), fretY (fret), radius);
            if (fingering && fingering->fingers[i] > 0)
                pen.text (std::to_string (fingering->fingers[i]), stringX (s), fretY (fret) + 0.72 * radius, 2.0 * radius, Align::centre, true, 1.0);
        }
        if (i < degrees.size())
            pen.fitted (degrees[i], stringX (s), bottom + 1.0 * gap, 0.85 * gap, 0.95 * gap, Align::centre, false, 0.3);
    }
}

// ---------------------------------------------------------------------------

std::vector<SheetPage> layoutChordSheet (const ChordSheet& sheet, double pageHeight)
{
    constexpr double kMargin = 42.0, kWidth = kPageWidth - 2.0 * kMargin;
    const bool paged = pageHeight > 0.0;
    const double pageBottom = paged ? pageHeight - kMargin : 1.0e9;

    std::vector<SheetPage> pages;
    double y = 0.0;
    const auto newPage = [&]
    {
        pages.push_back ({ kPageWidth, pageHeight, {} });
        y = kMargin;
    };
    const auto pen = [&] { return Pen { pages.back().items }; };
    const auto need = [&] (double height)
    {
        if (y + height > pageBottom)
            newPage();
    };

    newPage();
    pen().fitted (sheet.title, kMargin, y + 16.0, 20.0, kWidth, Align::left, true);
    pen().fitted (sheet.subtitle, kMargin, y + 33.0, 10.0, kWidth, Align::left, false, 0.35);
    y += 50.0;

    // Diagrams, in rows.
    const int numStrings = static_cast<int> (sheet.stringNames.size());
    constexpr double kGap = 10.0, kNameRow = 17.0, kNoteRow = 11.0;
    const auto size = diagramSize (numStrings, kGap);
    const int perRow = std::max (1, static_cast<int> (kWidth / (size.width + 12.0)));
    const double cell = kWidth / perRow;
    const auto diagrams = diagramsOf (sheet);
    for (std::size_t i = 0; i < diagrams.size(); i += static_cast<std::size_t> (perRow))
    {
        const auto rowEnd = std::min (diagrams.size(), i + static_cast<std::size_t> (perRow));
        const bool notes = std::any_of (diagrams.begin() + static_cast<std::ptrdiff_t> (i), diagrams.begin() + static_cast<std::ptrdiff_t> (rowEnd),
                                        [] (const Diagram& d) { return ! d.chord->dropped.empty(); });
        const double height = kNameRow + size.height + (notes ? kNoteRow : 0.0) + 12.0;
        need (height);
        for (std::size_t k = i; k < rowEnd; ++k)
        {
            const auto& c = *diagrams[k].chord;
            const double centre = kMargin + (static_cast<double> (k - i) + 0.5) * cell;
            pen().fitted (c.symbol, centre, y + 11.0, 13.0, cell - 6.0, Align::centre, true);
            if (c.shape)
            {
                drawDiagram (pages.back().items, centre - 0.5 * size.width, y + kNameRow, kGap, c.shape->voicing, sheet.stepsPerOctave, c.degrees);
                pen().fitted (droppedText (c), centre, y + kNameRow + size.height + 8.0, 8.0, cell - 6.0, Align::centre, false, 0.35);
            }
            else
            {
                pen().text (tr ("injouable"), centre, y + kNameRow + 0.5 * size.height, 9.0, Align::centre, false, 0.35);
            }
        }
        y += height;
    }
    y += 6.0;

    // Tablature: bars spread over systems, as wide as their chords need.
    const auto bars = barsOf (sheet);
    const int barTicks = meterOf (sheet).barTicks();
    constexpr double kLineGap = 8.0, kClef = 20.0, kBarPad = 9.0, kSymbolSize = 11.0, kFretSize = 9.0;
    const auto symbolOf = [&] (const Onset& o)
    {
        const auto& s = sheet.chords[static_cast<std::size_t> (o.chord)].symbol;
        return o.held ? "(" + s + ")" : s;
    };
    const auto naturalWidth = [&] (const Bar& bar)
    {
        double width = 82.0;
        for (std::size_t i = 0; i < bar.onsets.size(); ++i)
        {
            const int next = i + 1 < bar.onsets.size() ? bar.onsets[i + 1].tick : barTicks;
            const double needed = std::max (20.0, textWidth (symbolOf (bar.onsets[i]), kSymbolSize, true) + 6.0);
            width = std::max (width, 2.0 * kBarPad + needed * barTicks / std::max (1, next - bar.onsets[i].tick));
        }
        return std::min (width, kWidth - kClef);
    };

    const double staffHeight = std::max (0, numStrings - 1) * kLineGap;
    for (std::size_t first = 0; first < bars.size();)
    {
        double natural = 0.0;
        std::size_t end = first;
        while (end < bars.size() && (end == first || (natural + naturalWidth (bars[end]) <= kWidth - kClef && end - first < 4)))
            natural += naturalWidth (bars[end++]);
        const bool last = end == bars.size();
        // A short last system keeps the width of its bars instead of filling the line.
        const double stretch = last && end - first < 4 ? std::min ((kWidth - kClef) / natural, 1.3) : (kWidth - kClef) / natural;

        const bool sections = std::any_of (bars.begin() + static_cast<std::ptrdiff_t> (first), bars.begin() + static_cast<std::ptrdiff_t> (end),
                                           [] (const Bar& b) { return ! b.sections.empty(); });
        const double above = (sections ? 17.0 : 0.0) + 18.0;
        need (above + staffHeight + 24.0);
        const double top = y + above, bottom = top + staffHeight;
        const auto lineY = [&] (std::size_t string) { return bottom - static_cast<double> (string) * kLineGap; };
        const double systemWidth = kClef + natural * stretch;

        for (int s = 0; s < numStrings; ++s)
            pen().line (kMargin, lineY (static_cast<std::size_t> (s)), kMargin + systemWidth, lineY (static_cast<std::size_t> (s)), 0.5, 0.55);
        pen().line (kMargin, top, kMargin, bottom, 0.9);
        for (int k = 0; k < 3; ++k)
            pen().text (std::string (1, "TAB"[k]), kMargin + 9.0, 0.5 * (top + bottom) + (k - 1) * 11.0 + 4.0, 11.0, Align::centre, true, 0.25);

        double x = kMargin + kClef;
        for (std::size_t b = first; b < end; ++b)
        {
            const auto& bar = bars[b];
            const double width = naturalWidth (bar) * stretch;
            const double pad = kBarPad;
            const auto tickX = [&] (int tick) { return x + pad + (width - 2.0 * pad) * tick / barTicks; };

            if (b == first)
                pen().text (std::to_string (bar.index + 1), kMargin, top - 5.0, 7.0, Align::left, false, 0.35);
            for (const auto& [tick, label] : bar.sections)
            {
                const double labelX = tickX (tick);
                pen().text (label, labelX, top - 21.0, 11.0, Align::left, true, 0.0);
                pen().line (labelX, top - 18.0, labelX + textWidth (label, 11.0, true), top - 18.0, 0.8);
            }

            for (const auto& o : bar.onsets)
            {
                const auto& c = sheet.chords[static_cast<std::size_t> (o.chord)];
                pen().text (symbolOf (o), tickX (o.tick), top - 5.5, kSymbolSize, Align::left, true, o.held ? 0.5 : 0.0);
                if (o.held)
                    continue;
                const double centre = tickX (o.tick) + 5.0;
                if (! c.shape)
                    pen().text ("?", centre, 0.5 * (top + bottom) + 3.5, 11.0, Align::centre, true, 0.35);
                for (std::size_t s = 0; s < static_cast<std::size_t> (numStrings); ++s)
                    if (const int fret = fretAt (c, s); fret >= 0)
                    {
                        const auto text = std::to_string (fret);
                        const double half = 0.5 * textWidth (text, kFretSize, true) + 1.2;
                        pen().line (centre - half, lineY (s), centre + half, lineY (s), 3.0, 1.0); // a gap in the string
                        pen().text (text, centre, lineY (s) + 0.36 * kFretSize, kFretSize, Align::centre, true);
                    }
            }

            x += width;
            const bool lastBar = b + 1 == bars.size();
            const bool sectionNext = ! lastBar && ! bars[b + 1].sections.empty() && bars[b + 1].sections.front().first == 0;
            if (lastBar || sectionNext)
                pen().line (x - 3.5, top, x - 3.5, bottom, 0.8);
            pen().line (x, top, x, bottom, lastBar ? 2.2 : 0.8);
        }

        y = bottom + 24.0;
        first = end;
    }

    if (! paged)
        pages.back().height = y + kMargin - 24.0;
    else if (pages.size() > 1)
        for (std::size_t p = 0; p < pages.size(); ++p)
            Pen { pages[p].items }.text (std::to_string (p + 1) + " / " + std::to_string (pages.size()), kPageWidth - kMargin, pageHeight - 24.0, 8.0,
                                         Align::right, false, 0.35);
    return pages;
}

// ---------------------------------------------------------------------------

std::string writeSvg (const SheetPage& page)
{
    const auto colour = [] (double grey)
    {
        char hex[8];
        const int v = std::clamp (static_cast<int> (std::lround (grey * 255.0)), 0, 255);
        std::snprintf (hex, sizeof hex, "#%02x%02x%02x", v, v, v);
        return std::string (hex);
    };

    std::string s = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<svg xmlns=\"http://www.w3.org/2000/svg\" width=\"" + number (page.width) + "pt\" height=\""
                  + number (page.height) + "pt\" viewBox=\"0 0 " + number (page.width) + " " + number (page.height)
                  + "\" font-family=\"Helvetica, Arial, sans-serif\">\n<rect width=\"100%\" height=\"100%\" fill=\"#ffffff\"/>\n";
    for (const auto& i : page.items)
        switch (i.kind)
        {
            case Kind::line:
                s += "<line x1=\"" + number (i.x) + "\" y1=\"" + number (i.y) + "\" x2=\"" + number (i.x2) + "\" y2=\"" + number (i.y2) + "\" stroke=\""
                   + colour (i.grey) + "\" stroke-width=\"" + number (i.size) + "\"" + (i.round ? " stroke-linecap=\"round\"" : "") + "/>\n";
                break;
            case Kind::disc:
                s += "<circle cx=\"" + number (i.x) + "\" cy=\"" + number (i.y) + "\" r=\"" + number (i.size) + "\" fill=\"" + colour (i.grey) + "\"/>\n";
                break;
            case Kind::ring:
                s += "<circle cx=\"" + number (i.x) + "\" cy=\"" + number (i.y) + "\" r=\"" + number (i.size) + "\" fill=\"none\" stroke=\"" + colour (i.grey)
                   + "\" stroke-width=\"" + number (i.thickness) + "\"/>\n";
                break;
            case Kind::text:
                s += "<text x=\"" + number (i.x) + "\" y=\"" + number (i.y) + "\" font-size=\"" + number (i.size) + "\" fill=\"" + colour (i.grey) + "\""
                   + (i.bold ? " font-weight=\"bold\"" : "")
                   + (i.align == Align::centre ? " text-anchor=\"middle\"" : i.align == Align::right ? " text-anchor=\"end\"" : "") + ">"
                   + escapeXml (i.text) + "</text>\n";
                break;
        }
    return s + "</svg>\n";
}

std::string writePdf (const std::vector<SheetPage>& pages, const std::string& title)
{
    const auto escaped = [] (const std::string& encoded)
    {
        std::string s;
        for (const char c : encoded)
        {
            if (c == '(' || c == ')' || c == '\\')
                s += '\\';
            s += c;
        }
        return s;
    };

    const auto contentOf = [&] (const SheetPage& page)
    {
        std::string s;
        const auto point = [&] (double x, double y) { return number (x) + " " + number (page.height - y) + " "; }; // y up in a PDF
        for (const auto& i : page.items)
        {
            const auto grey = number (i.grey);
            if (i.kind == Kind::line)
            {
                s += grey + " G " + number (i.size) + " w " + (i.round ? "1 J " : "0 J ") + point (i.x, i.y) + "m " + point (i.x2, i.y2) + "l S\n";
            }
            else if (i.kind == Kind::text)
            {
                const auto encoded = toWinAnsi (i.text);
                const double width = winAnsiWidth (encoded, i.size, i.bold);
                const double x = i.align == Align::centre ? i.x - 0.5 * width : i.align == Align::right ? i.x - width : i.x;
                s += "BT " + grey + " g /" + (i.bold ? "F2 " : "F1 ") + number (i.size) + " Tf " + point (x, i.y) + "Td (" + escaped (encoded) + ") Tj ET\n";
            }
            else
            {
                const double r = i.size, k = 0.5523 * r; // a circle as four Bezier curves
                s += (i.kind == Kind::disc ? grey + " g " : grey + " G " + number (i.thickness) + " w ") + point (i.x + r, i.y) + "m "
                   + point (i.x + r, i.y + k) + point (i.x + k, i.y + r) + point (i.x, i.y + r) + "c "
                   + point (i.x - k, i.y + r) + point (i.x - r, i.y + k) + point (i.x - r, i.y) + "c "
                   + point (i.x - r, i.y - k) + point (i.x - k, i.y - r) + point (i.x, i.y - r) + "c "
                   + point (i.x + k, i.y - r) + point (i.x + r, i.y - k) + point (i.x + r, i.y) + "c " + (i.kind == Kind::disc ? "f\n" : "s\n");
            }
        }
        return s;
    };

    // Objects 1 catalogue, 2 page tree, 3 and 4 fonts, 5 information, then a page and its content for each page.
    std::string pdf = "%PDF-1.4\n%\xe2\xe3\xcf\xd3\n";
    std::vector<std::size_t> offsets;
    const auto object = [&] (const std::string& body)
    {
        offsets.push_back (pdf.size());
        pdf += std::to_string (offsets.size()) + " 0 obj\n" + body + "\nendobj\n";
    };

    std::string kids;
    for (std::size_t p = 0; p < pages.size(); ++p)
        kids += std::to_string (6 + 2 * p) + " 0 R ";
    object ("<< /Type /Catalog /Pages 2 0 R >>");
    object ("<< /Type /Pages /Kids [ " + kids + "] /Count " + std::to_string (pages.size()) + " >>");
    object ("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica /Encoding /WinAnsiEncoding >>");
    object ("<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold /Encoding /WinAnsiEncoding >>");
    object ("<< /Title (" + escaped (toWinAnsi (title)) + ") /Producer (Music Box 2) >>");
    for (std::size_t p = 0; p < pages.size(); ++p)
    {
        object ("<< /Type /Page /Parent 2 0 R /MediaBox [ 0 0 " + number (pages[p].width) + " " + number (pages[p].height)
                + " ] /Resources << /Font << /F1 3 0 R /F2 4 0 R >> >> /Contents " + std::to_string (7 + 2 * p) + " 0 R >>");
        const auto content = contentOf (pages[p]);
        object ("<< /Length " + std::to_string (content.size()) + " >>\nstream\n" + content + "endstream");
    }

    const auto xref = pdf.size();
    pdf += "xref\n0 " + std::to_string (offsets.size() + 1) + "\n0000000000 65535 f \n";
    for (const auto offset : offsets)
    {
        const auto digits = std::to_string (offset);
        pdf += std::string (10 - std::min<std::size_t> (10, digits.size()), '0') + digits + " 00000 n \n";
    }
    pdf += "trailer\n<< /Size " + std::to_string (offsets.size() + 1) + " /Root 1 0 R /Info 5 0 R >>\nstartxref\n" + std::to_string (xref) + "\n%%EOF\n";
    return pdf;
}

// ---------------------------------------------------------------------------

std::string writeTextTab (const ChordSheet& sheet, int columns)
{
    const auto length = [] (const std::string& text) { return codePoints (text).size(); };
    const auto padded = [&] (std::string text, std::size_t width, char fill = ' ')
    {
        if (const auto l = length (text); l < width)
            text.append (width - l, fill);
        return text;
    };
    const auto trimmed = [] (std::string text)
    {
        text.erase (text.find_last_not_of (' ') + 1);
        return text;
    };

    const std::size_t numStrings = sheet.stringNames.size();
    std::string out = sheet.title + "\n" + sheet.subtitle + "\n\n" + tr ("Accords (de la corde grave à la corde aiguë, x = corde étouffée)") + "\n";

    // Shapes: "Am7   x02010   doigts x02010".
    const auto diagrams = diagramsOf (sheet);
    std::size_t nameWidth = 6, shapeWidth = numStrings;
    std::vector<std::string> shapes;
    for (const auto& d : diagrams)
    {
        nameWidth = std::max (nameWidth, length (d.chord->symbol));
        std::string shape;
        if (d.chord->shape)
        {
            const bool wide = d.chord->shape->voicing.highestFret() > 9; // "x-10-12-12-11-10"
            for (std::size_t s = 0; s < numStrings; ++s)
                shape += (wide && s > 0 ? "-" : "") + (fretAt (*d.chord, s) < 0 ? std::string ("x") : std::to_string (fretAt (*d.chord, s)));
        }
        else
        {
            shape = tr ("injouable");
        }
        shapeWidth = std::max (shapeWidth, shape.size());
        shapes.push_back (std::move (shape));
    }
    for (std::size_t i = 0; i < diagrams.size(); ++i)
    {
        const auto& c = *diagrams[i].chord;
        std::string line = "  " + padded (c.symbol, nameWidth) + "  " + padded (shapes[i], shapeWidth);
        if (const auto fingering = c.shape ? instrument::fingerVoicing (c.shape->voicing.frets, sheet.stepsPerOctave) : std::nullopt)
        {
            line += "  " + std::string (tr ("doigts")) + " ";
            for (std::size_t s = 0; s < numStrings; ++s)
                line += fretAt (c, s) < 0 ? "x" : std::to_string (fingering->fingers[s]);
        }
        if (! c.dropped.empty())
            line += "  (" + droppedText (c) + ")";
        out += trimmed (std::move (line)) + "\n";
    }

    // Strings from the highest, each bar as columns of text of the same width.
    std::size_t margin = 1;
    for (const auto& name : sheet.stringNames)
        margin = std::max (margin, length (name));

    struct Block
    {
        std::string sections, symbols;
        std::vector<std::string> strings;
    };
    const int barTicks = meterOf (sheet).barTicks();
    std::vector<Block> blocks;
    for (const auto& bar : barsOf (sheet))
    {
        Block block;
        block.strings.assign (numStrings, "-");
        block.symbols = " ";
        const auto widthNow = [&] { return numStrings > 0 ? block.strings.front().size() : length (block.symbols); };
        const auto extendTo = [&] (std::size_t width)
        {
            block.symbols = padded (block.symbols, width);
            for (auto& s : block.strings)
                s = padded (s, width, '-');
        };
        for (std::size_t i = 0; i < bar.onsets.size(); ++i)
        {
            const auto& o = bar.onsets[i];
            const auto& c = sheet.chords[static_cast<std::size_t> (o.chord)];
            extendTo (std::max (widthNow(), length (block.symbols) + (i > 0 ? 1u : 0u)));
            extendTo (std::max (widthNow(), static_cast<std::size_t> (1 + o.tick / 3)));
            for (const auto& [tick, label] : bar.sections)
                if (tick == o.tick && ! o.held)
                    block.sections = padded (block.sections, widthNow()) + "[" + label + "] ";
            block.symbols += o.held ? "(" + c.symbol + ")" : c.symbol;
            if (! o.held)
            {
                std::size_t fretWidth = 1;
                for (std::size_t s = 0; s < numStrings; ++s)
                    fretWidth = std::max (fretWidth, std::to_string (std::max (0, fretAt (c, s))).size());
                for (std::size_t s = 0; s < numStrings; ++s)
                    block.strings[s] += padded (fretAt (c, s) >= 0 ? std::to_string (fretAt (c, s)) : (c.shape ? "-" : "?"), fretWidth, '-');
            }
            extendTo (widthNow() + 1);
        }
        extendTo (std::max ({ widthNow(), length (block.symbols) + 1, length (block.sections), static_cast<std::size_t> (1 + barTicks / 3) }));
        block.sections = padded (block.sections, widthNow());
        blocks.push_back (std::move (block));
    }

    for (std::size_t first = 0; first < blocks.size();)
    {
        std::string sections (margin + 1, ' '), symbols (margin + 1, ' ');
        std::vector<std::string> strings;
        for (std::size_t s = 0; s < numStrings; ++s)
            strings.push_back (padded (sheet.stringNames[s], margin) + "|");

        std::size_t end = first;
        for (; end < blocks.size(); ++end)
        {
            const auto& b = blocks[end];
            if (end > first && length (symbols) + length (b.symbols) + 1 > static_cast<std::size_t> (std::max (1, columns)))
                break;
            sections += b.sections + " ";
            symbols += b.symbols + " ";
            for (std::size_t s = 0; s < numStrings; ++s)
                strings[s] += b.strings[s] + "|";
        }
        out += "\n";
        if (sections = trimmed (std::move (sections)); ! sections.empty())
            out += sections + "\n";
        out += trimmed (std::move (symbols)) + "\n";
        for (std::size_t s = numStrings; s-- > 0;)
            out += strings[s] + "\n";
        first = end;
    }
    return out;
}

} // namespace mbox::notation
