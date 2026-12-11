#pragma once

#include "Widget.h"

#include <mbox/theory/PieceStatistics.h>

namespace mbox
{

/**
    "Statistiques" tab: the writing habits of the piece held in the
    composition (chords, and the melody / bass written by hand), computed by
    theory::computePieceStatistics.

    - Habitudes: a few sentences that sum up what stands out (conjunct or
      disjunct melody, favourite succession, root motions, notes outside the key).
    - Hauteurs: how long each pitch class sounds (chords, melody, bass, or all),
      in chromatic order or along the circle of fifths, notes of the key in
      blue, the others in orange; works in any N-TET.
    - Intervalles: the melodic intervals of the melody (or of the bass), down
      on the left, up on the right, with the share of steps and leaps. Without
      a line written by hand, the top voice (lowest voice) of the chords.
    - Fondamentales: root motions, coloured by Schoenberg's classes (strong,
      superstrong, weak), and the transitions between tonal functions (T, SD, D).
    - Enchaînements: the most frequent successions of two and three chords
      (Roman numerals in their local key); a click selects them in the
      composition, again for the next occurrence. Chord vocabulary below:
      qualities, origins (diatonic, secondary, borrowed...), inversions,
      harmonic rhythm.
*/
class StatisticsWidget final : public Widget,
                               public juce::SettableTooltipClient
{
public:
    explicit StatisticsWidget (AppState&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void appStateChanged (AppState&, int changes) override;
    void recompute();
    std::vector<juce::String> habits() const;

    void paintPitches (juce::Graphics&, juce::Rectangle<float>);
    void paintIntervals (juce::Graphics&, juce::Rectangle<float>);
    void paintRootMotions (juce::Graphics&, juce::Rectangle<float>);
    void paintSuccessions (juce::Graphics&, juce::Rectangle<float>);
    juce::Rectangle<float> card (juce::Graphics&, juce::Rectangle<float>, const juce::String& title,
                                 const juce::String& subtitle = {});

    struct HitRegion
    {
        juce::Rectangle<float> area;
        juce::String tooltip;
        std::vector<int> chords; // occurrences to select on click (first chord of each)
    };
    void addRegion (juce::Rectangle<float> area, juce::String tooltip, std::vector<int> chords = {});
    int regionAt (juce::Point<float>) const;

    theory::PieceStatistics stats;
    bool hasPiece = false;
    int hovered = -1;
    std::vector<HitRegion> regions; // rebuilt by paint()

    juce::Label title, summary;
    juce::ComboBox pitchSource, lineVoice;
    juce::ToggleButton fifthsOrder { juce::String::fromUTF8 ("Ordre des quintes") };
    juce::Rectangle<int> habitsArea, gridArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StatisticsWidget)
};

} // namespace mbox
