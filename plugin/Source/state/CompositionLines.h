#pragma once

#include "AppState.h"

#include <mbox/theory/MotifVariations.h>

#include <vector>

namespace mbox
{

/** A note of the bass or of the melody as the composition shows it (written by hand or generated). */
struct ShownLineNote
{
    WrittenNote note;
    bool chordTone = true;
};

struct ShownLines
{
    std::vector<ShownLineNote> bass, melody;
};

/**
    The bass line and the melody (counter-melody) of the composition, as they
    sound: the notes written by hand of a line set to "written", otherwise the
    line generated over the chords (theory::writeLine) with its settings. The
    bass is written first, the melody against it. Empty for a line that is off.
*/
ShownLines computeShownLines (const AppState&);

/** Notes of one line, joined over their ties, in absolute ticks from the start of the progression. */
theory::Motif lineAsMotif (const std::vector<WrittenNote>& line, const std::vector<int>& chordStarts);

/**
    The other way: notes in absolute ticks placed in the chords sounding under
    them (a note held over a chord change becomes two notes joined by a tie).
    Notes after the end of the progression are dropped, and counted in `dropped`.
*/
std::vector<WrittenNote> motifAsLine (const theory::Motif& notes, const std::vector<int>& chordStarts, int* dropped = nullptr);

/**
    Writes a line by hand, as the composition does: the notes replace the
    written line and the line is switched to "written" (a generated line
    becomes a written one).
*/
void commitWrittenLine (AppState&, WrittenVoice, std::vector<WrittenNote> notes);

} // namespace mbox
