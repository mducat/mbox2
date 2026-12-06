#pragma once

#include "mbox/theory/Harmony.h"
#include "mbox/theory/Modulation.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Functional (Roman-numeral) analysis of a whole progression: every chord is
    read in its local key (analyseKeys), with its inversion, its function and
    where it comes from (diatonic, applied dominant, modal mixture...), and the
    progression is searched for cadences and ii-V(-I) units.

    It is the chord-by-chord view of the progression that the composition
    panel shows under the staff, and the input a chord suggester can build on
    ("what follows a V7/ii?", "is this ii-V resolved?").

    Like the rest of the functional model it works in 12-TET: roots in other
    division counts are read at their closest 12-TET step.
*/

/** One chord of the progression to analyse. */
struct AnalysisChord
{
    Chord chord;
    std::optional<PitchClass> bass; // lowest note (nullopt: root position)
};

/** How one chord functions in the progression. */
struct ChordFunction
{
    int region = 0;              // index into FunctionalAnalysis::regions
    Key key;                     // local key (regions[region].key)

    /**
        The chord read in `key`, inversion included. For a chord the key's map
        does not explain (explained == false), a bare chromatic numeral built
        from the root's degree ("bII", "#iv°"), its function guessed from the degree.
    */
    RomanChord roman;

    /** Label to display: roman.numeral(), except for applied chords to altered degrees ("V7/bVI"). */
    std::string numeral;

    bool explained = true;

    /** Dominant-type chord (V, vii°, applied V / vii°) moving to the chord it points at. */
    bool resolves = false;

    /** For the pivot of a modulation: the chord read in the key it leaves and in the key it leads to. */
    std::optional<PivotChord> pivot;

    HarmonicFunction function() const noexcept { return roman.function; }
    ChordOrigin origin() const noexcept { return roman.origin; }

    /** True for V, vii° (and their sevenths) of the key or of another degree. */
    bool isDominantType() const noexcept;
};

/** French names: parfaite (V-I, root positions), imparfaite (V-I inverted, vii°-I), demi-cadence, plagale, rompue. */
enum class CadenceKind
{
    Perfect,
    Imperfect,
    Half,
    Plagal,
    Deceptive
};

/** "parfaite", "imparfaite", "demi-cadence", "plagale", "rompue". */
const char* cadenceName (CadenceKind kind) noexcept;

struct Cadence
{
    int index = 0; // chord the cadence arrives on (the V itself for a half cadence)
    CadenceKind kind = CadenceKind::Perfect;
};

/** A ii-V (or ii-V-I) unit, of the key or tonicising another degree. */
struct TwoFive
{
    int first = 0, last = 0;         // chord indices, inclusive (2 or 3 chords)
    bool resolved = false;           // the I is there (3 chords)
    std::optional<int> targetDegree; // nullopt: the key's own tonic; else the tonicised degree (ii-V of vi...)
    std::string label;               // "ii–V–I", "ii–V", "ii–V → vi"
};

struct FunctionalAnalysis
{
    std::vector<KeyRegion> regions;
    std::vector<ChordFunction> chords; // one per input chord
    std::vector<Cadence> cadences;     // in order
    std::vector<TwoFive> twoFives;     // in order of their first chord (they may overlap: ii-V of ii, then ii-V-I)
};

/**
    Analyses a progression. `home` is the key the piece starts in (preferred at
    the start, see analyseKeys).

    On top of the key analysis:
    - the bass gives the inversion ("V6/5", "I6"), and I6/4 before V is read as a cadential 6/4;
    - 6th, sus and power chords are read as their triad (C6 as I), aug7 as a dominant 7th;
    - a major / dominant 7th chord falling a fifth (or a diminished 7th rising a
      semitone) onto the next chord is read as applied to it even when the key's
      map has no such chord or reads it as borrowed (Bb7 -> Eb in C: V7/bIII).
*/
FunctionalAnalysis analyseFunctions (const std::vector<AnalysisChord>& chords, const Key& home);

} // namespace mbox::theory
