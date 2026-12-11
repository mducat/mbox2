#pragma once

#include "AppState.h"

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <mbox/analysis/MidiImport.h>

#include <optional>

namespace mbox::midiimport
{

/** The notes of a MIDI file, ready for analysis::analyseScore. */
struct FileContent
{
    std::vector<analysis::ScoreNote> notes; // in the tuning given to read(), drums left out
    double tempoBpm = 0.0;                  // first tempo of the file (0: none)
    int numerator = 4, denominator = 4;     // first time signature
    std::optional<int> melodyPart, bassPart; // parts whose track is named like a melody / a bass
    int numParts = 0;
    bool approximated = false;              // pitch bends ignored, or notes rounded to another tuning
    juce::String error;                     // not empty: the file could not be read
};

/**
    Reads a standard MIDI file. Notes are timed in quarter-note beats and
    converted from 12-TET to the closest notes of `tuning`. A part is one
    channel of one track; channel 10 (drums) is left out. Tracks named
    "Melodie", "Melody", "Lead", "Chant"... and "Basse", "Bass" (e.g. a
    file exported by the Composition tab) get their role directly.
*/
FileContent read (const juce::File&, const theory::Tuning& tuning);

/** Quarter-note beats per bar of a time signature (3/4 -> 3, 6/8 -> 3), 4 when it is not a whole number. */
int beatsPerBar (int numerator, int denominator);

struct ApplyOptions
{
    bool replace = true;  // replace the progression (else append to it)
    bool applyKey = true; // set the detected key
    bool lines = true;    // write the melody and the bass line (written by hand) on their staves
};

/** What apply() wrote, for a message. */
struct Summary
{
    int chords = 0, melodyNotes = 0, bassNotes = 0, bars = 0;
};

/**
    Writes an analysed score into the composition: the key, the chords (with
    the voicing as played, else a voicing over the bass that moves the least)
    and the melody and bass, as lines written by hand, so that every tool of
    the Composition tab (functional analysis, Schenker, tension, voice
    leading...) works on the piece.
*/
Summary apply (AppState&, const analysis::ScoreImport&, const ApplyOptions& = {});

} // namespace mbox::midiimport
