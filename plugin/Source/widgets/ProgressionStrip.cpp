#include "ProgressionStrip.h"
#include "Widget.h"

namespace mbox
{

namespace
{
    constexpr int kChipWidth = 70;
    constexpr int kChipGap   = 6;
    constexpr int kZoneRow   = 18;
    constexpr int kMaxChipHeight = 52;
    const juce::Colour kPivot { 0xffffd54f };
} // namespace

ProgressionStrip::ProgressionStrip (AppState& s) : state (s)
{
    clearButton.setButtonText ("Effacer");
    clearButton.onClick = [this] { state.clearProgression(); };
    addAndMakeVisible (clearButton);
    setTooltip (juce::String::fromUTF8 ("Clic : sélectionner un accord  -  Clic droit : le retirer"));
}

void ProgressionStrip::refresh()
{
    hovered = -1;
    repaint();
}

void ProgressionStrip::setAnalysis (std::vector<KeyZone> newZones, std::vector<ChipStyle> chips)
{
    zones = std::move (newZones);
    chipStyles = std::move (chips);
    setTooltip (juce::String::fromUTF8 (showsZones()
        ? "Clic : sélectionner un accord  -  Clic droit : le retirer  -  Clic sur une tonalité : y recentrer la carte\nCadre doré : accord pivot (dans les deux tonalités)"
        : "Clic : sélectionner un accord  -  Clic droit : le retirer"));
    resized();
    repaint();
}

void ProgressionStrip::resized()
{
    auto area = getLocalBounds().reduced (10, 6);
    clearButton.setBounds (area.removeFromRight (72).withSizeKeepingCentre (72, 26));
    area.removeFromRight (kChipGap);

    if (showsZones())
    {
        zonesArea = area.removeFromTop (kZoneRow);
        area.removeFromTop (4);
    }
    else
    {
        zonesArea = {};
    }
    chipsArea = area.getHeight() > kMaxChipHeight ? area.withSizeKeepingCentre (area.getWidth(), kMaxChipHeight) : area;
}

juce::Rectangle<int> ProgressionStrip::chipBounds (int index) const
{
    return { chipsArea.getX() + index * (kChipWidth + kChipGap), chipsArea.getY(), kChipWidth, chipsArea.getHeight() };
}

juce::Rectangle<int> ProgressionStrip::zoneBounds (const KeyZone& z) const
{
    const int left = chipBounds (z.first).getX() - 2, right = chipBounds (z.last).getRight() + 2;
    return { left, zonesArea.getY(), juce::jmin (right, chipsArea.getRight()) - left, zonesArea.getHeight() };
}

int ProgressionStrip::zoneAt (juce::Point<int> p) const
{
    if (! showsZones())
        return -1;
    for (int i = 0; i < static_cast<int> (zones.size()); ++i)
        if (zoneBounds (zones[(std::size_t) i]).contains (p))
            return i;
    return -1;
}

int ProgressionStrip::chipAt (juce::Point<int> p) const
{
    const int count = static_cast<int> (state.getProgression().size());
    for (int i = 0; i < count; ++i)
        if (chipBounds (i).contains (p))
            return i;
    return -1;
}

void ProgressionStrip::mouseUp (const juce::MouseEvent& e)
{
    if (const int z = zoneAt (e.getPosition()); z >= 0)
    {
        if (onZoneClicked)
            onZoneClicked (z);
        return;
    }

    const int i = chipAt (e.getPosition());
    if (i < 0)
        return;

    if (e.mods.isPopupMenu())
        state.removeChord (i);
    else
        state.setSelectedChordIndex (i == state.getSelectedChordIndex() ? -1 : i);
}

void ProgressionStrip::mouseMove (const juce::MouseEvent& e)
{
    if (const int i = chipAt (e.getPosition()); i != hovered)
    {
        hovered = i;
        repaint();
    }
}

void ProgressionStrip::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void ProgressionStrip::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);

    const auto& chords = state.getProgression();
    if (chords.empty())
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (juce::String::fromUTF8 ("Cliquez sur des accords de la carte pour construire une progression"),
                    chipsArea, juce::Justification::centredLeft);
        return;
    }

    // Key bands above the chips.
    if (showsZones())
    {
        for (const auto& z : zones)
        {
            const auto r = zoneBounds (z);
            if (r.getWidth() <= 4)
                continue;
            g.setColour (z.colour.withAlpha (0.22f));
            g.fillRoundedRectangle (r.toFloat(), 5.0f);
            g.setColour (z.colour);
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawFittedText (z.label, r.reduced (6, 0), juce::Justification::centredLeft, 1, 0.7f);
        }
    }

    for (int i = 0; i < static_cast<int> (chords.size()); ++i)
    {
        const auto r = chipBounds (i);
        if (r.getRight() > chipsArea.getRight())
        {
            g.setColour (colours::textDim);
            g.drawText ("...", r.withWidth (20), juce::Justification::centred);
            break;
        }

        const auto& c = chords[static_cast<std::size_t> (i)];
        const auto* style = static_cast<std::size_t> (i) < chipStyles.size() ? &chipStyles[static_cast<std::size_t> (i)] : nullptr;
        const auto colour = style != nullptr ? style->colour : (chipColour ? chipColour (c) : colours::accent);
        const bool selected = i == state.getSelectedChordIndex();

        g.setColour (selected ? colour : (i == hovered ? colour.withAlpha (0.25f) : colours::background));
        g.fillRoundedRectangle (r.toFloat().reduced (0.5f), 6.0f);
        const bool pivot = style != nullptr && style->pivot;
        g.setColour (pivot ? kPivot : colour);
        g.drawRoundedRectangle (r.toFloat().reduced (pivot ? 1.0f : 0.5f), 6.0f, pivot ? 2.2f : 1.2f);

        auto text = r.reduced (3, 2);
        g.setColour (selected ? colours::background : colours::text);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        const auto label = style != nullptr && style->label.isNotEmpty() ? style->label
                         : juce::String (c.degree.empty() ? c.symbol : c.degree);
        if (pivot && ! selected)
            g.setColour (kPivot);
        g.drawFittedText (label, text.removeFromTop (text.getHeight() * 3 / 5),
                          juce::Justification::centred, 1, 0.6f);
        g.setColour (selected ? colours::background.withAlpha (0.8f) : colours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawFittedText (juce::String (c.symbol), text, juce::Justification::centred, 1, 0.6f);
    }
}

} // namespace mbox
