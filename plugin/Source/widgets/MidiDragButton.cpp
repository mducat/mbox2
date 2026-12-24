#include "MidiDragButton.h"

#include "MidiOutputLookup.h"

#include <utility>

namespace mbox
{

namespace
{
    constexpr int kDragThreshold = 5; // pixels before a press becomes a drag

    juce::File dragFolder()
    {
        return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("MusicBox2-midi");
    }

    void removeOldFiles()
    {
        const auto limit = juce::Time::getCurrentTime() - juce::RelativeTime::days (1.0);
        for (const auto& folder : dragFolder().findChildFiles (juce::File::findDirectories, false))
            if (folder.getLastModificationTime() < limit)
                folder.deleteRecursively();
    }
} // namespace

juce::String startMidiDrag (juce::Component& source, MidiDragContent content, std::function<void()> onEnd)
{
    removeOldFiles();

    auto name = juce::File::createLegalFileName (content.name).trim();
    if (name.isEmpty())
        name = "Music Box 2";
    const auto folder = dragFolder().getChildFile (juce::Uuid().toString());
    const auto file = folder.getChildFile (name + ".mid");

    content.song.output = midiExportSettings (source);
    content.song.compact = true;
    bool approximated = false;
    if (folder.createDirectory().failed() || ! midiexport::write (midiexport::build (content.song, &approximated), file))
        return juce::String::fromUTF8 ("Impossible d'écrire ") + file.getFullPathName();

    if (! juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, &source, std::move (onEnd)))
        return juce::String::fromUTF8 ("Le glisser-déposer n'a pas pu démarrer : passez par l'export MIDI.");

    // Short: the toolbars leave little room for messages.
    return content.name + juce::String::fromUTF8 (" : à lâcher dans le DAW")
         + midiexport::exportRemark (content.song.output, content.song.tuning, approximated);
}

MidiDragButton::MidiDragButton (Icon i, const juce::String& buttonText) : ToolButton (i, buttonText)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
}

void MidiDragButton::mouseDown (const juce::MouseEvent& e)
{
    dragStarted = false;
    ToolButton::mouseDown (e);
}

void MidiDragButton::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted)
        return;
    if (! isEnabled() || ! e.mods.isLeftButtonDown() || e.getDistanceFromDragStart() < kDragThreshold)
    {
        ToolButton::mouseDrag (e);
        return;
    }

    dragStarted = true;
    setState (buttonNormal); // the release goes to the other window: no click, and not left pressed
    const auto content = getContent ? getContent() : std::nullopt;
    const auto message = content ? startMidiDrag (*this, *content, [button = SafePointer<MidiDragButton> (this)]
                                 {
                                     if (button != nullptr)
                                         button->setState (buttonNormal);
                                 })
                                 : juce::String::fromUTF8 ("Rien à glisser");
    if (onMessage)
        onMessage (message);
}

void MidiDragButton::clicked()
{
    if (onClick == nullptr && onMessage)
        onMessage (juce::String::fromUTF8 ("À glisser vers le DAW"));
}

} // namespace mbox
