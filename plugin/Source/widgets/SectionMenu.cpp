#include "SectionMenu.h"

#include "Widget.h"

namespace mbox
{

namespace
{
    constexpr int kHeaderHeight = 30, kPadding = 8, kScrollBar = 7;
    constexpr int kMinBody = 170; // below that, the whole menu scrolls
} // namespace

class SectionMenu::Header final : public juce::Button
{
public:
    Header (Icon i, const juce::String& title) : juce::Button (title), icon (i) {}

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        const bool isOpen = getToggleState();
        g.setColour (isOpen ? colours::accent.withAlpha (0.22f)
                            : colours::text.withAlpha (down ? 0.12f : highlighted ? 0.06f : 0.0f));
        g.fillAll();
        g.setColour (colours::dim.withAlpha (0.6f));
        g.fillRect (getLocalBounds().removeFromBottom (1));

        const auto ink = isOpen ? colours::accent : colours::text;
        auto area = getLocalBounds().reduced (kPadding + 2, 0);
        drawIcon (g, icon, area.removeFromLeft (16).toFloat().withSizeKeepingCentre (16.0f, 16.0f), ink);
        area.removeFromLeft (9);
        const auto arrow = area.removeFromRight (12).toFloat().withSizeKeepingCentre (8.0f, 8.0f);
        juce::Path chevron;
        chevron.startNewSubPath (0.0f, 0.0f);
        chevron.lineTo (4.0f, 4.0f);
        chevron.lineTo (0.0f, 8.0f);
        if (isOpen)
            chevron.applyTransform (juce::AffineTransform::rotation (juce::MathConstants<float>::halfPi, 2.0f, 4.0f));
        g.setColour (ink.withAlpha (0.8f));
        g.strokePath (chevron, juce::PathStrokeType (1.5f), juce::AffineTransform::translation (arrow.getX() + 2.0f, arrow.getY()));

        g.setColour (ink);
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.drawFittedText (getButtonText(), area.withTrimmedRight (6), juce::Justification::centredLeft, 1, 0.8f);
    }

private:
    Icon icon;
};

SectionMenu::SectionMenu()
{
    columnView.setViewedComponent (&column, false);
    columnView.setScrollBarsShown (true, false);
    columnView.setScrollBarThickness (kScrollBar);
    addAndMakeVisible (columnView);
    bodyView.setScrollBarsShown (true, false);
    bodyView.setScrollBarThickness (kScrollBar);
    column.addChildComponent (bodyView);
}

SectionMenu::~SectionMenu()
{
    onOpenChanged = nullptr;
    bodyView.setViewedComponent (nullptr, false);
}

int SectionMenu::addSection (Icon icon, const juce::String& title, const juce::String& tooltip, juce::Component& content, HeightForWidth height)
{
    const int index = static_cast<int> (sections.size());
    auto header = std::make_unique<Header> (icon, title);
    header->setTooltip (tooltip);
    header->onClick = [this, index] { open (index == openSection ? -1 : index); };
    column.addAndMakeVisible (*header);
    sections.push_back ({ std::move (header), &content, std::move (height) });
    if (index == 0)
        open (0);
    return index;
}

void SectionMenu::setTitle (int section, const juce::String& title)
{
    sections[static_cast<std::size_t> (section)].header->setButtonText (title);
}

void SectionMenu::setSectionVisible (int section, bool shouldShow)
{
    auto& header = *sections[static_cast<std::size_t> (section)].header;
    if (header.isVisible() == shouldShow)
        return;
    header.setVisible (shouldShow);
    if (! shouldShow && section == openSection)
        open (-1);
    layout();
}

void SectionMenu::open (int section)
{
    if (section == openSection)
        return;
    openSection = section;
    for (std::size_t i = 0; i < sections.size(); ++i)
        sections[i].header->setToggleState (static_cast<int> (i) == section, juce::dontSendNotification);

    auto* content = section >= 0 ? sections[static_cast<std::size_t> (section)].content : nullptr;
    bodyView.setViewedComponent (content, false);
    if (content != nullptr)
        content->setVisible (true);
    bodyView.setVisible (content != nullptr);
    bodyView.setViewPosition (0, 0);
    if (onOpenChanged)
        onOpenChanged(); // may refresh the content, so its height
    layout();

    // Low window: bring the opened section into view.
    if (section >= 0)
        columnView.setViewPosition (0, sections[static_cast<std::size_t> (section)].header->getY());
}

void SectionMenu::contentChanged() { layout(); }

void SectionMenu::layout()
{
    if (getWidth() <= 0 || getHeight() <= 0)
        return;

    int titles = 0;
    for (const auto& s : sections)
        titles += s.header->isVisible() ? kHeaderHeight : 0;

    const auto* current = openSection >= 0 ? &sections[static_cast<std::size_t> (openSection)] : nullptr;
    // The room of the scroll bar is always kept, so that the content does not change width when it appears.
    const int contentWidth = juce::jmax (40, getWidth() - 2 * kPadding - kScrollBar);
    const int wanted = current != nullptr ? current->heightForWidth (contentWidth) : 0;
    const int body = current != nullptr ? juce::jmin (wanted + 2 * kPadding, juce::jmax (kMinBody, getHeight() - titles)) : 0;

    column.setSize (getWidth(), juce::jmax (getHeight(), titles + body));
    auto area = column.getLocalBounds();
    for (const auto& s : sections)
    {
        if (! s.header->isVisible())
            continue;
        s.header->setBounds (area.removeFromTop (kHeaderHeight));
        if (&s == current)
        {
            bodyView.setBounds (area.removeFromTop (body).withTrimmedLeft (kPadding).reduced (0, kPadding));
            s.content->setSize (contentWidth, wanted);
        }
    }
}

void SectionMenu::paint (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillAll();
}

void SectionMenu::resized()
{
    columnView.setBounds (getLocalBounds());
    layout();
}

void drawSectionText (juce::Graphics& g, const juce::String& text, juce::Rectangle<int> area)
{
    const auto lines = juce::StringArray::fromLines (text);
    if (lines.size() < 2)
    {
        g.drawFittedText (text, area, juce::Justification::topLeft, 2, 0.75f);
        return;
    }
    for (const auto& line : lines)
        g.drawFittedText (line, area.removeFromTop (14), juce::Justification::centredLeft, 1, 0.7f);
}

} // namespace mbox
