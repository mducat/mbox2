#pragma once

#include "../../state/AppState.h"
#include "../Toolbar.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/UpperStructures.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/**
    "Polyaccords": triads to stack on the selected chord of the progression
    (or the first one). Two lists, chosen by the buttons on top:
      - "Structures" (theory::upperStructures): triads made of the chord's
        tensions, which enrich it without changing its function
        (E over G7 = G13(b9)), the best for the place first;
      - "Polyaccords" (theory::polychords): any major or minor triad over the
        complete chord, from the softest to the harshest (F#|C).

    Each card shows the two chords as a fraction, the resulting symbol, what
    each note of the triad is over the chord, and the scale that holds
    everything. A click plays the chord below, then the triad on top, then
    the next chord of the progression. "↻" turns the triad (its three
    inversions); "+" or a double click writes the voicing in the progression.
    The card already written there is marked "en place".

    The owner calls refresh() when the progression, the selection, the key,
    the tuning, the written lines or the note naming change.
*/
class PolychordPanel final : public juce::Component
{
public:
    explicit PolychordPanel (AppState&);

    void refresh();

    /** Called before a chord is played (e.g. to stop the progression playback). */
    std::function<void()> onWillPlay;
    /** Called after a chord was written in the progression. */
    std::function<void()> onWritten;
    /** Whether the hand-written melody is shown (its notes then count). */
    std::function<bool()> melodyShown;

    /** Height that shows everything in this width (the panel is a section of a side menu that scrolls). */
    int heightForWidth (int width) const;

    /** Called when that height may have changed. */
    std::function<void()> onHeightChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Card
    {
        theory::StackedChord chord;
        std::string title;     // symbol of the whole, or the name a polychord would have as one chord
        int voicing = 0;       // into chord.voicings
        bool inPlace = false;  // the selected chord already has this triad on top
        juce::Rectangle<int> bounds, insertBounds, turnBounds;
    };

    class Cards final : public juce::Component,
                        public juce::SettableTooltipClient
    {
    public:
        explicit Cards (PolychordPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        void paintCard (juce::Graphics&, const Card&, bool isHovered, bool isHeard) const;
        int cardAt (juce::Point<int>) const;
        PolychordPanel& panel;
    };

    void layoutCards();
    int selectedChord() const;
    void setKind (theory::StackKind);
    void setHovered (int index);
    void play (int index);
    void turn (int index);
    void write (int index);

    AppState& state;
    theory::StackKind kind = theory::StackKind::UpperStructure;
    juce::String contextText;
    std::vector<Card> cards;
    int hovered = -1, heard = -1;

    ToolButton structuresButton { Icon::none, juce::String::fromUTF8 ("Structures sup."), true },
               polychordsButton { Icon::none, "Polyaccords", true };
    Cards cardsView { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PolychordPanel)
};

} // namespace mbox::composition
