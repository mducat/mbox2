#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/FamousProgressions.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/** The famous progressions heard in the piece (theory::recogniseFamous over the whole progression). */
std::vector<theory::FamousMatch> famousIn (const AppState&);

/** "Canon de Pachelbel (Ré majeur), Anatole (Do majeur)": names for a message, the first `maxNames`, empty if none. */
juce::String famousSummary (const std::vector<theory::FamousMatch>&, int maxNames = 2);

/**
    "Progressions célèbres": the library of theory::famousProgressions
    (anatole, Pachelbel, blues, rhythm changes, Andalusian cadence...).

    On top, the ones recognised in the piece, with their key and bars: a click
    selects their first chord. Below, the library, filtered by family and
    written in the key of the piece (its relative when the modes differ) or on
    a chosen tonic. A click plays a progression, a second one stops it; "+" or
    a double click inserts it after the selected chord, voiced like the typed
    chords, as one step of the history.

    The owner calls refresh() when the progression, the key, the tuning, the
    time signature or the note naming change.
*/
class FamousPanel final : public juce::Component
{
public:
    explicit FamousPanel (AppState&);

    void refresh();

    /** Called before a preview is played or chords are inserted (to stop the progression playback). */
    std::function<void()> onWillPlay;
    /** Length of a quarter note in seconds (the composition's tempo). */
    std::function<double()> secondsPerBeat;
    /** A recognised passage was clicked: show the chord on the score (it is already selected). */
    std::function<void (int chord)> onShowChord;

    /** Height that shows everything in this width (the panel is a section of a side menu that scrolls). */
    int heightForWidth (int width) const;

    /** Called when that height may have changed. */
    std::function<void()> onHeightChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Card
    {
        const theory::FamousProgression* progression = nullptr;
        juce::String chords;  // "C G | Am Em | F C | F G"
        juce::Rectangle<int> bounds, insertBounds;
    };

    struct Found
    {
        theory::FamousMatch match;
        juce::Rectangle<int> bounds;
    };

    class Cards final : public juce::Component,
                        public juce::SettableTooltipClient
    {
    public:
        explicit Cards (FamousPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        FamousPanel& panel;
    };

    void fillTonicBox();
    void rebuildCards();
    void layoutContent();
    int foundHeight() const;
    theory::Key keyFor (const theory::FamousProgression&) const;
    juce::String explanation (int card) const;
    juce::String foundText (const theory::FamousMatch&) const;
    void setHovered (int card, int foundItem);
    void preview (int card);
    void insert (int card);
    void show (int foundItem);

    AppState& state;
    std::vector<Found> found;
    std::vector<Card> cards;
    int hovered = -1, hoveredFound = -1;
    const theory::FamousProgression* heard = nullptr;
    double heardUntilMs = 0.0;

    juce::ComboBox familyBox, tonicBox; // tonicBox: 1 = the key of the piece, then 2 + 12-TET pitch class
    Cards view { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FamousPanel)
};

} // namespace mbox::composition
