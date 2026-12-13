#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Meter.h"
#include "mbox/theory/MotifVariations.h"
#include "mbox/theory/Scale.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    A reusable block of notes ("bloc", "pattern"): a few notes taken from the
    melody or the bass, or written on their own, that can be pasted again
    anywhere on either line.

    The notes start at tick 0 (kTicksPerQuarter per quarter note) and are note
    numbers of the tuning the pattern was made in (MIDI in 12-TET,
    `octave * N + step` in N-TET). `length` is the room the pattern takes on
    the line: pasted twice in a row, the copies go end to end. `chordRoot`
    remembers the root of the chord the notes were heard over, so that the
    pattern can be pasted over another chord with the same role ("suit
    l'accord": an arpeggio of C pasted over F becomes an arpeggio of F).
*/
struct MelodyPattern
{
    std::string name;                     // UTF-8, "Bloc 1"
    Motif notes;                          // sorted by start, the first one at 0, never overlapping
    int length = kTicksPerQuarter;        // ticks, at least the span of the notes
    std::optional<PitchClass> chordRoot;  // root of the chord under the first note when it was taken
    bool bass = false;                    // taken from the bass (shown in another colour)

    int span() const noexcept { return motif::span (notes); }

    friend bool operator== (const MelodyPattern&, const MelodyPattern&) = default;
};

/**
    Makes a pattern from notes taken anywhere (absolute ticks): they are
    sorted, made monophonic (a note is cut where the next one starts) and
    moved so that the first note starts at 0; the length is their span
    rounded up to whole beats of `beatTicks`.
*/
MelodyPattern makePattern (Motif notes, std::string name, std::optional<PitchClass> chordRoot = std::nullopt,
                           int beatTicks = kTicksPerQuarter, bool bass = false);

/** How the notes of a pattern are moved when it is pasted. */
enum class PatternTransposition
{
    exact,       // the same pitches as in the pattern
    real,        // every interval kept exactly (in steps of the tuning), the first note on the anchor
    diatonic,    // moved by degrees of the key, the first note on the scale note at or below the anchor
    followChord  // moved by degrees from the pattern's chord root to the root of the chord it is pasted on, octave nearest the anchor
};

/** A chord of the line the pattern is pasted on, in absolute ticks. */
struct PatternChord
{
    int start = 0;
    int end = 0;
    Chord chord;
};

struct PatternPlacement
{
    int start = 0;               // ticks where the pattern begins
    int anchorNote = 60;         // where the first note should land (ignored by `exact`)
    PatternTransposition transposition = PatternTransposition::diatonic;
    bool fitToChords = false;    // notes starting on a beat that are not chord tones move to the nearest chord tone
    int beatTicks = kTicksPerQuarter;
};

/**
    The notes of `pattern` placed on a line: absolute ticks from
    `placement.start`, transposed as asked in `key` (whose tuning is the
    pattern's). `chords` are the chords of the line (for followChord and
    fitToChords); a pattern without chord root, or pasted where there is no
    chord, or whose roots are outside the key, falls back to a real
    transposition between the roots, then to `diatonic`.
*/
Motif placePattern (const MelodyPattern& pattern, const PatternPlacement& placement, const Scale& key,
                    const std::vector<PatternChord>& chords);

/** The interval the pattern is moved by when placed (steps of the tuning, first note to first note). */
int placedTransposition (const MelodyPattern& pattern, const PatternPlacement& placement, const Scale& key,
                         const std::vector<PatternChord>& chords);

/**
    Writes `placed` into a monophonic line (absolute ticks): the notes of the
    line that start in the region of the placed notes (from their first start
    to `regionEnd`, or to their last end when `regionEnd` is smaller) are
    removed, a note sounding into the region is cut where it begins. The
    result is sorted by start.
*/
Motif pasteIntoLine (Motif line, const Motif& placed, int regionEnd = 0);

/** "Bloc 1", "Bloc 2"...: the first name of that form not taken. */
std::string nextPatternName (const std::vector<MelodyPattern>& patterns);

/**
    A short description in French (UTF-8): "4 notes · 2 temps · ambitus quinte"
    in a heptatonic key; the ambitus is counted in degrees of `key`.
*/
std::string describePattern (const MelodyPattern& pattern, const Scale& key, int beatTicks = kTicksPerQuarter);

} // namespace mbox::theory
