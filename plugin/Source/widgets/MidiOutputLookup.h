#pragma once

#include "../PluginProcessor.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace mbox
{

/** The plugin's MIDI output (and its microtonal settings) seen from a widget, or nullptr outside the editor. */
inline ManualNoteOutput* findMidiOutput (const juce::Component& c)
{
    if (auto* editor = c.findParentComponentOfClass<juce::AudioProcessorEditor>())
        if (auto* processor = dynamic_cast<MusicBox2Processor*> (editor->getAudioProcessor()))
            return &processor->getManualNoteOutput();
    return nullptr;
}

/** Microtonal settings to export MIDI files with (rounded to 12-TET outside the editor). */
inline midi::OutputSettings midiExportSettings (const juce::Component& c)
{
    if (const auto* out = findMidiOutput (c))
        return out->getSettings();
    return {};
}

} // namespace mbox
