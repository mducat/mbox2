#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Harmony.h"
#include "mbox/theory/PitchClass.h"

#include <optional>
#include <span>
#include <vector>

/**
    Analysis of a symbolic score (the notes of a MIDI file), to write an
    existing piece into the composition: chord progression, melody and bass
    line, key. No JUCE dependency: the plugin reads the file (juce::MidiFile)
    and passes its notes here, already converted to the current tuning.

    Times are in quarter-note beats. Everything is expressed in note numbers
    of an N-division octave (MIDI notes in 12-TET), so a file read into 19- or
    31-TET is analysed with the chords of that tuning.

    Pipeline
    --------
      1. Origin: the bar line before the first note (leading empty bars are
         dropped, a pickup keeps its bar).
      2. Parts (track x channel) get a role: the melody is the highest part
         that is mostly monophonic, the bass the lowest one (under middle C).
         With a single part (a piano), the melody is the top voice (skyline)
         and the bass the lowest voice. Both are made monophonic.
      3. Per beat, duration-weighted pitch-class weights (melody notes count
         half: they carry the passing notes) and the pitch classes heard in
         the bass.
      4. Chords: every window of 1..beatsPerBar beats inside a bar is scored
         against every chord (triads, sus4, sevenths): weight of its tones
         minus the weight of the other notes, missing tones, a bonus when the
         bass is on the root and when the chord belongs to the key. A dynamic
         programme picks the segmentation (changing chord costs something, so
         the harmonic rhythm stays plausible); empty beats extend the chord
         before them.
      5. Key: Krumhansl-Kessler on the whole piece (estimateKey).
      6. Voicing of each chord: the notes really played (outside the melody)
         at the moment of the window that sounds most of the chord's tones.
*/
namespace mbox::analysis
{

/** One note of the score. */
struct ScoreNote
{
    double start = 0.0, end = 0.0; // quarter-note beats from the start of the file
    int note = 60;                 // note number of the tuning (MIDI note in 12-TET)
    int part = 0;                  // track / channel it comes from
};

/** How often chords may change. */
enum class ChordRhythm
{
    automatic, // any beat, the analysis decides
    bar,       // one chord per bar
    halfBar,   // up to two chords per bar
    beat       // up to one chord per beat
};

struct ScoreImportOptions
{
    int beatsPerBar = 4;
    ChordRhythm rhythm = ChordRhythm::automatic;
    bool sevenths = true;

    /** Cost of changing chord (score units: one beat of perfect match = 1). */
    double changeCost = 0.35;

    /** Find a melody / a bass line. */
    bool melody = true, bass = true;

    /**
        Parts known to be the melody / the bass (from the track names, e.g. a
        file exported by the plugin). Unset: the roles are guessed.
    */
    std::optional<int> melodyPart, bassPart;
};

struct ImportedChord
{
    int startBeat = 0;   // from the origin (a bar line)
    int beats = 4;       // 1, 2, 3 or 4 (within a bar), or 8 (two identical bars)
    theory::Chord chord { theory::PitchClass (0), theory::chords::major };
    std::optional<theory::PitchClass> bass; // pitch class heard in the bass, when it is a chord tone
    std::vector<int> notes; // voicing as played, ascending (empty when the file only has lines)
    float confidence = 0.0f; // 0..1, how much of what sounds the chord explains

    int endBeat() const noexcept { return startBeat + beats; }
};

struct ImportedLineNote
{
    double start = 0.0, end = 0.0; // beats from the origin
    int note = 60;
};

struct ScoreImport
{
    int divisions = theory::kDefaultDivisions;
    int beatsPerBar = 4;

    /** Beat of the file that became beat 0 (a bar line). */
    double origin = 0.0;
    int totalBeats = 0; // whole bars

    theory::PitchClass keyTonic { 0 };
    theory::Mode keyMode = theory::Mode::Major;

    std::vector<ImportedChord> chords; // contiguous, from beat 0 to totalBeats
    std::vector<ImportedLineNote> melody, bass; // monophonic, sorted

    /** Parts used for the lines (-1: none, or several parts merged). */
    int melodyPart = -1, bassPart = -1;
};

/** Analyses the notes of a score. Returns no chords when there are no notes. */
ScoreImport analyseScore (std::span<const ScoreNote> notes, int divisions = theory::kDefaultDivisions,
                          const ScoreImportOptions& options = {});

/** Top voice of a set of notes: the highest note at each onset, cut where the next one starts. */
std::vector<ScoreNote> topVoice (std::vector<ScoreNote> notes);

/** Lowest voice of a set of notes, likewise. */
std::vector<ScoreNote> bottomVoice (std::vector<ScoreNote> notes);

} // namespace mbox::analysis
