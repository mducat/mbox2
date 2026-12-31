#pragma once

#include <juce_core/juce_core.h>

namespace mbox
{

/** A tab in a window of its own (DetachableTabs). */
struct DetachedTab
{
    juce::String id;     // WidgetInfo::id
    juce::String window; // position and size (juce::ResizableWindow::getWindowStateAsString)

    bool operator== (const DetachedTab&) const = default;
};

} // namespace mbox
