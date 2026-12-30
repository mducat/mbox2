#pragma once

#include "AppState.h"
#include "MidiExport.h"

#include <optional>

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
    tempo changes with the sections that have their own, unless `oneTempo` (in
    quarter notes per minute, e.g. the DAW's) replaces them all.
    `Song::output` is left at its default.
*/
midiexport::Song compositionSong (const AppState&, std::optional<double> oneTempo = std::nullopt, CompositionPart = CompositionPart::all);

/** Quarter notes per minute of a tempo counted in beats of the time signature. */
double quartersPerMinute (const AppState&, double beatsPerMinute);

} // namespace mbox
