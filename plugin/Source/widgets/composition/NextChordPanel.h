#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/NextChord.h>
#include <mbox/theory/Tension.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/**
    "Prochain accord": ranked suggestions for the chord to insert after the
    selected chord of the progression (or after the last one when nothing is
    selected), computed by theory::suggestNextChords: cadences, secondary
    dominants, tritone substitutions, pivot chords to modulate...

    Each card shows the chord symbol, its Roman numeral and why it is
    suggested, coloured by kind. A click plays the current chord then the
    suggestion (to hear the motion before inserting it); "+" or a double click
    inserts it, voiced close to the previous chord, and selects it so the next
    suggestions follow on from it. The tooltip of a card explains it.

    Every card also shows the tension the chord would have there (gauge on
    its right: theory::suggestForTension, roughness + tonal function). When
    the composition follows a target tension curve (setFollowCurve), the
    suggestions are ranked by how close they come to the curve at the slot
    (yellow tick on the gauge), the whole key joining the usual continuations.

    The owner calls refresh() when the progression, the selection, the key,
    the tuning, the note naming or the tension curve change.
*/
class NextChordPanel final : public juce::Component
{
public:
    explicit NextChordPanel (AppState&);

    void refresh();

    /** Ranks by the target tension curve of the state (when it has one). */
    void setFollowCurve (bool follow);

    /** Called before a preview is played (e.g. to stop the progression playback). */
    std::function<void()> onWillPlay;

    /** Height that shows everything in this width (the panel is a section of a side menu that scrolls). */
    int heightForWidth (int width) const;

    /** Called when that height may have changed. */
    std::function<void()> onHeightChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Card
    {
        theory::ChordSuggestion suggestion;
        std::vector<int> notes; // voicing in the current tuning
        theory::ChordTension tension;
        juce::Rectangle<int> bounds, insertBounds;
    };

    class Cards final : public juce::Component,
                        public juce::SettableTooltipClient
    {
    public:
        explicit Cards (NextChordPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        int cardAt (juce::Point<int>) const;
        NextChordPanel& panel;
    };

    void layoutCards();
    void preview (int index);
    void insert (int index);
    void setHovered (int index);
    int insertAfterIndex() const;
    juce::String explanation (int index) const;

    AppState& state;
    juce::String contextText;
    bool followCurve = false;
    std::optional<double> target; // tension wanted at the slot (following the curve)
    std::vector<Card> cards;
    int hovered = -1, heard = -1;

    Cards cardsView { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NextChordPanel)
};

} // namespace mbox::composition
