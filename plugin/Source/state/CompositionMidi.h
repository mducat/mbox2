#pragma once

#include "AppState.h"
#include "MidiExport.h"

#include <mbox/rhythm/Rhythm.h>

namespace mbox
{

/** What to take from the composition: everything (voices of the "Rythmes" tab included), or one line. */
enum class CompositionPart
{
    all,
    chords,
    melody,
    bass
};

/** Name of the part, for a file or a message ("Composition", "Accords", "Melodie", "Basse"; plain ASCII). */
juce::String partName (CompositionPart);

/**
    The composition as a song to write to a MIDI file: the chords, the melody
    and the bass as shown on the staves (computeShownLines), and with
    CompositionPart::all the voices of the "Rythmes" tab sent to the
    composition. Every part keeps its place from the start of the piece. The
    tempo counts the beats of the time signature (dotted quarters in 6/8), as
    the tempo boxes do. `Song::output` is left at its default.
*/
midiexport::Song compositionSong (const AppState&, double beatsPerMinute, CompositionPart = CompositionPart::all);

/** Quarter notes per minute of a tempo counted in beats of the time signature. */
double quartersPerMinute (const AppState&, double beatsPerMinute);

/** The chord as the voices of the "Rythmes" tab play it, from `startQuarters`. */
rhythm::ChordSpan rhythmSpan (const AppState&, const ProgressionChord&, double startQuarters);

} // namespace mbox
