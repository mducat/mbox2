#pragma once

#include "../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>

namespace mbox
{

/**
    Horizontal strip showing the chords of the shared progression, in order.
    Click a chord to select it, right-click to remove it; "Effacer" empties
    the progression. Call refresh() when the progression or selection changes.
*/
class ProgressionStrip final : public juce::Component,
                               public juce::SettableTooltipClient
{
public:
    explicit ProgressionStrip (AppState&);

    /** Optional: colour of a chord chip (e.g. by tonal function). */
    std::function<juce::Colour (const ProgressionChord&)> chipColour;

    /** Key regions shown as bands above the chips (only drawn when there are two or more). */
    struct KeyZone
    {
        int first = 0, last = 0; // chord indices, inclusive
        juce::String label;
        juce::Colour colour;
    };

    /** Per-chip override of label / colour (from a key analysis); a pivot chip gets a gold frame. */
    struct ChipStyle
    {
        juce::String label;
        juce::Colour colour;
        bool pivot = false;
    };

    void setAnalysis (std::vector<KeyZone> zones, std::vector<ChipStyle> chips);

    /** Click on a key band. */
    std::function<void (int zoneIndex)> onZoneClicked;

    void refresh();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::Rectangle<int> chipBounds (int index) const;
    juce::Rectangle<int> zoneBounds (const KeyZone&) const;
    int chipAt (juce::Point<int>) const;
    int zoneAt (juce::Point<int>) const;
    bool showsZones() const noexcept { return zones.size() >= 2; }

    AppState& state;
    juce::TextButton clearButton;
    juce::Rectangle<int> chipsArea, zonesArea;
    std::vector<KeyZone> zones;
    std::vector<ChipStyle> chipStyles;
    int hovered = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ProgressionStrip)
};

} // namespace mbox
