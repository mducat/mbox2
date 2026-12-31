#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/PitchClass.h"
#include "mbox/theory/Scale.h"

#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Note spelling for staff notation: a pitch class is not enough to write a
    note, we also need its letter (C..B) and its alteration (G# vs Ab).

    Alterations are stored in 12-TET semitones (-2 = double flat .. +2 = double
    sharp). Microtonal systems (quarter tones, N-TET) will add a finer
    alteration on top of the letter; everything that places notes on a staff
    only depends on the letter and octave, so it stays valid.
*/

/** Diatonic letters, in staff order. */
enum class Letter : int { C = 0, D, E, F, G, A, B };

inline constexpr int kNumLetters = 7;

/** Pitch class of a natural letter (C = 0, D = 2, E = 4, F = 5, G = 7, A = 9, B = 11). */
constexpr int naturalPitchClass (Letter l) noexcept
{
    constexpr int table[] { 0, 2, 4, 5, 7, 9, 11 };
    return table[static_cast<int> (l)];
}

constexpr Letter letterAt (int index) noexcept
{
    const int r = index % kNumLetters;
    return static_cast<Letter> (r < 0 ? r + kNumLetters : r);
}

/** A spelled pitch class, e.g. F#, Bb, Cb, Ex (E double sharp). */
struct SpelledPitchClass
{
    Letter letter = Letter::C;
    int alter = 0; // semitones

    PitchClass pitchClass() const noexcept { return PitchClass (naturalPitchClass (letter) + alter); }

    /** Position on the line of fifths (C = 0, G = 1, F = -1, F# = 6, Bb = -2...). */
    int lineOfFifths() const noexcept;

    /** "C", "F#", "Bb", "Cbb", "Fx". */
    std::string name() const;

    /** The inverse of lineOfFifths. */
    static SpelledPitchClass fromLineOfFifths (int position) noexcept;

    /** Spells `pc` with the given letter (alteration taken in -6..+5). */
    static SpelledPitchClass withLetter (Letter letter, PitchClass pc) noexcept;

    friend bool operator== (const SpelledPitchClass&, const SpelledPitchClass&) noexcept = default;
};

/** A spelled note with an octave (scientific pitch: C4 = MIDI 60, octave follows the letter so Cb4 = MIDI 59). */
struct SpelledNote
{
    SpelledPitchClass pitch;
    int octave = 4;

    int midi() const noexcept { return (octave + 1) * 12 + naturalPitchClass (pitch.letter) + pitch.alter; }

    /** Diatonic step count from C0 (one per letter): what decides the vertical staff position. */
    int diatonicIndex() const noexcept { return octave * kNumLetters + static_cast<int> (pitch.letter); }

    /** The spelled note sounding as `midiNote`, with the given spelling of its pitch class. */
    static SpelledNote fromMidi (int midiNote, SpelledPitchClass spelling) noexcept;

    friend bool operator== (const SpelledNote&, const SpelledNote&) noexcept = default;
};

/**
    The note number in an octave of N steps (note 0 = C-1, as in MIDI) of a
    written note, on the chain of fifths of the tuning: C# and Db are two notes
    in 19- or 31-TET. In tunings without a usable chain, the closest step to the
    12-TET note.
*/
int noteIn (const SpelledNote& note, int divisions) noexcept;

/**
    The note number of a written note of the composition: MIDI in 12. Spelled
    notes (C# and Db) are told apart where the tuning's chain of fifths has the
    natural notes on their closest steps (19, 31...); elsewhere, the closest step.
*/
int spelledNoteIn (const SpelledNote& note, int divisions) noexcept;

/** The same without the octave. */
PitchClass spelledPitchIn (const SpelledPitchClass& pitch, int divisions) noexcept;

/** Chromatic semitone (C -> C#) of the chain of fifths of an N-TET, in steps: 0 or less when there is no usable chain. */
int chromaticStepsIn (int divisions) noexcept;

/** A key signature as a number of fifths: +n = n sharps, -n = n flats (range -7..7). */
class KeySignature
{
public:
    constexpr KeySignature() noexcept = default;
    constexpr explicit KeySignature (int numFifths) noexcept : fifthsCount (numFifths) {}

    constexpr int fifths() const noexcept { return fifthsCount; }

    /** Alteration the signature applies to a letter (+1, -1 or 0). */
    int alterationOf (Letter letter) const noexcept;

    /** Letters carrying an accidental, in the order they are written (F C G D A E B, or B E A D G C F). */
    std::vector<Letter> accidentalLetters() const;

    friend constexpr bool operator== (KeySignature, KeySignature) noexcept = default;

private:
    int fifthsCount = 0;
};

/**
    A tonal key: spelled tonic + mode. The mode is stored as the distance, in
    fifths, from the tonic to the signature: 0 = major (Ionian), -3 = minor
    (Aeolian), -2 = Dorian, -4 = Phrygian, +1 = Lydian, -1 = Mixolydian,
    -5 = Locrian.
*/
struct SpelledKey
{
    SpelledPitchClass tonic;
    int modeFifths = 0;

    bool isMinor() const noexcept { return modeFifths == -3; }

    /** Key with the simplest spelling of `tonic` (fewest accidentals, ties go to flats: Gb major, Eb minor). */
    static SpelledKey fromPitchClass (PitchClass tonic, bool minor);

    /** Same for any mode offset (see modeFifths). */
    static SpelledKey withMode (PitchClass tonic, int modeFifths);

    /**
        Key for a 12-TET scale: the diatonic modes get their own signature
        (D Dorian = no accidentals); other scales are read as major, or as minor
        when they have a minor third and no major third (harmonic minor, minor
        pentatonic, blues...).
    */
    static SpelledKey fromScale (const Scale& scale);

    KeySignature signature() const noexcept;

    /**
        Spells a chord root by its scale degree from the tonic, using the usual
        chromatic degrees (b2, b3, #4, b6, b7): so the Neapolitan in C is Db,
        bVI is Ab, the leading tone in D minor is C# and vii°7 of C minor is B.
    */
    SpelledPitchClass spellDegree (PitchClass pc) const noexcept;
};

/** Number of letters spanned by a chord interval (0 = unison, 2 = third, 4 = fifth, 6 = seventh...). */
int genericInterval (const ChordQuality& quality, int intervalIndex) noexcept;

/** Spells every chord tone (in quality interval order, root first) by stacking letters on the spelled root. */
std::vector<SpelledPitchClass> spellChord (const Chord& chord, const SpelledKey& key);

/** Same with an explicitly spelled root. */
std::vector<SpelledPitchClass> spellChord (const Chord& chord, SpelledPitchClass root);

} // namespace mbox::theory
