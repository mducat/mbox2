#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Scale.h"

#include <utility>
#include <vector>

namespace mbox::theory
{

/** Which line to write over a progression. */
enum class LineRole
{
    bass,          // a bass line under the chords (left hand, bass guitar)
    counterMelody  // a counter-melody above the chords
};

/** Rhythm of the generated line: how many notes per chord. */
enum class LineRhythm
{
    perChord,  // one note per chord, for the chord's whole duration
    halves,    // a half note every 2 beats
    quarters   // a quarter note every beat (walking bass, running counterpoint)
};

/** One chord of the progression, as the line writer sees it. */
struct LineChord
{
    Chord chord;
    std::vector<int> notes; // voicing, ascending note numbers of the tuning (may be empty)
    int beats = 4;
};

/** One note of a generated line. */
struct LineNote
{
    int note = 0;          // note number of the tuning (octave * N + step; MIDI in 12-TET)
    int chordIndex = 0;    // chord it sounds over
    int beat = 0;          // start, in beats from the start of that chord
    int beats = 1;         // duration in beats
    bool chordTone = true; // false: passing / neighbour / chromatic approach note

    friend bool operator== (const LineNote&, const LineNote&) = default;
};

struct LineSettings
{
    LineRole role = LineRole::bass;
    LineRhythm rhythm = LineRhythm::perChord;

    /** 0 = the best line; another value gives another good line (same value, same line). */
    int variant = 0;

    /** Range as note numbers (inclusive); both 0 = defaultLineRange(). */
    int low = 0, high = 0;
};

/** Default range of a role, as note numbers of an N-division tuning: C2-G3 for the bass, F4-D6 for the counter-melody. */
std::pair<int, int> defaultLineRange (LineRole role, int divisions);

/**
    Writes a bass line or a counter-melody over a chord progression, following
    the usual voice leading rules of tonal counterpoint. All notes are note
    numbers of `key.divisions()` steps per octave, so this works in any N-TET.

    The line is the cheapest path through the candidate notes of every slot
    (dynamic programming over note pairs, so three-note rules are exact):
      - on the first beat of each chord: a chord tone. The bass prefers the
        bass of the chord's voicing (it keeps the inversion), then the root;
        the counter-melody prefers the third and the seventh;
      - on the other beats: chord tones, or non-chord tones of the key that are
        approached and left by step (passing and neighbour notes), or a
        chromatic approach (quarters only) a semitone from the next
        chord's tone;
      - steps preferred over leaps, no augmented or seventh leaps, nothing
        beyond the octave, a large leap is followed by a step back;
      - no parallel fifths or octaves (nor unisons) with the outer voices of
        the voicings and with `against`, fewer hidden fifths / octaves,
        contrary motion preferred against the bass;
      - the seventh of a chord falls by step, the leading tone rises to the
        tonic; the bass ends on the root, the counter-melody on the root or
        the third;
      - the bass stays under the voicing, the counter-melody above it.

    `against` is another generated line to write against (e.g. the bass line
    when writing the counter-melody): it is the new lowest voice.
*/
std::vector<LineNote> writeLine (const std::vector<LineChord>& chords, const Scale& key,
                                 const LineSettings& settings, const std::vector<LineNote>& against = {});

} // namespace mbox::theory
