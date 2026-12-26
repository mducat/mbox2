#pragma once

#include "mbox/theory/PitchClass.h"

#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mbox::theory
{

/**
    A scale type, defined by its intervals from the tonic, in steps of a
    `divisions`-step octave (semitones for the built-in 12-TET types).
    A type can be used in any division count: intervals are mapped to the
    closest steps (stepsIn). A microtonal type (e.g. a 24-TET maqam) just sets
    divisions = 24.
*/
struct ScaleType
{
    std::string_view name;
    std::span<const int> intervals; // ascending, starts with 0
    int divisions = kDefaultDivisions;

    /** French display name ("Dorien"); empty = use name. `name` stays the stable id saved with projects. */
    std::string_view label {};

    /** Family id (see scales::families()), e.g. "major-modes", "edo19". */
    std::string_view family {};

    /** One or two sentences on the character / use of the scale (French, for the explorer). */
    std::string_view description {};

    /** The intervals realised in an N-division octave. */
    std::vector<int> stepsIn (int targetDivisions) const;

    /** label, or name when there is no label. */
    /** Name and description in the current language (see mbox/i18n/Translation.h). */
    std::string displayName() const;
    std::string displayDescription() const;

    int size() const noexcept { return static_cast<int> (intervals.size()); }
};

/** A group of scale types shown together (modes of one parent, scales of one tuning...). */
struct ScaleFamily
{
    std::string_view id;
    std::string_view label;  // French heading
    std::string_view description;
};

namespace scales
{
    extern const ScaleType major;          // Ionian
    extern const ScaleType naturalMinor;   // Aeolian
    extern const ScaleType harmonicMinor;
    extern const ScaleType melodicMinor;   // ascending
    extern const ScaleType dorian;
    extern const ScaleType phrygian;
    extern const ScaleType lydian;
    extern const ScaleType mixolydian;
    extern const ScaleType locrian;
    extern const ScaleType majorPentatonic;
    extern const ScaleType minorPentatonic;
    extern const ScaleType blues;
    extern const ScaleType chromatic;

    // Modes of the melodic minor
    extern const ScaleType dorianFlat2;
    extern const ScaleType lydianAugmented;
    extern const ScaleType lydianDominant;
    extern const ScaleType mixolydianFlat6;
    extern const ScaleType locrianNatural2;
    extern const ScaleType altered;

    // Modes of the harmonic minor
    extern const ScaleType locrianNatural6;
    extern const ScaleType ionianAugmented;
    extern const ScaleType dorianSharp4;
    extern const ScaleType phrygianDominant;
    extern const ScaleType lydianSharp2;
    extern const ScaleType superLocrian;

    // Other heptatonic scales
    extern const ScaleType harmonicMajor;
    extern const ScaleType doubleHarmonic;
    extern const ScaleType hungarianMinor;
    extern const ScaleType neapolitanMinor;
    extern const ScaleType neapolitanMajor;

    // Pentatonic / hexatonic
    extern const ScaleType majorBlues;
    extern const ScaleType suspendedPentatonic;
    extern const ScaleType hirajoshi;
    extern const ScaleType inSen;

    // Symmetric
    extern const ScaleType wholeTone;
    extern const ScaleType diminishedHalfWhole;
    extern const ScaleType diminishedWholeHalf;
    extern const ScaleType augmentedScale;

    // Maqamat (quarter tones, defined in 24-TET)
    extern const ScaleType rast;
    extern const ScaleType bayati;
    extern const ScaleType saba;
    extern const ScaleType sikah;

    // Native 19-TET scales
    extern const ScaleType meantone12in19;
    extern const ScaleType kleismic19;
    extern const ScaleType sensi19;
    extern const ScaleType negri19;
    extern const ScaleType semaphore19;
    extern const ScaleType magic19;
    extern const ScaleType godzilla19;

    // Native 31-TET scales
    extern const ScaleType mohajira31;
    extern const ScaleType orwell31;
    extern const ScaleType miracle31;
    extern const ScaleType harmonic31;
    extern const ScaleType subminor31;

    /** All built-in scale types, for UI lists (grouped by family, in families() order). */
    std::span<const ScaleType* const> all();

    /** Families in display order. */
    std::span<const ScaleFamily> families();

    /** Family of a type (nullptr if its family id is unknown). */
    const ScaleFamily* familyOf (const ScaleType&);

    /** Built-in type (or generated mode, see modeOf) by its stable name ("Dorian"), nullptr if none. */
    const ScaleType* findByName (std::string_view name);

    /**
        The mode of `type` that starts on its degree `rotation` (0-based), in
        the type's own divisions: a built-in type when one matches (modeOf
        (major, 1) = Dorian), else a mode generated once for the program
        ("Kleismic (19-TET) mode 3"), with a stable name and address.
    */
    const ScaleType& modeOf (const ScaleType& type, int rotation);

    /**
        The scale a type is a mode of: the first built-in type (in all() order)
        among its rotations, e.g. Major for Dorian, Major Pentatonic for Minor
        Pentatonic; the type itself when it is first.
    */
    const ScaleType& parentOf (const ScaleType& type);

    /**
        Whether a type makes sense in an N-division octave. 12-TET types are
        always offered (realised at the closest steps, as for chords). Other
        types (19-, 24-, 31-TET...) only when their degrees stay distinct and
        every interval lands within 18 cents of its own tuning.
    */
    bool usableIn (const ScaleType&, int divisions);

    /** Built-in types usable in N divisions, in all() order. */
    std::vector<const ScaleType*> availableIn (int divisions);

    /**
        Built-in type whose realisation in `divisions` is exactly `steps`
        (ascending, from 0), preferring `preferredFamily`; nullptr if none.
    */
    const ScaleType* findBySteps (const std::vector<int>& steps, int divisions, std::string_view preferredFamily = {});

    /** Intervals of `steps` (ascending, from 0) re-read from degree `by`: a mode of the same notes. */
    std::vector<int> rotated (const std::vector<int>& steps, int by, int divisions);
} // namespace scales

/**
    A concrete scale: a tonic plus a scale type (e.g. D Dorian).
    The scale lives in the tonic's division count: Scale (PitchClass (0, 19), scales::major)
    is C major in 19-TET.
*/
class Scale
{
public:
    Scale (PitchClass tonic, const ScaleType& type) noexcept : root (tonic), scaleType (&type) {}

    PitchClass tonic() const noexcept { return root; }
    const ScaleType& type() const noexcept { return *scaleType; }

    int divisions() const noexcept { return root.divisions(); }
    int numDegrees() const noexcept { return static_cast<int> (scaleType->intervals.size()); }

    /** Intervals of the scale from the tonic, in steps of divisions(). */
    std::vector<int> steps() const { return scaleType->stepsIn (divisions()); }

    /** Pitch class of a degree (0-based). Wraps around: degree 7 of a heptatonic scale = tonic. */
    PitchClass degree (int index) const noexcept;

    PitchClassSet pitchClasses() const noexcept;

    bool contains (PitchClass pc) const noexcept { return pitchClasses().contains (pc); }

    /** Snaps a note number (MIDI in 12-TET) to the nearest scale note (ties resolve downwards). */
    int quantize (int note) const noexcept;

    std::string name (bool preferFlats = false) const;

private:
    PitchClass root;
    const ScaleType* scaleType;
};

} // namespace mbox::theory
