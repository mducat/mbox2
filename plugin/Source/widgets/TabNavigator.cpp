#include "TabNavigator.h"

#include <algorithm>
#include <utility>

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
    TabButton (TabNavigator& n, int widgetIndex, const juce::String& title) : juce::Button (title), navigator (n), index (widgetIndex)
    {
        setDetached (false);
    }

    int getIdealWidth() const
    {
        return juce::GlyphArrangement::getStringWidthInt (tabFont(), getButtonText()) + 28 + (detached ? kMarkWidth : 0);
    }

    bool isDetached() const noexcept { return detached; }
    void setDetached (bool shouldBeDetached)
    {
        detached = shouldBeDetached;
        setTooltip (detached ? loc ("Onglet dans sa propre fenêtre\nClic : la montrer  ·  Clic droit : le remettre ici")
                             : loc ("Clic droit, ou glisser hors de la barre : ouvrir dans sa propre fenêtre"));
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (navigator.onTabMenu)
                navigator.onTabMenu (index, *this);
            return;
        }
        juce::Button::mouseDown (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
            return;
        juce::Button::mouseDrag (e);
        const bool out = ! navigator.getLocalBounds().expanded (10).contains (e.getEventRelativeTo (&navigator).getPosition())
                      && navigator.canDragOut && navigator.canDragOut (index);
        if (out != draggedOut)
        {
            draggedOut = out;
            setMouseCursor (out ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        juce::Button::mouseUp (e);
        if (! std::exchange (draggedOut, false))
            return;
        setMouseCursor (juce::MouseCursor::NormalCursor);
        repaint();
        if (navigator.onTabDraggedOut)
            navigator.onTabDraggedOut (index, e.getScreenPosition());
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
        if (draggedOut)
        {
            g.setColour (colours::accent);
            g.drawRect (getLocalBounds().withTrimmedTop (3), 1);
        }
        g.setColour (on ? colours::text : (highlighted ? colours::text.withAlpha (0.85f) : colours::textDim));
        g.setFont (on ? tabFont().boldened() : tabFont());
        auto content = getLocalBounds().reduced (6, 0).withTrimmedTop (2);
        if (detached)
        {
            // A window leaving its corner.
            const auto mark = content.removeFromRight (kMarkWidth).toFloat().withSizeKeepingCentre (10.0f, 10.0f);
            juce::Path p;
            p.startNewSubPath (mark.getX() + 4.0f, mark.getY() + 1.0f);
            p.lineTo (mark.getX(), mark.getY() + 1.0f);
            p.lineTo (mark.getX(), mark.getBottom());
            p.lineTo (mark.getRight() - 1.0f, mark.getBottom());
            p.lineTo (mark.getRight() - 1.0f, mark.getBottom() - 4.0f);
            p.startNewSubPath (mark.getX() + 4.0f, mark.getBottom() - 4.0f);
            p.lineTo (mark.getRight(), mark.getY());
            p.startNewSubPath (mark.getRight() - 4.0f, mark.getY());
            p.lineTo (mark.getRight(), mark.getY());
            p.lineTo (mark.getRight(), mark.getY() + 4.0f);
            g.setColour (colours::accent);
            g.strokePath (p, juce::PathStrokeType (1.3f));
            g.setColour (highlighted ? colours::text.withAlpha (0.85f) : colours::textDim);
        }
        g.drawFittedText (getButtonText(), content, juce::Justification::centred, 1, 0.75f);
    }

private:
    static constexpr int kMarkWidth = 16;

    TabNavigator& navigator;
    const int index;
    bool detached = false, draggedOut = false;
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
        auto b = std::make_unique<TabButton> (*this, w, loc (widgets[static_cast<std::size_t> (w)].title.toStdString()));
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
    {
        lastTabOfGroup[static_cast<std::size_t> (g)] = widgetIndex;
        shownGroup = g;
    }
    refresh();
}

void TabNavigator::chooseGroup (int group)
{
    if (! juce::isPositiveAndBelow (group, static_cast<int> (lastTabOfGroup.size())))
        return;
    int tab = lastTabOfGroup[static_cast<std::size_t> (group)];
    for (int w = 0; w < static_cast<int> (tabButtons.size()) && (tab < 0 || isDetached (tab)); ++w)
        if (groupOf (w) == group && ! isDetached (w))
            tab = w;
    if (tab >= 0 && ! isDetached (tab))
    {
        chooseTab (tab);
        return;
    }
    shownGroup = group; // its tabs all have their own window: only show them
    refresh();
}

void TabNavigator::chooseTab (int widgetIndex)
{
    if (! isDetached (widgetIndex))
        setCurrentTab (widgetIndex);
    else
        refresh();
    if (onTabChosen)
        onTabChosen (widgetIndex);
}

bool TabNavigator::isDetached (int widgetIndex) const { return tabButtons[static_cast<std::size_t> (widgetIndex)]->isDetached(); }

void TabNavigator::setDetachedTabs (const std::vector<int>& widgetIndices)
{
    for (int w = 0; w < static_cast<int> (tabButtons.size()); ++w)
    {
        const bool detached = std::find (widgetIndices.begin(), widgetIndices.end(), w) != widgetIndices.end();
        if (auto& b = *tabButtons[static_cast<std::size_t> (w)]; b.isDetached() != detached)
            b.setDetached (detached);
    }
    refresh();
}

void TabNavigator::refresh()
{
    const int group = shownGroup;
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
