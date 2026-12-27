#pragma once

#include "mbox/theory/PitchClass.h"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace mbox::theory
{

/**
    A chord quality, defined by its intervals above the root, in steps of a
    `divisions`-step octave (semitones for the built-in qualities). Like
    ScaleType, a quality works in any division count (closest steps).
*/
struct ChordQuality
{
    std::string_view name;    // "Minor seventh"
    std::string_view symbol;  // "m7"  (appended to the root name: "Am7")
    std::span<const int> intervals;
    int divisions = kDefaultDivisions;

    /** The intervals realised in an N-division octave. */
    std::vector<int> stepsIn (int targetDivisions) const;
};

namespace chords
{
    extern const ChordQuality major;
    extern const ChordQuality minor;
    extern const ChordQuality diminished;
    extern const ChordQuality augmented;
    extern const ChordQuality sus2;
    extern const ChordQuality sus4;
    extern const ChordQuality dominant7;
    extern const ChordQuality major7;
    extern const ChordQuality minor7;
    extern const ChordQuality minorMajor7;
    extern const ChordQuality halfDiminished7;
    extern const ChordQuality diminished7;
    extern const ChordQuality augmented7;
    extern const ChordQuality major6;
    extern const ChordQuality minor6;
    extern const ChordQuality power5;

    /** All built-in chord qualities, in recognition priority order. */
    std::span<const ChordQuality* const> all();
} // namespace chords

/**
    A concrete chord: root + quality (e.g. A minor seventh). The chord lives in
    the root's division count.
*/
class Chord
{
public:
    Chord (PitchClass root, const ChordQuality& quality) noexcept : chordRoot (root), chordQuality (&quality) {}

    PitchClass root() const noexcept { return chordRoot; }
    const ChordQuality& quality() const noexcept { return *chordQuality; }

    int divisions() const noexcept { return chordRoot.divisions(); }

    /** Intervals above the root, in steps of divisions(). */
    std::vector<int> steps() const { return chordQuality->stepsIn (divisions()); }

    PitchClassSet pitchClasses() const noexcept;

    /** Notes of the chord in root position from rootNote (a MIDI note in 12-TET, a note number in N-TET). */
    std::vector<int> voicing (int rootNote) const;

    /** Short symbol, e.g. "C", "F#m7", "Bbdim". */
    std::string symbol (bool preferFlats = false) const;

    friend bool operator== (const Chord& a, const Chord& b) noexcept
    {
        return a.chordRoot == b.chordRoot && a.chordQuality == b.chordQuality;
    }

private:
    PitchClass chordRoot;
    const ChordQuality* chordQuality;
};

/**
    Finds every chord whose pitch-class set is exactly `notes`, in the set's division count.
    If `bass` is given, the chord rooted on the bass comes first (root-position reading).
    Symmetric chords (aug, dim7) return several candidates.
*/
std::vector<Chord> identifyChords (PitchClassSet notes, std::optional<PitchClass> bass = std::nullopt);

/**
    Best-effort name for any pitch-class set, used when identifyChords() finds
    nothing. The name is plausible rather than official: a root, a triad/seventh
    core and the remaining notes as tensions, adds and alterations, e.g.
    "C(add9)", "Cm11", "C7(#9,b13)", "Csus4(b9)", "C7(b9)/E". A single note
    gives its name, two notes the root plus the interval ("C(M3)").

    Steps of an N-TET set that have no 12-TET equivalent are written as the
    nearest interval plus a cents offset: "C(M3-14)", "C(m3+50)".

    Every note is tried as the root; the simplest reading wins, the bass on ties.
    A root other than the bass gives a slash chord.
*/
std::string describeChord (PitchClassSet notes, std::optional<PitchClass> bass = std::nullopt, bool preferFlats = false);

/**
    The same kind of name, read from a root that is known: { C E G A } on C is
    always "C6", never "Am7/C". The root counts as heard even if `notes` does
    not hold it. No slash bass.
*/
std::string describeChordOn (PitchClass root, PitchClassSet notes, bool preferFlats = false);

} // namespace mbox::theory
