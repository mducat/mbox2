#pragma once

#include "mbox/theory/Harmony.h"
#include "mbox/theory/Spelling.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Modulation between keys: the closely related keys of a key, the pivot
    chords two keys share, and a simple pivot-chord modulation
    (pivot -> V7 of the new key -> new tonic). Used by the tonal map.
*/

/** A key close to another one, with its relation (French labels, for the UI). */
struct RelatedKey
{
    Key key;
    std::string numeral;     // degree of the new tonic in the source key: "vi", "V", "III"; "I"/"i" for the parallel key
    std::string description; // "relatif mineur", "dominante", "homonyme majeur"...
    bool parallel = false;
};

/**
    The five closely related keys (one accidental apart) plus the parallel key,
    always in this order:
      major: vi, iii, V, IV, ii, parallel minor
      minor: III, VI, v, iv, VII, parallel major
*/
std::vector<RelatedKey> relatedKeys (const Key& key);

/** The same chord read in two keys (e.g. Am: vi of C major = ii of G major). */
struct PivotChord
{
    RomanChord inSource;
    RomanChord inTarget;
};

/** Diatonic triads shared by two keys, in the source key's order (tonics included). */
std::vector<PivotChord> pivotChords (const Key& from, const Key& to);

/**
    How a key hears a chord (root position): the key's chord with the same root
    and quality, diatonic first, then applied, borrowed or chromatic chords.
    nullopt when the chord does not belong to the key's map.
*/
std::optional<RomanChord> spellInKey (const Key& key, const Chord& chord);

/** A planned modulation and its chords. */
struct Modulation
{
    Key from, to;
    std::vector<PivotChord> pivots;       // every shared triad
    std::optional<PivotChord> pivot;      // the one the path goes through (nullopt: none fits)

    /**
        The progression: I of the source key, the pivot (or the new key's
        subdominant when no pivot fits), V7 of the new key, its tonic. Chords
        from the pivot on are labelled in the new key.
    */
    std::vector<RomanChord> path;

    /** The same chords read in the source key (where they sit on its map), when they exist there. */
    std::vector<std::optional<RomanChord>> pathInSource;
};

Modulation planModulation (const Key& from, const Key& to);

// ---------------------------------------------------------------------------
// Modulation plans: every way to get from one key to another
// ---------------------------------------------------------------------------

/** How a modulation plan changes key. */
enum class ModulationTechnique
{
    DiatonicPivot,  // a chord diatonic in both keys (Am: vi of C = ii of G)
    ChromaticPivot, // a common chord borrowed or applied on one side (Fm: iv of C borrowed = ii of Eb)
    Enharmonic,     // the same notes respelled: vii°7 of one key = vii°7 of another, V7 = Ger+6
    ChromaticShift, // one voice slides a chromatic semitone into a chord of the new key, no common chord
    CommonTone,     // chromatic mediant: the tonic of the new key reached by holding a common note
    DominantChain,  // a chain of dominant sevenths down the circle of fifths
    ViaKey,         // two pivot modulations through a closely related key
    Direct          // phrase modulation: the new key's cadence started without preparation
};

/** French label: "Accord pivot", "Pivot chromatique", "Enharmonie", "Glissement chromatique"... */
const char* techniqueName (ModulationTechnique) noexcept;

/** One chord of a modulation plan. */
struct ModulationStep
{
    /** The chord as written, with its numeral in `roman.key` (the source key before the change, the new key after it). */
    RomanChord roman;

    /** The same chord heard in the other key, for the pivot (and chords both keys explain). */
    std::optional<RomanChord> alsoIn;

    /**
        Enharmonic pivot: the chord as the source key spells it (G7, V7 of C),
        while `roman` is its spelling in the new key (Ger+6 of B: G B D E#).
        Same notes in 12-TET; in other tunings the two spellings can differ.
    */
    std::optional<RomanChord> spelledBefore;

    std::string role; // "départ", "pivot", "enharmonie", "dominante", "cadence", "arrivée"...
};

/** A way to modulate, chord by chord, with its explanation. */
struct ModulationPlan
{
    ModulationTechnique technique = ModulationTechnique::Direct;
    Key from, to;
    std::vector<ModulationStep> steps;
    int pivotIndex = -1;      // the step where the music turns to the new key
    std::optional<Key> via;   // ViaKey: the key passed through
    std::string summary;      // one line: "Am : vi en C majeur = ii en G majeur"
    std::string explanation;  // a few sentences, in French
    float cost = 0.0f;        // lower is smoother / more idiomatic

    /** The chords, as written. */
    std::vector<RomanChord> chords() const;
};

/**
    Every reasonable way to modulate from `from` to `to`, best first: common
    chords (diatonic, borrowed / applied, Neapolitan...), enharmonic pivots
    (diminished sevenths, German sixth = dominant seventh), chromatic
    voice leading, chromatic mediants, chains of dominants, a detour through
    a related key, and the direct modulation (always offered, last resort).
    Each plan starts on the tonic of `from` and ends with a V7 - I cadence
    in `to`. At most two plans per technique, `maxPlans` in all.
    Works in 12-TET (like the tonal map): realise the chords in an N-TET
    tuning with RomanChord::voicingIn().
*/
std::vector<ModulationPlan> modulationPlans (const Key& from, const Key& to, int maxPlans = 8);

/**
    RomanChord::voicingIn() with every note spelled from the chord's key and
    placed on the tuning's chain of fifths: G# and Ab are different steps in
    19-TET or 31-TET, so a German sixth (with its augmented sixth) and the
    dominant seventh it sounds like in 12-TET differ there. Same as
    voicingIn() in 12-TET (and in tunings without a usable chain of fifths).
*/
std::vector<int> spelledVoicingIn (const RomanChord&, int divisions, int bassOctaveStart = 48);

/** A step of a plan voiced for keyboard (see voicePlan). */
struct VoicedStep
{
    PitchClass root;                          // in the tuning's divisions, spelled (Ab and G# differ in 31-TET)
    std::vector<int> notes;                   // note numbers of the tuning, ascending (MIDI notes in 12-TET)
    std::optional<PitchClass> respelledRoot;  // enharmonic step whose two spellings differ in this tuning:
    std::optional<std::vector<int>> respelled; // the same voicing in the new key's spelling (notes.size() == respelled->size())
    std::string slide;                         // the notes that move from one spelling to the other: "F# → Gb"
};

/**
    The chords of a plan voiced for keyboard with smooth voice leading
    (KeyboardVoicer: bass in the bass staff, close upper voices moving the
    least), in an N-division tuning. Every note is placed from its spelling
    on the tuning's chain of fifths, so in 19-TET or 31-TET the enharmonic
    pivot really changes: the step is given in both spellings, the voices
    sliding by the tuning's diesis from one to the other.
*/
std::vector<VoicedStep> voicePlan (const ModulationPlan&, int divisions);

/** True when the two spellings of an enharmonic step land on different notes in an N-division octave (19-TET, 31-TET...). */
bool enharmonicSplitsIn (const ModulationStep&, int divisions);

/** A stretch of a progression in one key. */
struct KeyRegion
{
    Key key;
    int first = 0, last = 0;  // chord indices, inclusive
    std::optional<int> pivot; // index of the chord heard in both this key and the previous one (around `first`)
};

/** Keys of a progression, chord by chord. */
struct KeyAnalysis
{
    std::vector<KeyRegion> regions;                 // in order, covering every chord
    std::vector<std::optional<RomanChord>> chords;  // each chord read in its region's key (nullopt: foreign to it)
};

/**
    Splits a progression into keys (Viterbi over the 24 major / minor keys):
    a chord costs nothing in a key where it is diatonic, a little when it is
    applied or borrowed, a lot when foreign; a V(7) -> I cadence rewards its
    key; changing key costs more than a passing applied chord, so V7/V -> V
    stays a tonicisation while a cadence in the new key makes a modulation.
    `home` (the key the piece starts in) is preferred at the start.
    Chord roots in any division count are read in 12-TET.
*/
KeyAnalysis analyseKeys (const std::vector<Chord>& chords, const Key& home);

} // namespace mbox::theory
