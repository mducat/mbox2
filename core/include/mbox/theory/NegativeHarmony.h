#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Harmony.h"
#include "mbox/theory/PitchClass.h"

#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Negative harmony (Ernst Levy, Steve Coleman, Jacob Collier): every note is
    reflected around the axis halfway between the tonic and the fifth of a
    key, so that they swap places. In C: C <-> G, D <-> F, E <-> Eb, A <-> Bb,
    B <-> Ab, F# <-> Db. Major chords become minor ones and the other way
    round, a chord keeps its distance to the tonic (its "gravity") but pulls
    from the other side: G7 -> C turns into Fm6 -> Cm.

    Notes are reflected exactly in any N-TET: step p becomes
    2 * tonic + fifth - p, with the fifth of the tuning. Reflecting twice
    gives the original notes back. Plain chords become the tuning's own
    chord of the new quality (as if it had been typed), chords with added
    notes are reflected note by note.
*/

/** Reflection of a pitch class around the tonic - fifth axis of `tonic` (read in the division count of `pc`). */
PitchClass negativePitchClass (PitchClass pc, PitchClass tonic) noexcept;

/** A reflected chord. */
struct NegativeChord
{
    Chord chord;             // root (in the division count of the original) + closest built-in quality
    std::vector<int> steps;  // every note of the chord above the root, ascending from 0
    std::string symbol;      // "Fm6", "Bb9"
    std::string numeral;     // in the key of the axis: "iv(6)", "bVII7"
};

/**
    Reflects a chord around the axis of `key`. `notes` is its voicing (note
    numbers in the chord's division count): the notes that `chord`'s quality
    does not have (9ths, 13ths, a pedal...) are reflected too. An empty or
    incomplete voicing stands for the plain chord.

    The new root is the one that names the chord best: the reflected fifth of
    a triad (C -> Cm), a sixth chord for a dominant seventh (G7 -> Fm6, the
    minor plagal cadence), a seventh chord for the other sevenths (Dm7 -> Gm7,
    Cmaj7 -> Abmaj7, Bm7b5 -> Bb7).

    `tonic` is the tonic in the chord's division count, for tunings where
    key.tonic (12-TET) is not precise enough; the other overload converts it.
*/
NegativeChord negativeChord (const Chord& chord, const std::vector<int>& notes, const Key& key, PitchClass tonic);
NegativeChord negativeChord (const Chord& chord, const std::vector<int>& notes, const Key& key);

/** Voices a reflected chord, root in the bass, close to the previous chord (voiceAfter). */
std::vector<int> voiceNegativeChord (const NegativeChord& chord, const std::vector<int>& previousNotes);

/**
    Reflection of a note (note number of an N-division tuning) that keeps a
    line in its register: among the octaves of the axis, the one closest to
    `centre` (e.g. the middle of the line's range) is the mirror, so rising
    intervals fall and the other way round.
*/
int negativeNote (int note, PitchClass tonic, double centre) noexcept;

/** The pairs of notes that swap in 12-TET, from the tonic up: "C ↔ G", "Db ↔ F#", "D ↔ F"... (six pairs, UTF-8). */
std::vector<std::string> negativePairs (const Key& key);

} // namespace mbox::theory
