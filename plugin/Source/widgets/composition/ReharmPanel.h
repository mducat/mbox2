#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/Substitutions.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/**
    "Réharmoniser": substitutions for the selected chord of the progression
    (or the first one), computed by theory::suggestReharmonizations: tritone
    substitution, backdoor dominant, ii - V, chain of dominants, Coltrane
    changes, passing diminished chords, line cliché, pedals, modal borrowing,
    chromatic mediants... Each proposal may replace the chord and its
    neighbours, always over the same number of beats.

    Each card shows the new chords, their Roman numerals and the technique,
    coloured by family. A click plays the passage before then after (with the
    chords around it and the melody written by hand, if any); "Avant" and
    "Après" play one version; "+" or a double click replaces the chords in the
    progression, voiced close to the previous chord. The tooltip of a card
    explains the proposal and how well it holds the melody.

    The owner calls refresh() when the progression, the selection, the key,
    the tuning, the written lines or the note naming change.
*/
class ReharmPanel final : public juce::Component
{
public:
    explicit ReharmPanel (AppState&);

    void refresh();

    /** Called before a preview is played (e.g. to stop the progression playback). */
    std::function<void()> onWillPlay;
    /** Length of a beat in seconds (the composition's tempo). */
    std::function<double()> secondsPerBeat;
    /** Whether the hand-written melody is shown (and should be heard with the previews). */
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
        theory::ReharmProposal proposal;
        std::vector<std::vector<int>> notes; // voicing of each new chord in the current tuning
        juce::Rectangle<int> bounds, insertBounds, beforeBounds, afterBounds;
    };

    class Cards final : public juce::Component,
                        public juce::SettableTooltipClient
    {
    public:
        explicit Cards (ReharmPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        int cardAt (juce::Point<int>) const;
        ReharmPanel& panel;
    };

    enum class Version { before, after, both };

    void layoutCards();
    void preview (int index, Version version);
    void apply (int index);
    void setHovered (int index);
    int selectedChord() const;
    juce::String explanation (int index) const;
    std::vector<theory::MelodyNote> writtenMelody() const;

    AppState& state;
    juce::String contextText;
    std::vector<Card> cards;
    int hovered = -1, heard = -1;
    int unitTicks = 12; // ticks of one "beat" of the reharmoniser's request (and of its proposals)
    Version heardVersion = Version::both;

    Cards cardsView { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReharmPanel)
};

} // namespace mbox::composition
