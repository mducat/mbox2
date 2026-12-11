#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

#include <mbox/theory/Tuning.h>

#include <vector>

namespace mbox::midiexport
{

/** One note to export: a note number of `Song::tuning`, timed in quarter-note beats. */
struct Note
{
    int note = 60;
    double start = 0.0, end = 1.0; // beats from the start of the file (negative times are clipped to 0)
    float velocity = 0.8f;
};

/** One track of the file (a pattern in FL Studio), on its own MIDI channel. Empty tracks are left out. */
struct Track
{
    juce::String name;
    int channel = 1; // 1-16
    std::vector<Note> notes;
    bool midiNotes = false; // notes are MIDI numbers already (General MIDI drums on channel 10), not notes of the tuning
};

struct Song
{
    juce::String title;                // text of the conductor track
    double tempoBpm = 120.0;           // quarter notes per minute
    int numerator = 4, denominator = 4; // time signature
    theory::Tuning tuning;             // tuning of the note numbers
    std::vector<Track> tracks;
};

/**
    A standard MIDI file (type 1, 960 ticks per quarter note): a conductor
    track (title, tempo, time signature), then one track per non-empty
    Song::track, named. Notes of another tuning than 12-TET are rounded to the
    nearest MIDI note (same concert A); `approximated` (if given) tells whether
    any note moved.
*/
juce::MidiFile build (const Song&, bool* approximated = nullptr);

/** Writes the file (replacing it). False if it could not be written. */
bool write (const juce::MidiFile&, const juce::File&);

/** The file chosen in a save dialog, with a .mid extension added when it has none. */
juce::File withMidiExtension (juce::File);

} // namespace mbox::midiexport
