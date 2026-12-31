#pragma once

#include "Toolbar.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/Journey.h>

#include <functional>
#include <optional>
#include <vector>

namespace mbox
{

/**
    Side panel of the tonal map's "Analyse" mode: the progression retraced
    (theory::Journey), next to the map that draws its path.

    - The source: the progression of the space open in the other tabs, that of
      the piece or of a section whatever is open, or one of the library
      (theory::famousProgressions), shown without being added to the piece.
    - Step by step: previous / play / next, or the whole path.
    - The share of the time spent in each function.
    - "Accords": one row per chord, with its numeral in its own key, the kind of
      move that leads to it, and what is worth knowing (pivot, cadence, borrowed...).
      Click a row to go there, drag over several to look at a passage alone.
    - "Passages": keys, famous progressions, ii-V-I and cadences; a click shows one alone.

    It only displays: the owner holds the position and calls setPosition().
*/
class TonalJourneyPanel final : public juce::Component
{
public:
    TonalJourneyPanel();

    std::function<void()> onSourceChosen;
    std::function<void (int chord)> onChordClicked;
    std::function<void (int first, int last)> onRangeChosen;
    std::function<void()> onWholePath, onPlayStop;
    std::function<void (int delta)> onStep;

    /** The famous progression chosen; nullptr: one of the project. */
    const theory::FamousProgression* getSource() const noexcept { return source; }
    /** The space of the project chosen; nullopt: the one that is open (or a famous progression). */
    std::optional<int> getSpace() const noexcept { return space; }

    struct Space
    {
        int id; // Project::kPiece or a section
        juce::String name;
        bool operator== (const Space&) const = default;
    };
    /** The spaces to choose from. False if the one chosen is gone: the source is then the open one. */
    bool setSpaces (std::vector<Space>);

    /** `symbols`: chord symbols, one per step. */
    void setJourney (theory::Journey, std::vector<juce::String> symbols);

    /** Chords looked at (inclusive), and the current one (-1: the whole passage). */
    void setPosition (int first, int last, int current, bool playing);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        enum class Kind { key, chord, passage } kind;
        int index = 0; // region, chord or passage
        juce::Rectangle<int> bounds;
        juce::String text, remark;
    };

    class List final : public juce::Component
    {
    public:
        explicit List (TonalJourneyPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        int rowAt (juce::Point<int>) const;
        void paintChord (juce::Graphics&, const Row&, bool hovered) const;
        TonalJourneyPanel& panel;
        int hoveredRow = -1, dragFrom = -1, dragTo = -1;
    };

    void fillSourceBox();
    void rebuildRows();
    juce::String chordRemark (int chord) const;
    juce::String passageName (const theory::Passage&) const;
    bool isWholePath() const noexcept { return current < 0 && first == 0 && last == static_cast<int> (journey.steps.size()) - 1; }

    const theory::FamousProgression* source = nullptr;
    std::optional<int> space;
    std::vector<Space> spaces;
    theory::Journey journey;
    std::vector<juce::String> symbols;
    std::vector<theory::Passage> passages; // without the source itself
    int first = 0, last = -1, current = -1;
    std::vector<Row> rows;

    juce::ComboBox sourceBox; // ids: see the .cpp
    ToolButton previousButton, playButton, nextButton, wholeButton, chordsButton, passagesButton;
    juce::Rectangle<int> descriptionArea, sharesArea;
    juce::Viewport viewport;
    List list { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonalJourneyPanel)
};

} // namespace mbox
