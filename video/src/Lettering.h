#pragma once

#include "mbox/video/Canvas.h"

#include <string_view>

namespace mbox::video
{

/**
    Writes a note or chord name ("Sol", "Bbm7", "Mi-13") in strokes, like a neon
    sign: no font needed, the same picture on every machine. Only the characters
    found in such names exist; others leave a gap.

    `size` is the height of the capitals, in pixels.
*/
void write (Canvas&, std::string_view utf8, Point centre, float size, Colour);

/** Width of the text, in pixels. */
float widthOf (std::string_view utf8, float size);

} // namespace mbox::video
