#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Meter.h"
#include "mbox/theory/NoteNaming.h"

#include "mbox/theory/Spelling.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mbox::theory
{

/**
    A chord symbol read from text: "Ebm7", "GbM7", "Bb7sus4", "C7(b9,#11)/E",
    "F#m7b5", "Dø7", "A13", "C6/9", "Gmaj9#11", "E7alt", "Do7/Mi"...

    The chord is kept as 12-TET intervals above the root (the way the symbol
    spells it) and realised in any N-TET with stepsIn(): an N-TET piece gets
    the closest steps, like the built-in chord qualities.
*/
struct ChordSymbol
{
    PitchClass root;                // 12-TET
    std::optional<PitchClass> bass; // slash bass ("/E"), 12-TET; nullopt = the root
    std::vector<int> intervals;     // semitones above the root, ascending, from 0 (a 9th is 14, a 13th 21)
    const ChordQuality* quality = nullptr; // the built-in quality closest to the triad / seventh core (never null)
    std::string text;               // the symbol, cleaned up: unicode accidentals and signs in ASCII ("Eb°7" -> "Ebdim7")
    std::optional<SpelledPitchClass> writtenRoot, writtenBass {}; // the names in the text; nullopt when it was not typed (transposed...)

    /** The chord tones' steps above the root in an N-division octave (closest steps). */
    std::vector<int> stepsIn (int divisions) const;

    /** The root in an N-division octave: as written when the text tells (C# and Db are two notes of 31-TET), else the closest step. */
    PitchClass rootIn (int divisions) const;

    /** The core chord (root + closest built-in quality) in an N-division octave. */
    Chord chordIn (int divisions) const;

    /** The bass (or the root) in an N-division octave. */
    PitchClass bassIn (int divisions) const;
};

/**
    The built-in quality closest to the triad / seventh core of a chord given in
    semitones above its root (any octave): { 0, 4, 7, 10, 14 } -> dominant7.
*/
const ChordQuality& coreQuality (const std::vector<int>& intervals);

/**
    Reads one chord symbol. Root names are English (C, F#, Bb) or solfege
    (Do, Re/Ré, Mi, Fa, Sol, La, Si), with b/# or ♭/♯; "Do" is read as solfege
    unless `naming` is English, where it is D diminished ("Do7" = "D°7").

    Qualities: m / min / -  ·  dim / ° / o  ·  aug / +  ·  ø (m7b5)  ·
    M / maj / Ma / Δ / ^ (major seventh)  ·  sus / sus2 / sus4  ·  5 (power) ·
    6, 7, 9, 11, 13, 6/9 (or 69)  ·  add2, add4, add9, add11, add13  ·
    alterations b5 #5 b9 #9 #11 b13 (+11...), bare or in parentheses, separated by commas  ·
    alt (7 b9 #9 b13)  ·  no3, no5 (omit3...)  ·  slash bass /E.

    Returns nullopt with a short French reason in `error` when the text is not a chord symbol.
*/
std::optional<ChordSymbol> parseChordSymbol (std::string_view text, std::string* error = nullptr,
                                             NoteNaming naming = noteNaming());

/** One chord of a progression read from text. */
struct ProgressionEntry
{
    ChordSymbol symbol;
    int ticks = 0; // duration in ticks (kTicksPerQuarter per quarter note); 0 = one bar
};

/** A token that is not a chord symbol. */
struct ProgressionError
{
    std::string token;
    std::string reason;
};

struct ParsedProgression
{
    std::vector<ProgressionEntry> chords;
    std::vector<ProgressionError> errors;
};

/** Ticks of each of `shares` parts of a bar: whole beats of `meter` when they can, else its units or eighths, else equal parts. */
std::vector<int> barShares (const TimeSignature& meter, int shares);

/**
    Reads a chord progression: chord symbols separated by spaces, commas,
    semicolons or new lines ("Ebm7 Em7 GbM7 Bb7sus4").

    Without bar lines every chord lasts one bar (ticks 0). With bar lines
    ("| Dm7 G7 | Cmaj7 |") the chords of a bar share it: whole beats of
    `meter` when they can (3 chords in 4/4: 2 + 1 + 1 beats), else equal
    eighths, else equal parts. "%" repeats the previous bar; "/" or "."
    after a chord holds it one more share of the bar ("| C / G7 . |": C for
    2 beats then G7 for 2). Unknown tokens are skipped and listed in errors.
*/
ParsedProgression parseChordProgression (std::string_view text, const TimeSignature& meter = {},
                                         NoteNaming naming = noteNaming());

/**
    Keyboard voicings of the chord over its bass (bassNote, a note number of
    an N-division tuning): the upper voices in close position, every rotation,
    the lowest upper note from upperLow to an octave above. Sorted low to high.
*/
std::vector<std::vector<int>> chordSymbolVoicings (const ChordSymbol& symbol, int divisions, int bassNote, int upperLow);

} // namespace mbox::theory
