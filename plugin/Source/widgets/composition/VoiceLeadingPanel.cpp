#include "VoiceLeadingPanel.h"

namespace mbox::composition
{

namespace
{
    const juce::Colour background { 0xff1d2027 };
    const juce::Colour text       { 0xffe6e6e6 };
    const juce::Colour textDim    { 0xff8a8f99 };
    const juce::Colour good       { 0xff81c784 };

    constexpr float kHeaderHeight = static_cast<float> (VoiceLeadingPanel::kCollapsedHeight);
    constexpr float kPad = 6.0f;
    constexpr float kIndent = 18.0f;

    juce::String where (const theory::VoiceLeadingIssue& issue)
    {
        const int first = issue.chord + 1;
        return issue.transition ? juce::String::fromUTF8 ("Accords ") + juce::String (first) + juce::String::fromUTF8 (" \xe2\x86\x92 ") + juce::String (first + 1)
                                : juce::String::fromUTF8 ("Accord ") + juce::String (first);
    }
} // namespace

/** The scrolling list of issues; rows have the height of their wrapped text. */
class VoiceLeadingPanel::List final : public juce::Component
{
public:
    explicit List (VoiceLeadingPanel& p) : panel (p) {}

    void layoutRows (int width)
    {
        rows.clear();
        float y = 0.0f;
        const float textWidth = juce::jmax (50.0f, static_cast<float> (width) - kIndent - kPad);
        for (std::size_t i = 0; i < panel.issues.size(); ++i)
        {
            const auto& issue = panel.issues[i];
            const auto location = i < panel.locations.size() && panel.locations[i].isNotEmpty() ? panel.locations[i] : where (issue);
            Row row;
            row.heading.append (location + juce::String::fromUTF8 (" \xc2\xb7 "), juce::FontOptions (13.0f), textDim);
            row.heading.append (juce::String::fromUTF8 (issue.title.c_str()), juce::FontOptions (13.0f, juce::Font::bold),
                                voiceLeadingColours::of (issue.severity));
            row.heading.append (juce::String::fromUTF8 (" \xe2\x80\x94 ") + juce::String::fromUTF8 (issue.detail.c_str()),
                                juce::FontOptions (13.0f), text);
            row.headingLayout.createLayout (row.heading, textWidth);

            row.body.append (juce::String::fromUTF8 (issue.explanation.c_str()), juce::FontOptions (12.0f), textDim);
            row.bodyLayout.createLayout (row.body, textWidth);

            row.top = y;
            row.height = kPad + row.headingLayout.getHeight() + 2.0f + row.bodyLayout.getHeight() + kPad;
            y += row.height;
            rows.push_back (std::move (row));
        }
        setSize (width, juce::jmax (1, static_cast<int> (std::ceil (y))));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const float width = static_cast<float> (getWidth());
        for (std::size_t i = 0; i < rows.size(); ++i)
        {
            const auto& row = rows[i];
            const auto& issue = panel.issues[i];
            const auto box = juce::Rectangle<float> (0.0f, row.top, width, row.height);

            if (static_cast<int> (i) == panel.highlighted || static_cast<int> (i) == hovered)
            {
                g.setColour (juce::Colours::white.withAlpha (static_cast<int> (i) == panel.highlighted ? 0.08f : 0.04f));
                g.fillRoundedRectangle (box.reduced (2.0f, 1.0f), 4.0f);
            }

            g.setColour (voiceLeadingColours::of (issue.severity));
            g.fillEllipse (6.0f, row.top + kPad + 4.0f, 7.0f, 7.0f);

            row.headingLayout.draw (g, { kIndent, row.top + kPad, width - kIndent - kPad, row.headingLayout.getHeight() });
            row.bodyLayout.draw (g, { kIndent, row.top + kPad + row.headingLayout.getHeight() + 2.0f,
                                      width - kIndent - kPad, row.bodyLayout.getHeight() });

            if (i + 1 < rows.size())
            {
                g.setColour (juce::Colours::white.withAlpha (0.06f));
                g.fillRect (kIndent, row.top + row.height - 0.5f, width - kIndent - kPad, 1.0f);
            }
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHovered (rowAt (e.position.y)); }
    void mouseExit (const juce::MouseEvent&) override   { setHovered (-1); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const int row = rowAt (e.position.y); row >= 0 && panel.onIssueClicked)
            panel.onIssueClicked (row);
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
        if (row != hovered)
        {
            hovered = row;
            setMouseCursor (row >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }

    VoiceLeadingPanel& panel;
    std::vector<Row> rows;
    int hovered = -1;
};

// ---------------------------------------------------------------------------

VoiceLeadingPanel::VoiceLeadingPanel() : list (std::make_unique<List> (*this))
{
    viewport.setViewedComponent (list.get(), false);
    viewport.setScrollBarsShown (true, false);
    addChildComponent (viewport);
    expandButton.onClick = [this]
    {
        expanded = ! expanded;
        expandButton.setButtonText (expanded ? juce::String::fromUTF8 ("Réduire") : juce::String ("Tout voir"));
        viewport.setVisible (expanded);
        repaint();
        if (onExpandedChanged)
            onExpandedChanged();
    };
    addChildComponent (expandButton);
}

VoiceLeadingPanel::~VoiceLeadingPanel() = default;

void VoiceLeadingPanel::setIssues (std::vector<theory::VoiceLeadingIssue> newIssues, int numChords, std::vector<juce::String> newLocations)
{
    issues = std::move (newIssues);
    locations = std::move (newLocations);
    chordCount = numChords;
    expandButton.setVisible (! issues.empty() || expanded);
    highlighted = -1;
    list->layoutRows (viewport.getMaximumVisibleWidth());
    repaint();
}

void VoiceLeadingPanel::setHighlightedIssue (int index)
{
    if (index != highlighted)
    {
        highlighted = index;
        list->repaint();
    }
}

void VoiceLeadingPanel::paint (juce::Graphics& g)
{
    g.setColour (background);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);

    int errors = 0, warnings = 0;
    for (const auto& issue : issues)
        (issue.severity == theory::VoiceLeadingSeverity::error ? errors : warnings)++;

    auto header = getLocalBounds().toFloat().removeFromTop (kHeaderHeight).reduced (8.0f, 0.0f);
    if (expandButton.isVisible())
        header.setRight (static_cast<float> (expandButton.getX()) - 6.0f);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));

    if (chordCount < 2 && issues.empty())
    {
        g.setColour (textDim);
        g.drawText (juce::String::fromUTF8 ("Conduite des voix : ajoute au moins deux accords pour la vérifier."), header, juce::Justification::centredLeft);
        return;
    }
    if (issues.empty())
    {
        g.setColour (good);
        g.drawText (juce::String::fromUTF8 ("Conduite des voix : aucune faute détectée."), header, juce::Justification::centredLeft);
        return;
    }

    juce::AttributedString summary;
    summary.append (juce::String::fromUTF8 ("Conduite des voix : "), juce::FontOptions (13.0f, juce::Font::bold), text);
    auto plural = [] (int n, const char* word) { return juce::String (n) + " " + juce::String::fromUTF8 (word) + (n > 1 ? "s" : ""); };
    if (errors > 0)
        summary.append (plural (errors, "faute"), juce::FontOptions (13.0f, juce::Font::bold), voiceLeadingColours::error);
    if (errors > 0 && warnings > 0)
        summary.append (juce::String::fromUTF8 (" \xc2\xb7 "), juce::FontOptions (13.0f), textDim);
    if (warnings > 0)
        summary.append (plural (warnings, "avertissement"), juce::FontOptions (13.0f, juce::Font::bold), voiceLeadingColours::warning);
    if (expanded)
    {
        summary.append (juce::String::fromUTF8 ("   (clic = sélectionner l'accord)"), juce::FontOptions (12.0f), textDim);
    }
    else
    {
        const auto& first = issues.front();
        const auto location = ! locations.empty() && locations.front().isNotEmpty() ? locations.front() : where (first);
        summary.append ("   " + location + " : " + juce::String::fromUTF8 (first.title.c_str()), juce::FontOptions (12.5f), textDim);
    }
    summary.setWordWrap (juce::AttributedString::none);
    summary.setJustification (juce::Justification::centredLeft);
    const juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (header.toNearestInt()); // a long summary must not run under the button
    summary.draw (g, header);
}

void VoiceLeadingPanel::resized()
{
    auto area = getLocalBounds();
    expandButton.setBounds (area.removeFromTop (static_cast<int> (kHeaderHeight)).removeFromRight (84).reduced (4));
    viewport.setBounds (area.reduced (2, 0).withTrimmedBottom (2));
    list->layoutRows (viewport.getMaximumVisibleWidth());
}

} // namespace mbox::composition
