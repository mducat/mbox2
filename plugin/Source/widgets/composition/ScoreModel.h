#pragma once

#include <mbox/instrument/ChordFretting.h>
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
    instrument::FrettingRequest fretting; // `written` is set by the score
    std::vector<int> voicing;             // `notes` in that tuning

    theory::ChordGesture gesture = theory::ChordGesture::together; // rolled: a wavy line before it; tremolo: strokes across its stem

    // What is played during the chord (12-TET notes, timed from its start), drawn when ScoreInput::playedRhythm is set.
    std::vector<theory::StruckChord> strokes;

    int ticks = 48;           // duration in ticks (kTicksPerBeat per quarter note); tied notes when one value cannot write it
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

/** Ticks per quarter note (12: eighths, sixteenths and triplets are whole numbers). */
inline constexpr int kTicksPerBeat = theory::kTicksPerQuarter;

/** One note of the melody / bass line (generated or written by hand), on its own staff. */
struct ScoreLineNote
{
    int midi = 60;       // 12-TET MIDI note (rounded like the chords in other tunings)
    int chordIndex = 0;  // chord slot it belongs to
    int start = 0;       // in ticks from the start of that chord
    int length = 12;     // in ticks: 6 = eighth, 12 = quarter, 18 = dotted quarter, 24 = half, 4 = eighth triplet...
    bool chordTone = true; // false: passing / neighbour / chromatic note, spelled towards the next note
    bool tie = false;      // tied to the next note of the line
};

struct ScoreInput
{
    theory::SpelledKey key = theory::SpelledKey::fromPitchClass (theory::PitchClass (0), false);
    theory::TimeSignature meter;  // bar lines, time signature, how durations are cut into tied values
    std::vector<ScoreChord> chords;
    bool shapesFollowNotes = false; // automatic shapes: the closest to the notes on the staff, instead of the easiest
    int divisions = 12;        // steps per octave of the current tuning (frets of the tablature)
    bool approximated = false; // notation rounded to 12-TET
    bool playedRhythm = false; // the grand staff shows ScoreChord::strokes instead of each chord held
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
