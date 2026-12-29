#pragma once

#include "mbox/theory/PieceLibrary.h"

#include <string>

namespace mbox::theory
{

/**
    Generator of small complete pieces "in the style of": chords, melody, bass,
    rhythm and tempo, as a LibraryPiece, so it is played and opened like the
    written ones.

      - Chords: the grids of StyleProgression for the bossa nova, the swing, the
        blues and the pop; short loops for the funk, the son and the house,
        which live on them, in the form AABA.
      - Bass: the walking bass of LineWriter for the swing and the blues, else
        a figure of the style repeated over the chords.
      - Melody: rhythmic cells of the style, repeated from phrase to phrase with
        a breath at the end of each one, and the cheapest path through the
        notes of the key and of the chords (chord tones on the strong beats and
        the long notes, steps preferred, repeated bars echoing their model).

    Everything is deterministic: a variant always gives the same piece.
*/
enum class PieceStyle
{
    Bossa,
    Funk,
    Pop,
    Blues,
    Swing,
    Son,
    House
};

inline constexpr PieceStyle kPieceStyles[] { PieceStyle::Bossa, PieceStyle::Funk, PieceStyle::Pop, PieceStyle::Blues,
                                             PieceStyle::Swing, PieceStyle::Son, PieceStyle::House };

/** In the current language: "Bossa nova", "Funk"... */
const char* pieceStyleName (PieceStyle style) noexcept;

/** The title is the name of the style, in the current language. */
LibraryPiece generateStylePiece (PieceStyle style, unsigned variant);

} // namespace mbox::theory
