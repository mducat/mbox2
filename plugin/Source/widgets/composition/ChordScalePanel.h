#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/ChordScale.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/** The progression as theory::progressionChordScales reads it, with the written melody or not. */
theory::ChordScaleRequest chordScaleRequest (const AppState&, bool withMelody);

/**
    "Gammes": which scale to play over each chord of the progression
    (theory::progressionChordScales), in its local key.

    The cards are the scales of the selected chord, best first: name, the scale it is a mode of, and its notes as chips
    labelled from the chord root: chord tones filled, available tensions (9,
    #11, 13...) outlined in green, avoid notes in red (a half step above a
    chord tone), the characteristic note with an orange border, the notes of
    the written melody with a dot. The tooltip of a card explains the choice.
    Under them, every chord with its first scale ("Dm7 · ré dorien"): a click
    selects the chord.

    A click on a card plays the chord, then the scale over it. "↗" opens the
    scale in "Modes et gammes" (AppState::setExploredScale) without changing
    the key.

    The owner calls refresh() when the progression, the selection, the key,
    the tuning, the written lines or the note naming change.
*/
class ChordScalePanel final : public juce::Component
{
public:
    explicit ChordScalePanel (AppState&);

    void refresh();

    /** Called before a scale is played (e.g. to stop the progression playback). */
    std::function<void()> onWillPlay;
    /** Whether the hand-written melody is shown (its notes then rule the scales). */
    std::function<bool()> melodyShown;

    /** Height that shows everything in this width (the panel is a section of a side menu that scrolls). */
    int heightForWidth (int width) const;

    /** Called when that height may have changed. */
    std::function<void()> onHeightChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Card
    {
        juce::Rectangle<int> bounds, openBounds;
    };

    class Cards final : public juce::Component,
                        public juce::SettableTooltipClient
    {
    public:
        explicit Cards (ChordScalePanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;

    private:
        int cardAt (juce::Point<int>) const;
        ChordScalePanel& panel;
    };

    void layoutCards();
    void layoutChords();
    juce::String explanation (int index) const;
    void play (int index);
    void openInExplorer (int index);
    void setHovered (int index);
    int selectedChord() const;
    const std::vector<theory::ChordScale>* selectedScales() const;

    AppState& state;
    std::vector<theory::ChordScaleChoice> choices; // one per chord of the progression
    std::vector<Card> cards;                       // for the selected chord
    std::vector<juce::Rectangle<int>> chordChips;  // one per chord
    int hovered = -1, heard = -1, hoveredChip = -1;

    Cards cardsView { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordScalePanel)
};

} // namespace mbox::composition
