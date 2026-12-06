#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Scale.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Mode / scale analysis for the scale explorer: what each degree is, which
    notes make a mode recognisable, the other modes of the same scale and the
    chords built on each degree. Everything works in the scale's division count
    (12, 19, 31-TET...).
*/
namespace modes
{
    /** One degree of a scale. */
    struct Degree
    {
        int steps = 0;          // above the tonic, in steps of the scale's divisions
        double cents = 0.0;     // equal-tempered size
        std::string label;      // "1", "b3", "#4", "½b3" (neutral third), "b3+16¢"...
    };

    /**
        Interval label of `steps` of an N-division octave, as the degree
        `degreeIndex` of a heptatonic scale (relative to the major scale:
        "b3", "#4"), or, with degreeIndex < 0, by the nearest chromatic
        interval ("b6", "#4"). Quarter tones read as half accidentals ("½b3"
        = neutral third); what is left over shows in cents ("b3-29¢").
    */
    std::string intervalLabel (int steps, int divisions, int degreeIndex = -1);

    /**
        Name of a pitch class spelled on the chain of fifths of its tuning:
        letters are the naturals (E = step 6 of 19-TET), # / b move by the
        tuning's chromatic semitone (1 step in 19-TET, 2 in 31-TET) and
        "½#" / "½b" by half of it (the 31-TET diesis, the 24-TET quarter tone).
        The spelling with the fewest accidentals wins (ties: sharps). Falls back
        to PitchClass::name() where this does not apply (e.g. 22-TET).
    */
    std::string noteName (PitchClass pc);

    /**
        Note names of a scale. A 7-note scale gets one letter per degree
        (D Dorian: D E F G A B C; Db and C# stay distinct in 19-TET), the
        tonic letter chosen for the fewest accidentals; other scales get
        noteName() of each note.
    */
    std::vector<std::string> noteNames (const Scale&);

    /** Degrees of a scale, labelled as above (by degree number when it has 7 notes). */
    std::vector<Degree> degrees (const Scale&);

    /** Steps between consecutive degrees, the last one closing the octave: major = 2 2 1 2 2 2 1. */
    std::vector<int> stepPattern (const Scale&);

    /**
        Degrees (0-based) that set a heptatonic mode apart from the closest
        of the major / natural minor scales on the same tonic: 5 for Dorian
        (major 6th), 3 for Lydian (#4)... Empty for other sizes or for the
        reference scales themselves.
    */
    std::vector<int> characteristicDegrees (const Scale&);

    /** Brightness of an interval set: mean size of its degrees in cents (Lydian > Ionian > ... > Locrian). */
    double brightness (const std::vector<int>& steps, int divisions);

    /** One rotation of a scale, taken on the same tonic. */
    struct Rotation
    {
        int rotation = 0;              // the original degree that becomes the tonic
        std::vector<int> steps;        // intervals from the (new) tonic
        const ScaleType* type = nullptr; // scales::modeOf(): a built-in type, or a generated mode
        double brightness = 0.0;
    };

    /**
        The distinct modes of a type realised in N divisions (rotation 0 first,
        then in degree order). Symmetric scales give fewer modes than notes.
    */
    std::vector<Rotation> modesOf (const ScaleType&, int divisions);

    /** A chord stacked in thirds (every other note) on a degree of the scale. */
    struct DegreeChord
    {
        int degree = 0;                     // 0-based
        std::vector<PitchClass> notes;      // root first, then each stacked third
        std::optional<Chord> chord;         // when the notes form a known quality
        std::string symbol;                 // "Dm7", or a describeChord() name ("C(M3-14)")
        std::string numeral;                // "ii7", "IV", "vii°", "III+"
    };

    /** Triads (size 3) or seventh chords (size 4) on every degree of a heptatonic scale; empty otherwise. */
    std::vector<DegreeChord> chordsOnDegrees (const Scale&, int size = 3);
} // namespace modes

} // namespace mbox::theory
