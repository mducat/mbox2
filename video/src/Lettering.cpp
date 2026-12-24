#include "Lettering.h"

#include <algorithm>
#include <vector>

namespace mbox::video
{

namespace
{
    /**
        Strokes on a grid: capitals from line 0 to line 6, small letters from
        line 2, tails to line 8. A stroke is a run of points "xy", strokes are
        separated by spaces; a single point is a dot.
    */
    struct Glyph
    {
        std::string_view character;
        int width;
        std::string_view strokes;
    };

    constexpr Glyph kGlyphs[] {
        { "A", 4, "062046 1434" },
        { "B", 4, "06003041423303 3344453606" },
        { "C", 4, "4130100105163645" },
        { "D", 4, "00062644422000" },
        { "E", 4, "40000646 0333" },
        { "F", 4, "400006 0333" },
        { "G", 4, "41301001051636454323" },
        { "L", 3, "000636" },
        { "M", 4, "0600234046" },
        { "R", 4, "06003041423303 2346" },
        { "S", 4, "413010010213334445361605" },
        { "a", 3, "12223336 341405162635" },
        { "b", 3, "00062635332203" },
        { "d", 3, "30361605031232" },
        { "e", 3, "04343322120305162635" },
        { "\xC3\xA9", 3, "04343322120305162635 1120" },
        { "g", 3, "321203051636 32372808" },
        { "i", 0, "0206 00" },
        { "j", 1, "121708 10" },
        { "l", 0, "0006" },
        { "m", 4, "0602 03122326 23324346" },
        { "n", 3, "0602 0312223336" },
        { "o", 3, "122233352616050312" },
        { "s", 3, "33221203142435261605" },
        { "t", 2, "101526 0222" },
        { "u", 3, "0205162635 3236" },
        { "0", 3, "102031352616050110" },
        { "1", 1, "011016" },
        { "2", 3, "01102031320636" },
        { "3", 3, "01102031322313 233435261605" },
        { "4", 3, "200434 2226" },
        { "5", 3, "300003233435261605" },
        { "6", 3, "30200105162635342303" },
        { "7", 3, "003016" },
        { "8", 3, "102031322313020110 1304051626353423" },
        { "9", 3, "33130201102031352606" },
        { "#", 3, "1016 2026 0232 0434" },
        { "+", 2, "0424 1315" },
        { "-", 2, "0424" },
        { "(", 1, "10010516" },
        { ")", 1, "00111506" },
        { "/", 2, "2006" },
        { ",", 1, "1507" },
        { " ", 2, "" },
    };
    constexpr float kGap = 1.5f; // between two characters, in grid units

    /** Next character of the text, taken off it. nullptr: none of ours. */
    const Glyph* next (std::string_view& text)
    {
        for (const auto& g : kGlyphs)
            if (text.starts_with (g.character))
            {
                text.remove_prefix (g.character.size());
                return &g;
            }
        text.remove_prefix (1);
        return nullptr;
    }
}

float widthOf (std::string_view text, float size)
{
    float units = 0.0f;
    while (! text.empty())
        if (const auto* g = next (text))
            units += static_cast<float> (g->width) + kGap;
    return std::max (0.0f, units - kGap) * size / 6.0f;
}

void write (Canvas& canvas, std::string_view text, Point centre, float size, Colour colour)
{
    const float unit = size / 6.0f, thickness = std::max (1.0f, 0.13f * size);
    Point pen { centre.x - 0.5f * widthOf (text, size), centre.y - 0.5f * size };
    std::vector<Point> stroke;
    while (! text.empty())
    {
        const auto* g = next (text);
        if (g == nullptr)
            continue;
        auto finish = [&]
        {
            if (stroke.size() == 1)
                canvas.disc (stroke.front(), 0.75f * thickness, colour);
            else if (stroke.size() > 1)
                canvas.polyline (stroke, thickness, colour);
            stroke.clear();
        };
        for (std::size_t i = 0; i < g->strokes.size();)
        {
            if (g->strokes[i] == ' ')
            {
                finish();
                ++i;
                continue;
            }
            stroke.push_back ({ pen.x + static_cast<float> (g->strokes[i] - '0') * unit, pen.y + static_cast<float> (g->strokes[i + 1] - '0') * unit });
            i += 2;
        }
        finish();
        pen.x += (static_cast<float> (g->width) + kGap) * unit;
    }
}

} // namespace mbox::video
