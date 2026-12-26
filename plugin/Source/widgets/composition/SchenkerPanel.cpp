#include "SchenkerPanel.h"

#include "../../state/Localisation.h"

namespace mbox::composition
{

namespace
{
    const juce::Colour background { 0xff1d2027 };
    const juce::Colour text       { 0xffe6e6e6 };
    const juce::Colour textDim    { 0xff8a8f99 };

    constexpr float kHeaderHeight = 22.0f;
    constexpr float kPad = 5.0f;
    constexpr float kIndent = 18.0f;
} // namespace

/** The scrolling list of entries; rows have the height of their wrapped text. */
class SchenkerPanel::List final : public juce::Component
{
public:
    explicit List (SchenkerPanel& p) : panel (p) {}

    void layoutRows (int width)
    {
        rows.clear();
        float y = 0.0f;
        const float textWidth = juce::jmax (50.0f, static_cast<float> (width) - kIndent - kPad);
        for (const auto& entry : panel.entries)
        {
            Row row;
            row.heading.append (entry.title, juce::FontOptions (13.0f, juce::Font::bold), entry.colour);
            if (entry.detail.isNotEmpty())
                row.heading.append (juce::String::fromUTF8 (" \xe2\x80\x94 ") + entry.detail, juce::FontOptions (13.0f), text);
            row.headingLayout.createLayout (row.heading, textWidth);
            if (entry.body.isNotEmpty())
            {
                row.body.append (entry.body, juce::FontOptions (12.0f), textDim);
                row.bodyLayout.createLayout (row.body, textWidth);
            }
            row.top = y;
            row.height = kPad + row.headingLayout.getHeight() + (entry.body.isNotEmpty() ? 2.0f + row.bodyLayout.getHeight() : 0.0f) + kPad;
            y += row.height;
            rows.push_back (std::move (row));
        }
        setSize (width, juce::jmax (1, static_cast<int> (std::ceil (y))));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float width = static_cast<float> (getWidth());
        for (std::size_t i = 0; i < rows.size() && i < panel.entries.size(); ++i)
        {
            const auto& row = rows[i];
            const auto& entry = panel.entries[i];
            if (static_cast<int> (i) == hovered && entry.chord >= 0)
            {
                g.setColour (juce::Colours::white.withAlpha (0.05f));
                g.fillRoundedRectangle (juce::Rectangle<float> (0.0f, row.top, width, row.height).reduced (2.0f, 1.0f), 4.0f);
            }
            g.setColour (entry.colour);
            g.fillEllipse (6.0f, row.top + kPad + 4.0f, 7.0f, 7.0f);
            row.headingLayout.draw (g, { kIndent, row.top + kPad, width - kIndent - kPad, row.headingLayout.getHeight() });
            if (entry.body.isNotEmpty())
                row.bodyLayout.draw (g, { kIndent, row.top + kPad + row.headingLayout.getHeight() + 2.0f,
                                          width - kIndent - kPad, row.bodyLayout.getHeight() });
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHovered (rowAt (e.position.y)); }
    void mouseExit (const juce::MouseEvent&) override   { setHovered (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const int row = rowAt (e.position.y);
        if (row >= 0 && panel.entries[static_cast<std::size_t> (row)].chord >= 0 && panel.onChordClicked)
            panel.onChordClicked (panel.entries[static_cast<std::size_t> (row)].chord);
    }

private:
    struct Row
    {
        juce::AttributedString heading, body;
        juce::TextLayout headingLayout, bodyLayout;
        float top = 0.0f, height = 0.0f;
    };

    int rowAt (float y) const
    {
        for (std::size_t i = 0; i < rows.size(); ++i)
            if (y >= rows[i].top && y < rows[i].top + rows[i].height)
                return static_cast<int> (i);
        return -1;
    }

    void setHovered (int row)
    {
        if (row == hovered)
            return;
        hovered = row;
        const bool clickable = row >= 0 && panel.entries[static_cast<std::size_t> (row)].chord >= 0;
        setMouseCursor (clickable ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }

    SchenkerPanel& panel;
    std::vector<Row> rows;
    int hovered = -1;
};

// ---------------------------------------------------------------------------

SchenkerPanel::SchenkerPanel() : list (std::make_unique<List> (*this))
{
    viewport.setViewedComponent (list.get(), false);
    viewport.setScrollBarsShown (true, false);
    addAndMakeVisible (viewport);
}

SchenkerPanel::~SchenkerPanel() = default;

void SchenkerPanel::setContent (juce::String newSummary, juce::Colour newSummaryColour, std::vector<Entry> newEntries)
{
    summary = std::move (newSummary);
    summaryColour = newSummaryColour;
    entries = std::move (newEntries);
    list->layoutRows (viewport.getMaximumVisibleWidth());
    repaint();
}

void SchenkerPanel::paint (juce::Graphics& g)
{
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

    juce::AttributedString header;
    header.append (loc ("Analyse schenkérienne : "), juce::FontOptions (13.0f, juce::Font::bold), text);
    header.append (summary, juce::FontOptions (13.0f, juce::Font::bold), summaryColour);
    header.setJustification (juce::Justification::centredLeft);
    header.setWordWrap (juce::AttributedString::none);
    header.draw (g, getLocalBounds().toFloat().removeFromTop (kHeaderHeight).reduced (8.0f, 0.0f));
}

void SchenkerPanel::resized()
{
    auto area = getLocalBounds();
    area.removeFromTop (static_cast<int> (kHeaderHeight));
    viewport.setBounds (area.reduced (2, 0).withTrimmedBottom (2));
    list->layoutRows (viewport.getMaximumVisibleWidth());
}

} // namespace mbox::composition
