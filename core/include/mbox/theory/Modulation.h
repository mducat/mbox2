#pragma once

#include "mbox/theory/Harmony.h"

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
