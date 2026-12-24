#pragma once

#include "../state/MidiExport.h"
#include "Toolbar.h"

#include <functional>
#include <optional>

namespace mbox
{

/** What a MidiDragButton hands over: a song, and the name of its file (what a DAW calls the new track). */
struct MidiDragContent
{
    midiexport::Song song; // `output` is filled in by the button (settings of the "MIDI" panel)
    juce::String name;     // without extension
};

/**
    Writes the song to a temporary .mid (its own folder, so that the file keeps
    a plain name) and starts a drag and drop of the operating system with it:
    the user drops it on a track, a channel or a piano roll of the DAW, as if it
    came from a file manager. Call it from a mouseDrag. `onEnd` is called when
    the mouse is released, wherever that is. Returns the message to show: what is
    being dragged, or why nothing is.

    The files are kept a day (a DAW may read them after the drop), then
    removed by a later drag.
*/
juce::String startMidiDrag (juce::Component& source, MidiDragContent, std::function<void()> onEnd);

/**
    Toolbar button to drag to the DAW. A plain click runs onClick when there is
    one (a button that also opens a menu), otherwise says how to use it.
*/
class MidiDragButton final : public ToolButton
{
public:
    MidiDragButton (Icon, const juce::String& buttonText);

    std::function<std::optional<MidiDragContent>()> getContent; // nullopt: nothing to drag
    std::function<void (const juce::String&)> onMessage;

    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    using ToolButton::clicked;
    void clicked() override;

private:
    bool dragStarted = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiDragButton)
};

} // namespace mbox
