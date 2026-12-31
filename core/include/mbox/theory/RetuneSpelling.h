#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/NoteNaming.h"
#include "mbox/theory/Spelling.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    How the notes of a 12-TET piece are written, to move it to a tuning where C#
    and Db are two notes (19, 31-TET). The notes of a chord are written as its
    symbol says (the third of B is D#), the others from the key, or as a
    neighbour of the note that follows: C# goes to D, Db to C.
*/
class RetuneSpelling
{
public:
    explicit RetuneSpelling (const SpelledKey& k) : key (k) {}

    /** The chord under the notes to come (12-TET); its symbol, in `naming`, may be empty. */
    void setChord (const Chord& chord, const std::string& symbol, NoteNaming naming);

    /** Out of any chord: the key alone. */
    void clearChord() { tones.clear(); }

    SpelledPitchClass root() const noexcept { return chordRoot; }

    /** Name of a MIDI note; `next` is the MIDI note it goes to in its line. */
    SpelledPitchClass spell (int note, std::optional<int> next = std::nullopt) const;

    /** Steps from the closest step of an N-TET to the written note. */
    static int shiftIn (int note, SpelledPitchClass written, int divisions);

private:
    std::optional<SpelledPitchClass> settled (int note) const;

    SpelledKey key;
    SpelledPitchClass chordRoot;
    std::vector<SpelledPitchClass> tones;
};

} // namespace mbox::theory
