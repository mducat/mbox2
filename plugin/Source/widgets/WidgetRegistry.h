#pragma once

#include "Toolbar.h"
#include "Widget.h"

#include <functional>
#include <memory>
#include <vector>

namespace mbox
{

/** A family of tabs: the first level of the editor's navigation ("Composer", "Harmonie"...). */
struct WidgetGroup
{
    juce::String id;    // stable identifier ("compose")
    juce::String title; // in French
    Icon icon;
    juce::String description; // tooltip
};

struct WidgetInfo
{
    juce::String id;     // stable identifier, saved with the editor layout ("circle-of-fifths")
    juce::String title;  // tab title, in French ("Cercle des quintes")
    juce::String group;  // WidgetGroup::id
    std::function<std::unique_ptr<Widget> (AppState&)> create;
};

/** The groups of tabs, in order. */
const std::vector<WidgetGroup>& allWidgetGroups();

/** Every widget of the editor, in tab order (grouped: the widgets of a group follow each other). */
const std::vector<WidgetInfo>& allWidgets();

/** Index in allWidgets() of the widget with this id, -1 if none. */
int findWidget (const juce::String& id);

/**
    Ids of the widgets in the order of the tabs before they were grouped:
    projects saved then stored the tab's index in that order.
*/
const juce::StringArray& legacyWidgetOrder();

} // namespace mbox
