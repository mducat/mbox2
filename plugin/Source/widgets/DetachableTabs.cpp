#include "DetachableTabs.h"

#include "../PluginProcessor.h"
#include "NativeWindows.h"
#include "WidgetRegistry.h"

namespace mbox
{

namespace
{
    // The room the widgets have in the smallest main window.
    constexpr int kMinWidth = 760, kMinHeight = 360;
} // namespace

/** The window of a detached tab. */
class DetachableTabs::Window final : public juce::DocumentWindow,
                                     public EditorServices
{
public:
    Window (DetachableTabs& o, int widgetIndex, const juce::String& title)
        : juce::DocumentWindow (title + " - Music Box 2", colours::background, juce::DocumentWindow::allButtons, true),
          owner (o), index (widgetIndex)
    {
        setUsingNativeTitleBar (true);
        setResizable (true, false);
        setResizeLimits (kMinWidth, kMinHeight, 16384, 16384);
        setContentNonOwned (&widget(), false);
    }

    ~Window() override
    {
        widget().setVisible (false); // as when another tab is shown: what plays stops
        clearContentComponent();
    }

    MusicBox2Processor& getMusicBoxProcessor() override { return owner.services.getMusicBoxProcessor(); }
    void showWidget (const juce::String& id) override   { owner.services.showWidget (id); }

    void closeButtonPressed() override
    {
        // Later: this window is still in use.
        juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<DetachableTabs> (&owner), i = index]
        {
            if (safe != nullptr)
                safe->attach (i);
        });
    }

    bool keyPressed (const juce::KeyPress& key) override { return owner.onUnusedKey && owner.onUnusedKey (key); }

    void moved() override
    {
        juce::DocumentWindow::moved();
        owner.remember();
    }

    void resized() override
    {
        juce::DocumentWindow::resized();
        owner.remember();
    }

private:
    Widget& widget() const { return *owner.widgets[static_cast<std::size_t> (index)]; }

    DetachableTabs& owner;
    const int index;
    juce::TooltipWindow tooltips { this, 600 }; // the one of the editor stays in the main window
};

// ---------------------------------------------------------------------------

DetachableTabs::DetachableTabs (AppState& state, EditorServices& s) : services (s)
{
    for (const auto& info : allWidgets())
        widgets.push_back (info.create (state));
    windows.resize (widgets.size());
}

DetachableTabs::~DetachableTabs()
{
    opening = true; // they are still detached for the next editor
    windows.clear();
}

bool DetachableTabs::isDetached (int i) const { return isIndex (i) && windows[static_cast<std::size_t> (i)] != nullptr; }

bool DetachableTabs::canDetach (int i) const { return isIndex (i) && ! isDetached (i) && replacementFor (i) >= 0; }

int DetachableTabs::replacementFor (int i) const
{
    const auto usable = [&] (int other) { return isIndex (other) && other != i && ! isDetached (other); };
    if (i != current)
        return current;
    if (usable (previous))
        return previous;
    if (const int composition = findWidget ("composition"); usable (composition))
        return composition;
    for (int other = 0; other < static_cast<int> (widgets.size()); ++other)
        if (usable (other))
            return other;
    return -1;
}

void DetachableTabs::show (int i)
{
    if (! isIndex (i))
        return;
    if (auto& window = windows[static_cast<std::size_t> (i)])
    {
        if (window->isMinimised())
            window->setMinimised (false);
        window->toFront (true);
        return;
    }
    if (i == current)
        return;
    showHere (i);
    changed();
}

void DetachableTabs::showHere (int i)
{
    if (isIndex (current))
    {
        auto& old = *widgets[static_cast<std::size_t> (current)];
        old.setVisible (false);
        removeChildComponent (&old);
    }
    previous = current;
    current = i;

    // Visible only once it has a parent: visibilityChanged() may look for the processor.
    auto& widget = *widgets[static_cast<std::size_t> (i)];
    addChildComponent (widget);
    widget.setBounds (getLocalBounds());
    widget.sendLookAndFeelChange();
    widget.setVisible (true);
    widget.toFront (true);
}

void DetachableTabs::detach (int i, std::optional<juce::Point<int>> screenPosition)
{
    if (! canDetach (i))
        return;
    open (i, {}, screenPosition);
    if (isDetached (i))
        windows[static_cast<std::size_t> (i)]->toFront (true);
    remember();
    changed();
}

void DetachableTabs::open (int i, const juce::String& windowState, std::optional<juce::Point<int>> screenPosition)
{
    const juce::ScopedValueSetter<bool> setter (opening, true);
    if (i == current)
        showHere (replacementFor (i));

    auto& window = windows[static_cast<std::size_t> (i)];
    window = std::make_unique<Window> (*this, i, loc (allWidgets()[static_cast<std::size_t> (i)].title.toStdString()));

    if (windowState.isEmpty() || ! window->restoreWindowStateFromString (windowState))
    {
        const auto here = getScreenBounds();
        const auto position = screenPosition ? *screenPosition - juce::Point<int> (120, 0) : here.getPosition() + juce::Point<int> (40, 40);
        auto bounds = juce::Rectangle<int> (juce::jmax (kMinWidth, getWidth()), juce::jmax (kMinHeight, getHeight())).withPosition (position);
        if (const auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForPoint (screenPosition.value_or (here.getCentre())))
            bounds = bounds.constrainedWithin (display->userArea.withTrimmedTop (32)); // its title bar stays within reach
        window->setBounds (bounds);
    }

    const bool plugin = services.getMusicBoxProcessor().wrapperType != juce::AudioProcessor::wrapperType_Standalone;
    if (plugin && ! nativewindows::canKeepAbove())
        window->setAlwaysOnTop (true);
    widgets[static_cast<std::size_t> (i)]->setVisible (true);
    window->setVisible (true);
    if (plugin)
        followHost();
}

void DetachableTabs::attach (int i)
{
    if (! isDetached (i))
        return;
    windows[static_cast<std::size_t> (i)].reset();
    remember();
    changed();
}

void DetachableTabs::attachAll()
{
    for (auto& window : windows)
        window.reset();
    remember();
    changed();
}

void DetachableTabs::restoreWindows()
{
    if (restored)
        return;
    restored = true;
    for (const auto& tab : services.getMusicBoxProcessor().getDetachedTabs())
        if (const int i = findWidget (tab.id); canDetach (i))
            open (i, tab.window, {});
    changed();
}

void DetachableTabs::followHost()
{
    auto* peer = getPeer();
    if (peer == nullptr)
        return;
    const bool shown = nativewindows::isShown (peer->getNativeHandle());
    for (auto& window : windows)
    {
        if (window == nullptr)
            continue;
        if (auto* windowPeer = window->getPeer())
            nativewindows::keepAbove (windowPeer->getNativeHandle(), peer->getNativeHandle());
        if (window->isVisible() != shown)
            window->setVisible (shown);
    }
}

void DetachableTabs::remember()
{
    if (opening || ! restored)
        return;
    std::vector<DetachedTab> tabs;
    for (std::size_t i = 0; i < windows.size(); ++i)
        if (windows[i] != nullptr)
            tabs.push_back ({ allWidgets()[i].id, windows[i]->getWindowStateAsString() });
    services.getMusicBoxProcessor().setDetachedTabs (std::move (tabs));
}

void DetachableTabs::changed()
{
    if (onChange)
        onChange();
}

void DetachableTabs::repaintAll()
{
    const std::function<void (juce::Component&)> repaintTree = [&repaintTree] (juce::Component& c)
    {
        c.repaint();
        for (auto* child : c.getChildren())
            repaintTree (*child);
    };
    for (auto& widget : widgets)
        if (widget->isVisible())
            repaintTree (*widget);
}

void DetachableTabs::paint (juce::Graphics& g) { g.fillAll (colours::background); }

void DetachableTabs::resized()
{
    if (isIndex (current))
        widgets[static_cast<std::size_t> (current)]->setBounds (getLocalBounds());
}

} // namespace mbox
