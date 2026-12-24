#pragma once

#include "mbox/theory/ChordScale.h"
#include "mbox/theory/Spelling.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Upper structures and polychords: a triad stacked over a chord.

    An upper structure is a plain triad whose notes are chord tones or
    available tensions of the chord under it, with at least one tension: the
    ear hears one rich chord, whose function does not change. E major over G7
    is 13, b9 and 3: G13(b9). The left hand keeps the shell (bass, third,
    seventh), the right hand plays the triad in close position. The perfect
    fifth is left out: it adds no colour, and clashes with a b13.

    A polychord stacks any major or minor triad over the complete chord: two
    chords heard at once (F#|C, the Petrushka chord). It is written upper
    chord first, "F#|C".

    The theory is read in semitones and realised in any N-TET: each triad is
    placed so that the notes it shares with the chord are the very same steps
    (over G7 in 31-TET the E triad takes the chord's own B).
*/

enum class StackKind
{
    UpperStructure,
    Polychord
};

/** A note of the upper triad, heard from the root of the chord below. */
struct StackedTone
{
    PitchClass pitch;        // in the chord's divisions
    int semitones = 0;       // above the chord root, nearest semitone, 0..11
    std::string label;       // "13", "b9", "3"
    std::string name;        // "E", "Ab", spelled as in the triad
    bool chordTone = false;  // already in the chord below
    bool outsideKey = false; // neither in the chord nor in the scale of the context
};

struct StackedChord
{
    StackKind kind = StackKind::UpperStructure;
    Chord lower;                     // the chord below (C becomes Cmaj7 under an upper structure: see upperStructures)
    Chord upper;                     // the triad above
    std::string upperName;           // "E", "Ebm", "Bb+"
    std::string lowerName;           // "G7", with its slash bass if any: "G7/B"
    std::string symbol;              // "G13(b9)" for an upper structure, "E|G7" for a polychord
    std::vector<StackedTone> tones;  // of the triad: root, third, fifth
    std::string scaleName;           // first chord-scale holding everything ("sol altéré"), may be empty
    std::string summary;             // French, a few words: "couleur lydienne, claire et ouverte", "accord de Pétrouchka" (may be empty)
    std::string reason;              // French: what it brings, where it comes from
    double score = 0.0;              // 0..1, how well it suits the place; the list is sorted by it
    double tension = 0.0;            // 0..1, from soft to harsh
    bool melodyClash = false;        // an added note rubs a half step against the written melody

    /** Three voicings, one per inversion of the triad, from the lowest top note to the highest. */
    std::vector<std::vector<int>> voicings;
    std::vector<int> omitted;        // steps above the root left out of the chord below (its perfect fifth)

    /** Labels of the triad: "13, b9, 3". */
    std::string toneLabels() const;
};

/**
    The upper structures of a chord, best first. The context (from
    progressionChordScales) decides the order: notes of the local or target
    key first, altered tensions welcome on a dominant that resolves, triads
    that rub against the melody last.

    A plain triad is given its seventh, that the structure implies: V becomes
    a dominant seventh, other major triads maj7, minor triads m7. Suspended,
    augmented and diminished chords have their own tensions; a power chord has
    no structure (empty result).

    `bassNote` is the note to keep at the bottom (a note number of the chord's
    tuning), when it belongs to the chord; without it the root is placed
    around C3.
*/
std::vector<StackedChord> upperStructures (const Chord& chord, const ChordScaleContext& context,
                                           std::optional<int> bassNote = std::nullopt);

/** Every major and minor triad that adds a note to the chord, from the softest to the harshest. */
std::vector<StackedChord> polychords (const Chord& chord, const ChordScaleContext& context,
                                      std::optional<int> bassNote = std::nullopt);

/** Index of the voicing whose top note moves the least from `previous` (0 without a previous chord). */
int smoothestVoicing (const StackedChord& stacked, const std::vector<int>& previous);

/**
    The triad on top of a voicing: its three highest notes, when they are a
    major, minor or augmented triad with a note foreign to `chord`, and the
    chord's own notes (its third at least) stand below.
*/
std::optional<Chord> upperTriadOf (const Chord& chord, const std::vector<int>& notes);

/** The notes of a stacked triad (12-TET), spelled as a triad with the fewest accidentals: E G# B over G7, not E Ab B. */
std::vector<SpelledPitchClass> spellUpperTriad (const Chord& triad, const SpelledPitchClass& lowerRoot);

} // namespace mbox::theory
