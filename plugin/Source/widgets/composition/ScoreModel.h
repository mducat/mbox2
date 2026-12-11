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

/**
    A section of the form (A, B, pont...): a rehearsal mark over its first
    chord, a double bar line before it, repeat signs around it when it is
    played more than once.
*/
struct ScoreSection
{
    int first = 0, last = 0;  // chord indices, inclusive
    std::string label;
    int repeats = 1;
    std::uint32_t colour = 0; // ARGB of the mark (0 = default)
};

/** A phrase: a bracket over its chords, under the section marks, with a short label (length, cadence). */
struct ScorePhrase
{
    int first = 0, last = 0;  // chord indices, inclusive
    std::string label;
    bool regular = true;      // false: drawn in the warning colour (not 4 or 8 bars)
};

/** Ticks (eighth notes) per quarter-note beat on the line staves. */
inline constexpr int kTicksPerBeat = 2;

/** One note of the melody / bass line (generated or written by hand), on its own staff. */
struct ScoreLineNote
{
    int midi = 60;       // 12-TET MIDI note (rounded like the chords in other tunings)
    int chordIndex = 0;  // chord slot it belongs to
    int start = 0;       // in eighth notes (ticks) from the start of that chord
    int length = 8;      // in eighth notes: 1 = eighth, 2 = quarter, 3 = dotted quarter, 4 = half, 6, 8 = whole...
    bool chordTone = true; // false: passing / neighbour / chromatic note, spelled towards the next note
};

struct ScoreInput
{
    theory::SpelledKey key = theory::SpelledKey::fromPitchClass (theory::PitchClass (0), false);
    std::vector<ScoreChord> chords;
    int divisions = 12;        // steps per octave of the current tuning (frets of the tablature)
    bool approximated = false; // notation rounded to 12-TET
    bool analysis = false;     // reserve the rows of the functional analysis (notes and brackets)
    std::vector<ScoreBracket> brackets;

    // Form: section marks and phrase brackets in a band above the system.
    std::vector<ScoreSection> sections;
    std::vector<ScorePhrase> phrases;

    // Melody / bass line: the melody (or counter-melody) gets a treble staff
    // above the grand staff, the bass line a bass staff under it. A staff is
    // drawn when it has notes or when its flag is set (a line being written:
    // its silences are written as rests and the slots get room for notes).
    std::vector<ScoreLineNote> counterLine, bassLine;
    bool counterStaff = false, bassLineStaff = false;
};

} // namespace mbox::composition
