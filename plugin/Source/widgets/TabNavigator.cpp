#include "TabNavigator.h"

namespace mbox
{

namespace
{
    juce::Font groupFont() { return juce::Font (juce::FontOptions (15.0f, juce::Font::bold)); }
    juce::Font tabFont() { return juce::Font (juce::FontOptions (14.0f)); }
} // namespace

// ---------------------------------------------------------------------------

class TabNavigator::GroupButton final : public juce::Button
{
public:
    explicit GroupButton (const WidgetGroup& g) : juce::Button (loc (g.title.toStdString())), icon (g.icon)
    {
        setTooltip (loc (g.description.toStdString()));
    }

    int getIdealWidth() const
    {
        return 18 + 8 + juce::GlyphArrangement::getStringWidthInt (groupFont(), getButtonText()) + 26;
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f, 3.0f);
        const bool on = getToggleState();
        if (on)
        {
            g.setColour (colours::accent.withAlpha (down ? 0.32f : 0.22f));
            g.fillRoundedRectangle (r, 6.0f);
            g.setColour (colours::accent.withAlpha (0.7f));
            g.drawRoundedRectangle (r, 6.0f, 1.0f);
        }
        else if (highlighted || down)
        {
            g.setColour (colours::text.withAlpha (down ? 0.14f : 0.07f));
            g.fillRoundedRectangle (r, 6.0f);
        }

        const auto ink = on ? colours::text : (highlighted ? colours::text.withAlpha (0.85f) : colours::textDim);
        auto content = getLocalBounds().reduced (13, 0);
        drawIcon (g, icon, content.removeFromLeft (18).toFloat().withSizeKeepingCentre (18.0f, 18.0f),
                  on ? colours::accent : ink);
        content.removeFromLeft (8);
        g.setColour (ink);
        g.setFont (groupFont());
        g.drawFittedText (getButtonText(), content, juce::Justification::centredLeft, 1, 0.8f);
    }

private:
    Icon icon;
};

class TabNavigator::TabButton final : public juce::Button
{
public:
    explicit TabButton (const juce::String& title) : juce::Button (title) {}

    int getIdealWidth() const
    {
        return juce::GlyphArrangement::getStringWidthInt (tabFont(), getButtonText()) + 28;
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const bool on = getToggleState();
        auto r = getLocalBounds();
        if (on)
        {
            // The current tab opens onto the page below.
            g.setColour (colours::background);
            g.fillRect (r.withTrimmedTop (3));
            g.setColour (colours::accent);
            g.fillRect (r.removeFromTop (3).reduced (0, 0));
        }
        else if (highlighted || down)
        {
            g.setColour (colours::text.withAlpha (down ? 0.10f : 0.05f));
            g.fillRect (r.withTrimmedTop (3));
        }
        g.setColour (on ? colours::text : (highlighted ? colours::text.withAlpha (0.85f) : colours::textDim));
        g.setFont (on ? tabFont().boldened() : tabFont());
        g.drawFittedText (getButtonText(), getLocalBounds().reduced (6, 0).withTrimmedTop (2),
                          juce::Justification::centred, 1, 0.75f);
    }
};

// ---------------------------------------------------------------------------

TabNavigator::TabNavigator()
{
    const auto& groups = allWidgetGroups();
    const auto& widgets = allWidgets();

    lastTabOfGroup.assign (groups.size(), -1);
    for (int g = 0; g < static_cast<int> (groups.size()); ++g)
    {
        auto b = std::make_unique<GroupButton> (groups[static_cast<std::size_t> (g)]);
        b->onClick = [this, g] { chooseGroup (g); };
        addAndMakeVisible (*b);
        groupButtons.push_back (std::move (b));
    }
    for (int w = 0; w < static_cast<int> (widgets.size()); ++w)
    {
        auto b = std::make_unique<TabButton> (loc (widgets[static_cast<std::size_t> (w)].title.toStdString()));
        b->onClick = [this, w] { chooseTab (w); };
        addChildComponent (*b);
        tabButtons.push_back (std::move (b));

        const int g = groupOf (w);
        if (g >= 0 && lastTabOfGroup[static_cast<std::size_t> (g)] < 0)
            lastTabOfGroup[static_cast<std::size_t> (g)] = w;
    }
    refresh();
}

TabNavigator::~TabNavigator() = default;

int TabNavigator::groupOf (int widgetIndex) const
{
    const auto& widgets = allWidgets();
    if (! juce::isPositiveAndBelow (widgetIndex, static_cast<int> (widgets.size())))
        return -1;
    const auto& groups = allWidgetGroups();
    for (int g = 0; g < static_cast<int> (groups.size()); ++g)
        if (groups[static_cast<std::size_t> (g)].id == widgets[static_cast<std::size_t> (widgetIndex)].group)
            return g;
    return -1;
}

void TabNavigator::setCurrentTab (int widgetIndex)
{
    if (! juce::isPositiveAndBelow (widgetIndex, static_cast<int> (tabButtons.size())))
        return;
    current = widgetIndex;
    if (const int g = groupOf (widgetIndex); g >= 0)
        lastTabOfGroup[static_cast<std::size_t> (g)] = widgetIndex;
    refresh();
}

void TabNavigator::chooseGroup (int group)
{
    if (! juce::isPositiveAndBelow (group, static_cast<int> (lastTabOfGroup.size())))
        return;
    if (const int tab = lastTabOfGroup[static_cast<std::size_t> (group)]; tab >= 0)
        chooseTab (tab);
    else
        refresh();
}

void TabNavigator::chooseTab (int widgetIndex)
{
    setCurrentTab (widgetIndex);
    if (onTabChosen)
        onTabChosen (widgetIndex);
}

void TabNavigator::refresh()
{
    const int group = groupOf (current);
    for (int g = 0; g < static_cast<int> (groupButtons.size()); ++g)
        groupButtons[static_cast<std::size_t> (g)]->setToggleState (g == group, juce::dontSendNotification);
    for (int w = 0; w < static_cast<int> (tabButtons.size()); ++w)
    {
        auto& b = *tabButtons[static_cast<std::size_t> (w)];
        b.setVisible (groupOf (w) == group);
        b.setToggleState (w == current, juce::dontSendNotification);
    }
    resized();
    repaint();
}

void TabNavigator::resized()
{
    auto area = getLocalBounds();

    auto groupRow = area.removeFromTop (kGroupRowHeight).reduced (12, 0);
    int wanted = 0;
    for (auto& b : groupButtons)
        wanted += b->getIdealWidth() + 4;
    // In a narrow window the groups share the width.
    const float scale = wanted > groupRow.getWidth() ? static_cast<float> (groupRow.getWidth()) / static_cast<float> (wanted) : 1.0f;
    for (auto& b : groupButtons)
    {
        b->setBounds (groupRow.removeFromLeft (juce::roundToInt (static_cast<float> (b->getIdealWidth()) * scale)));
        groupRow.removeFromLeft (4);
    }

    auto tabRow = area.removeFromTop (kTabRowHeight).withTrimmedLeft (12).withTrimmedRight (tabRowInset);
    int tabsWidth = 0;
    for (auto& b : tabButtons)
        tabsWidth += b->isVisible() ? b->getIdealWidth() : 0;
    const float tabScale = tabsWidth > tabRow.getWidth() ? static_cast<float> (tabRow.getWidth()) / static_cast<float> (tabsWidth) : 1.0f;
    for (auto& b : tabButtons)
        if (b->isVisible())
            b->setBounds (tabRow.removeFromLeft (static_cast<int> (static_cast<float> (b->getIdealWidth()) * tabScale)));
}

void TabNavigator::paint (juce::Graphics& g)
{
    // Strip of the tabs, the current one opening onto the page.
    const auto strip = getLocalBounds().withTrimmedTop (kGroupRowHeight);
    g.setColour (colours::panel);
    g.fillRect (strip);
    g.setColour (colours::dim.withAlpha (0.6f));
    g.fillRect (strip.withHeight (1));
}

} // namespace mbox
