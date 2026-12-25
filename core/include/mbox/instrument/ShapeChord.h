#pragma once

#include "mbox/instrument/Fretboard.h"
#include "mbox/theory/ChordSymbol.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::instrument
{

/** The chord heard when a shape is played. */
struct ShapeChord
{
    theory::Chord chord;      // root and closest built-in quality
    std::string symbol;       // "Am7", "C/E", "C7(no5)"..., in the current note naming
    std::vector<int> notes;   // sounding pitches (steps of the board's temperament), ascending, without unisons
    std::vector<int> omitted; // tones of `chord` the shape does not play, in steps above the root
};

/**
    Reads the chord of a shape (a fret per string from the lowest, -1 = muted),
    in the temperament of the board. The lowest note is the bass: x32010 is C,
    032010 is C/E. When several names fit, the one rooted on the bass wins (C6
    over C, Am7 over A).

    `written`: the name given to the chord by the tablature. It is kept when
    it holds every note played ("C7" for a shape without its fifth), and
    ignored otherwise.

    Nothing when fewer than two different notes sound, or when the shape does
    not fit the board.
*/
std::optional<ShapeChord> chordOfShape (const Fretboard& board, const std::vector<int>& frets, bool preferFlats = false,
                                        const std::optional<theory::ChordSymbol>& written = std::nullopt);

} // namespace mbox::instrument
