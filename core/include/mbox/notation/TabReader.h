#pragma once

#include "mbox/instrument/Fretboard.h"
#include "mbox/theory/Meter.h"

#include <string>
#include <string_view>
#include <vector>

namespace mbox::notation
{

/** One chord of a tablature. */
struct TabChord
{
    std::vector<int> frets; // a fret per string from the lowest, -1 = not played
    std::string name;       // chord symbol written with it, may be empty
    int ticks = 0;          // duration (theory::kTicksPerQuarter per quarter note); 0 = one bar

    friend bool operator== (const TabChord&, const TabChord&) = default;
};

/** A part of the text that could not be read; `reason` is in French. */
struct TabError
{
    std::string token;
    std::string reason;
};

struct ParsedTab
{
    std::vector<TabChord> chords;
    std::vector<TabError> errors;
    int loneNotes = 0; // notes left out because nothing sounds with them (a melody between two chords)

    /** The preset whose strings are the ones named at the start of the lines, when it is not the one asked for. */
    const instrument::TuningPreset* writtenFor = nullptr;
};

/**
    Reads the chords of a tablature typed or pasted as text, in one of two
    forms.

    Systems, a line per string from the highest, as found on the web:

        C       G/B
        e|--0-------3---|
        B|--1-------3---|
        G|--0-------0---|
        D|--2-------0---|
        A|--3-------2---|
        E|--------------|

    The numbers in the same column are played together. In a bar, notes picked
    one after the other make one chord as long as they can ring together
    (arpeggios), and a chord struck again is held. The place of a chord in its
    bar gives its duration, on the beats of `meter` when it can. Chord symbols
    on the line above are kept as names; everything else (titles, lyrics) is
    skipped. The lines may also go from the lowest string, when their names say so.

    Shapes, from the lowest string, x for a muted one: "x02210 320003", with
    dashes when a fret has two digits ("x-10-12-12-11-10") or a space between
    the strings ("x 0 2 2 1 0"). A name may come first ("Am x02210",
    "Am:x02210"). Bar lines, "/" or "." to hold a chord and "%" to repeat a
    bar work as in theory::parseChordProgression; without bar lines every
    shape lasts one bar.

    `maxFret`: highest fret of the neck (more in a finer temperament).
*/
ParsedTab parseTab (std::string_view text, const instrument::TuningPreset& tuning,
                    const theory::TimeSignature& meter = {}, int maxFret = 24);

/**
    Writes chords as systems that parseTab reads back, `columns` wide at most
    when a bar allows it. Chords without a note are skipped; names are written
    above when there are any.
*/
std::string writeTab (const std::vector<TabChord>& chords, const instrument::TuningPreset& tuning,
                      const theory::TimeSignature& meter = {}, int columns = 84);

/** The names of the strings from the lowest; the highest in lower case when both have the same name (E ... e). */
std::vector<std::string> tabStringNames (const instrument::TuningPreset& tuning);

} // namespace mbox::notation
