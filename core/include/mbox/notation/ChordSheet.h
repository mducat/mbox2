#pragma once

#include "mbox/instrument/ChordFretting.h"
#include "mbox/theory/Form.h"
#include "mbox/theory/Meter.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::notation
{

/**
    A sheet for a guitarist (or a bass / ukulele player): the chord diagrams of
    the piece, each one once, then the tablature of its bars.

    The sheet is laid out once as a list of lines, discs and texts, drawn as is
    by every output: PDF, SVG, and the plugin (screen and PNG). The plain text
    version is written separately. All texts are UTF-8.
*/

struct ChordSheetChord
{
    std::string symbol;                              // "C#m7"
    std::optional<instrument::FrettedChord> shape;   // empty: nobody can play it on this instrument
    std::vector<std::string> degrees;                // under each string of the diagram ("1", "b3"...), empty = muted; may be left empty
    std::vector<std::string> dropped;                // degrees left out ("5")
    int ticks = 48;
};

struct ChordSheet
{
    std::string title;
    std::string subtitle;                  // key, tempo, tuning...
    std::vector<std::string> stringNames;  // lowest string first (one per string)
    int stepsPerOctave = 12;               // frets per octave
    theory::TimeSignature meter;
    std::vector<ChordSheetChord> chords;
    std::vector<theory::FormSection> sections;
};

/** One mark of a drawing. Coordinates in points, y down. */
struct SheetItem
{
    enum class Kind
    {
        line,   // (x, y) to (x2, y2), `size` thick, round ends when `round`
        disc,   // centre (x, y), radius `size`
        ring,   // same, only the outline, `thickness` thick
        text    // `size` high, (x, y) on the baseline: left end, centre or right end
    };
    enum class Align { left, centre, right };

    Kind kind = Kind::line;
    double x = 0.0, y = 0.0, x2 = 0.0, y2 = 0.0;
    double size = 1.0, thickness = 0.0;
    double grey = 0.0;       // 0 = ink, 1 = paper
    bool round = false, bold = false;
    Align align = Align::left;
    std::string text;
};

struct SheetPage
{
    double width = 0.0, height = 0.0;
    std::vector<SheetItem> items;
};

/** Size of a chord diagram, from its x / o row to its degrees (its name is not part of it). */
struct DiagramSize
{
    double width = 0.0, height = 0.0;
};
DiagramSize diagramSize (int numStrings, double stringGap);

/**
    Draws a shape in a box whose top left corner is (x, y): strings from the
    lowest on the left, the nut or the number of the first fret shown, a disc
    with the finger (1 index .. 4 little finger) on each pressed string, "x" and
    "o" above the muted and open strings, the degrees under the strings.
    The box shows four frets of 12-TET, or as many frets of another
    temperament as the hand covers.
*/
void drawDiagram (std::vector<SheetItem>& items, double x, double y, double stringGap,
                  const instrument::GuitarVoicing& shape, int stepsPerOctave, const std::vector<std::string>& degrees);

/** A4 portrait, in points. */
inline constexpr double kPageWidth = 595.0, kPageHeight = 842.0;

/** Lays the sheet out on pages of `pageHeight`, or on a single page as high as needed when it is 0. */
std::vector<SheetPage> layoutChordSheet (const ChordSheet& sheet, double pageHeight = kPageHeight);

std::string writeSvg (const SheetPage& page);

/** A PDF 1.4 file (vector, Helvetica): the bytes of the file. */
std::string writePdf (const std::vector<SheetPage>& pages, const std::string& title);

/** The sheet as plain text, for a fixed-width font: a line per chord shape, then the tablature, `columns` wide at most when a bar allows it. */
std::string writeTextTab (const ChordSheet& sheet, int columns = 80);

} // namespace mbox::notation
