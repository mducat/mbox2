#pragma once

#include "../state/DetachedTab.h"
#include "EditorServices.h"
#include "Widget.h"

#include <functional>
#include <memory>
#include <vector>

namespace mbox
{

/**
    The pages of the editor: every widget of allWidgets(), one shown at a time,
    chosen by the TabNavigator. A tab can be detached: its widget moves to a
    window of its own, and comes back as it was when that window is closed.

    A widget is in one place at a time, and one tab at least stays here. The
    detached tabs are remembered in the processor (setDetachedTabs), so they
    come back with the editor.
*/
class DetachableTabs final : public juce::Component
{
public:
    /** `services`: what the detached windows pass on to their widget. */
    DetachableTabs (AppState&, EditorServices& services);
    ~DetachableTabs() override;

    /** Shows a tab here, or brings its window to the front if it is detached. */
    void show (int widgetIndex);
    /** The tab shown here. */
    int getCurrentTab() const noexcept { return current; }

    bool isDetached (int widgetIndex) const;
    bool canDetach (int widgetIndex) const;
    /** Moves a tab to its own window, its title bar around `screenPosition` if given. */
    void detach (int widgetIndex, std::optional<juce::Point<int>> screenPosition = {});
    /** Closes the window of a tab; its place here is ready, but the tab shown does not change. */
    void attach (int widgetIndex);
    void attachAll();

    /** Opens the windows remembered by the processor, once the editor is on screen. */
    void restoreWindows();
    /** To call regularly in a DAW: the windows stay above it, and are hidden along with the plugin's. */
    void followHost();

    void repaintAll();

    /** The tab shown here changed, or a tab was detached or put back. */
    std::function<void()> onChange;
    /** A key the widget of a detached window did not use. */
    std::function<bool (const juce::KeyPress&)> onUnusedKey;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Window;

    bool isIndex (int widgetIndex) const { return juce::isPositiveAndBelow (widgetIndex, static_cast<int> (widgets.size())); }
    void open (int widgetIndex, const juce::String& windowState, std::optional<juce::Point<int>> screenPosition);
    void showHere (int widgetIndex);
    int replacementFor (int widgetIndex) const;
    void remember();
    void changed();

    EditorServices& services;
    std::vector<std::unique_ptr<Widget>> widgets;
    std::vector<std::unique_ptr<Window>> windows; // same order; nullptr = the tab is here
    int current = -1, previous = -1;
    bool restored = false, opening = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DetachableTabs)
};

} // namespace mbox
