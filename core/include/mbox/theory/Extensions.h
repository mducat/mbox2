#pragma once

#include "mbox/theory/Harmony.h"

#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Chord extensions: a chord of the tonal map stacked up to its 7th, 9th or
    11th with the notes of its own scale (the key's scale for diatonic chords,
    the target key's for applied chords, the parallel key's for borrowed ones).
    ii in C major -> Dm9, V in A minor -> E7(b9), IV in C major -> Fmaj9(#11).
    A perfect 11th on a chord with a major third clashes with the third, which
    is then left out (G11 = G D F A C).
*/
enum class Extension
{
    None,
    Seventh,
    Ninth,
    Eleventh
};

struct ExtendedChord
{
    Chord base;                 // the seventh chord under the extensions (a built-in quality)
    std::vector<int> intervals; // semitones above the root, ascending (9th = 14, 11th = 17)
    std::string numeral;        // "ii9", "V7(b9)", "IVM9(#11)", "V11/V"
    std::string symbol;         // "Dm9", "E7(b9)", "Fmaj9(#11)" (slash bass when inverted)
    bool omitsThird = false;
};

/**
    The chord extended to `extension`, or nullopt when there is nothing to do
    (Extension::None) or the chord is not extended (cadential 6/4, Neapolitan,
    augmented sixths, chords with no seventh quality such as III+).
    A seventh chord asked for Extension::Seventh comes back unchanged in sound.
*/
std::optional<ExtendedChord> extendChord (const RomanChord& chord, Extension extension);

/**
    Close voicing of the extended chord, bass first (the chord's inversion is
    kept), in an N-division octave like RomanChord::voicingIn; the plain voicing
    when the chord is not extended.
*/
std::vector<int> extendedVoicing (const RomanChord& chord, Extension extension,
                                  int divisions = kDefaultDivisions, int bassOctaveStart = 48);

} // namespace mbox::theory
