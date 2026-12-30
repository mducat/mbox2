#pragma once

#include "mbox/theory/Accompaniment.h"
#include "mbox/theory/Meter.h"

#include <vector>

namespace mbox::theory
{

/** Notes struck together, timed in ticks from the start of the piece. */
struct StruckChord
{
    int start = 0, length = kTicksPerQuarter;
    std::vector<int> notes; // MIDI notes, ascending
    ChordGesture gesture = ChordGesture::together;

    friend bool operator== (const StruckChord&, const StruckChord&) = default;
};

/** One symbol on a staff: notes on one stem. A sound longer than its symbol goes on in the next one (tied). */
struct StaffSymbol
{
    enum class Stem { free, up, down }; // free: away from the middle line

    int start = 0;                  // ticks
    NoteValue value;
    std::vector<int> notes;         // ascending
    ChordGesture gesture = ChordGesture::together;
    int voice = 0;                  // 0 or 1: two independent rhythms can share a staff
    Stem stem = Stem::free;         // up / down when both voices sound together
    int onset = 0;                  // when the sound was struck: `start`, or earlier for a tied symbol
    bool tied = false;              // to the next symbol of the voice
    int beam = -1;                  // symbols with the same number are beamed together
};

struct StaffRest
{
    int start = 0;
    NoteValue value;
};

struct StaffRhythm
{
    std::vector<StaffSymbol> symbols; // by voice, then by start
    std::vector<StaffRest> rests;     // where nothing sounds on the staff
};

/**
    Writes what is played on one staff, from 0 to `end`: chords of the same
    length share a stem, overlapping sounds go to a second voice (a third one
    shortens the sound held for the longest), values are cut at the bar lines
    and the short ones are beamed by beat.
*/
StaffRhythm writeStaffRhythm (std::vector<StruckChord> played, int end, const TimeSignature& meter);

/**
    Which notes of a chord (ascending) go to the lower staff of a grand staff:
    how many of them, from the lowest. Cuts near middle C, in a gap of the
    chord when there is one; a chord close to middle C stays on one staff.
*/
int notesOnLowerStaff (const std::vector<int>& notes);

} // namespace mbox::theory
