#pragma once

#include <mbox/theory/Theory.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mbox::composition
{

/** One chord to engrave (built by CompositionWidget from the shared progression). */
struct ScoreChord
{
    // Staff notation is written in 12-TET: in other tunings the chord is
    // approximated (see ScoreInput::approximated).
    theory::Chord chord;
    std::vector<int> notes;   // voicing as 12-TET MIDI notes, ascending (empty = let the voicer choose)
    int inversion = 0;        // chord tone in the bass: 0 = root, 1 = third...
    std::string roman;        // "V7/V", "ii6"... (may be empty)
    std::uint32_t romanColour = 0; // ARGB of the numeral (0 = default grey), e.g. its tonal function
    std::string analysisNote; // small line under the numeral: new key, cadence ("Sol majeur", "parfaite")
    std::string symbol;       // overrides the computed chord symbol when not empty

    // Tablature, in the *current* tuning (frets follow its steps).
    std::vector<int> tabClasses;
    std::optional<int> tabBass;

    int beats = 4;            // duration in quarter-note beats: 1 = quarter, 2 = half, 3 = dotted half, 4 = whole, 8 = breve
};

/** A bracket under a group of chords (ii-V-I...). */
struct ScoreBracket
{
    int first = 0, last = 0; // chord indices, inclusive
    std::string label;
};

struct ScoreInput
{
    theory::SpelledKey key = theory::SpelledKey::fromPitchClass (theory::PitchClass (0), false);
    std::vector<ScoreChord> chords;
    int divisions = 12;        // steps per octave of the current tuning (frets of the tablature)
    bool approximated = false; // notation rounded to 12-TET
    bool analysis = false;     // reserve the rows of the functional analysis (notes and brackets)
    std::vector<ScoreBracket> brackets;
};

} // namespace mbox::composition
