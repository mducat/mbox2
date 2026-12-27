#pragma once

#include "mbox/theory/Chord.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Optional chord tones ("notes optionnelles") of a voiced chord.

    Not every note of a chord is needed for the ear to recognise it. The third
    (major or minor) and the seventh define the chord and are kept; others can
    be left out to lighten a voicing or make room for a melody:
      - the perfect fifth first: it is already the 3rd harmonic of the root,
        so it adds no colour (an altered fifth, b5 or #5, is kept: it makes
        the dim / m7b5 / aug colour);
      - the root in a chord of four notes or more: the bass (or the bass
        player) plays it, the "rootless voicing" of jazz;
      - with a seventh, the 9th in an 11th or 13th chord, and the perfect 11th in a 13th chord
        (on a major third it clashes a half-step above it).
    Leaving a tone out does not change the chord's name, except for a triad
    without its fifth, which is ambiguous and is written "(no5)".

    Everything works in any N-TET: a tone is a step above the root, in the
    chord's division count, and its role is read from the closest 12-TET
    interval.
*/
enum class ToneRole
{
    Root,
    Third,
    Suspension,   // the 2nd or 4th of a sus chord, in place of the third
    Fifth,        // perfect fifth
    AlteredFifth, // b5 / #5 of dim, m7b5, aug chords
    Sixth,        // the 6th of a 6 chord
    Seventh,
    Ninth,        // 9, b9, #9
    Eleventh,     // 11, #11
    Thirteenth,   // 13, b13
    Added         // any other note
};

struct ChordTone
{
    int step = 0;        // interval above the root, in steps of the chord's divisions, in [0, N)
    ToneRole role = ToneRole::Added;
    std::string degree;  // "1", "b3", "5", "b7", "9", "#11", "13"...
    std::string name;    // French: "fondamentale", "tierce mineure", "quinte juste", "onzième"...
    bool present = false;  // heard in the voicing
    bool optional = false; // can be left out without losing the chord
    std::string reason;    // French, one or two sentences: why it can (or cannot) be left out
};

/**
    The tones of `chord` as voiced by `notes` (note numbers of the chord's
    tuning), root first then by step: every tone of the chord's quality
    (present or not), every other note of the voicing (9ths, 11ths, 13ths,
    added notes), and the `omitted` steps (tones the user left out, steps
    above the root) so that they can be put back.
*/
std::vector<ChordTone> chordTones (const Chord& chord, const std::vector<int>& notes, const std::vector<int>& omitted = {});

/**
    The voicing without the tone `step` (every octave of it), or nothing when
    the tone is not in the voicing or fewer than two notes would remain.
*/
std::optional<std::vector<int>> withoutChordTone (const Chord& chord, const std::vector<int>& notes, int step);

/**
    The voicing with the tone `step` put back (one note, ascending result),
    or nothing when it is already there or would leave the piano range.
    The root goes under the lowest note (it is the bass that carries it);
    any other tone goes inside the voicing, above its bass (the inversion is
    kept), as close as possible to the middle of the chord.
*/
std::optional<std::vector<int>> withChordTone (const Chord& chord, const std::vector<int>& notes, int step);

/** A chord of a progression, as far as its tones are concerned. */
struct EditableChord
{
    Chord chord;
    std::vector<int> notes;   // ascending, note numbers of the chord's tuning
    std::vector<int> omitted; // implied tones left out, steps above the root
    std::string symbol;       // without its slash bass

    friend bool operator== (const EditableChord&, const EditableChord&) = default;
};

/**
    The chord with the interval `step` (any step above the root, in any N-TET)
    added to its voicing, or nothing when it is already heard or does not fit.

    A tone that the chord implies (left out before) comes back and the name
    stays. Any other interval changes the chord: the name is rewritten on the
    same root (C + b7 = C7, + 9 = C9, + 6 = C6), and the quality follows its
    triad / seventh core.
*/
std::optional<EditableChord> chordWithInterval (const EditableChord& chord, int step);

/**
    The chord without the interval `step`, or nothing when it is not heard, when
    fewer than two different notes would remain, or for the root of a triad.

    An optional tone is left out: it goes to `omitted` and the name stays (a
    triad without its fifth is written "(no5)"). Any other one leaves the chord,
    which changes its name: C9 without its 9th is C7.
*/
std::optional<EditableChord> chordWithoutInterval (const EditableChord& chord, int step);

/**
    keyboardVoicings() with the intervals heard in `notes` on top of the
    chord's own tones (9ths, 13ths, added notes) in each voicing. The bass is
    the lowest note of `notes`.
*/
std::vector<std::vector<int>> voicingsWithTensions (const Chord& chord, const std::vector<int>& notes);

} // namespace mbox::theory
