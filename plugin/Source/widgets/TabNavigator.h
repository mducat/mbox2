#pragma once

#include "WidgetRegistry.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <memory>
#include <vector>

namespace mbox
{

/**
    Two-level navigation of the editor: a row of groups (allWidgetGroups():
    Composer, Harmonie...) with their icons, and under it the tabs of the
    chosen group (allWidgets()).

    It only shows and chooses: the widgets are in the editor's DetachableTabs,
    and setCurrentTab() follows it. Each group remembers its last tab: choosing
    a group again comes back to it. The tabs in a window of their own are marked;
    a tab dragged out of the bar asks for one.
*/
class TabNavigator final : public juce::Component
{
public:
    TabNavigator();
    ~TabNavigator() override;

    static constexpr int kGroupRowHeight = 34;
    static constexpr int kTabRowHeight = 28;
    static constexpr int kHeight = kGroupRowHeight + kTabRowHeight;

    /** Shows `widgetIndex` (index in allWidgets()) as the current tab, without calling onTabChosen. */
    void setCurrentTab (int widgetIndex);
    int getCurrentTab() const noexcept { return current; }

    /** Room kept free at the right of the row of tabs, for a control of the editor. */
    void setTabRowInset (int width) { tabRowInset = width; resized(); }

    /** A tab was chosen with the mouse (or by choosing its group). */
    std::function<void (int widgetIndex)> onTabChosen;

    /** The tabs that are in a window of their own: choosing one does not change the current tab. */
    void setDetachedTabs (const std::vector<int>& widgetIndices);
    /** Right click on a tab. */
    std::function<void (int widgetIndex, juce::Component& button)> onTabMenu;
    /** A tab was dropped out of the bar, if canDragOut allows it. */
    std::function<void (int widgetIndex, juce::Point<int> screenPosition)> onTabDraggedOut;
    std::function<bool (int widgetIndex)> canDragOut;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    class GroupButton;
    class TabButton;

    void chooseGroup (int group);
    void chooseTab (int widgetIndex);
    void refresh();
    int groupOf (int widgetIndex) const;
    bool isDetached (int widgetIndex) const;

    std::vector<std::unique_ptr<GroupButton>> groupButtons;
    std::vector<std::unique_ptr<TabButton>> tabButtons; // one per widget; only the current group's are visible
    std::vector<int> lastTabOfGroup;
    int current = 0;
    int shownGroup = 0; // the current tab's, unless every tab of the group chosen is detached
    int tabRowInset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TabNavigator)
};

} // namespace mbox
