#pragma once

#include "Toolbar.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace mbox
{

/**
    Side menu made of titled sections, one open at a time: clicking a title
    opens its section and closes the other one, clicking it again closes it.

    The titles always stay in view: the open section takes the height that is
    left and scrolls when its content is taller. In a window too low even for
    that, the whole menu scrolls.

    The contents belong to the owner. Each one says how tall it wants to be for
    a given width; the owner calls contentChanged() when that height changes.
*/
class SectionMenu final : public juce::Component
{
public:
    using HeightForWidth = std::function<int (int width)>;

    SectionMenu();
    ~SectionMenu() override;

    /** Adds a section at the end and returns its index. The first one added is open. */
    int addSection (Icon, const juce::String& title, const juce::String& tooltip, juce::Component& content, HeightForWidth);

    void setTitle (int section, const juce::String&);

    /** A hidden section has no title in the menu; hiding the open one closes it. */
    void setSectionVisible (int section, bool);

    /** Opens a section (-1: closes the open one). Calls onOpenChanged when it changes. */
    void open (int section);
    int getOpenSection() const noexcept { return openSection; }

    /** The open content wants another height. */
    void contentChanged();

    std::function<void()> onOpenChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Header;
    struct Section
    {
        std::unique_ptr<Header> header;
        juce::Component* content;
        HeightForWidth heightForWidth;
    };

    void layout();

    std::vector<Section> sections;
    int openSection = -1;
    juce::Component column;             // the titles and the open section
    juce::Viewport columnView, bodyView; // whole menu (low windows), open section

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SectionMenu)
};

/** Help text at the top of a section, in the current font: each line of the text stays on
    one line, squeezed if the menu is narrow. A text without line breaks may wrap. */
void drawSectionText (juce::Graphics&, const juce::String& text, juce::Rectangle<int> area);

/** Section content made of plain controls: the owner adds them and places them in onLayout. */
class ControlsPane final : public juce::Component
{
public:
    std::function<void (juce::Rectangle<int>)> onLayout;
    void resized() override { if (onLayout) onLayout (getLocalBounds()); }
};

} // namespace mbox
