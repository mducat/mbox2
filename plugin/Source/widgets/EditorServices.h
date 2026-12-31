#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

class MusicBox2Processor;

namespace mbox
{

/**
    What a widget may ask to the window it is in, found among its parents: the
    main window, or the one of a detached tab (DetachableTabs).
*/
class EditorServices
{
public:
    virtual ~EditorServices() = default;

    virtual MusicBox2Processor& getMusicBoxProcessor() = 0;

    /** Shows a tab (WidgetInfo::id): in the main window, or its own window if it is detached. */
    virtual void showWidget (const juce::String& id) = 0;
};

/** Shows another tab from a widget; nothing happens while the widget is not on screen. */
inline void showWidget (const juce::Component& from, const juce::String& id)
{
    if (auto* services = from.findParentComponentOfClass<EditorServices>())
        services->showWidget (id);
}

} // namespace mbox
