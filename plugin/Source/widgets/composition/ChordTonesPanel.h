#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/ChordTones.h>

#include <functional>
#include <memory>
#include <vector>

namespace mbox::composition
{

/**
    "Notes de l'accord": the tones of the selected chord of the progression.

    At the top, every interval above the root (all the steps of the tuning),
    those of the chord lit: a click adds one or takes it away
    (theory::chordWithInterval / chordWithoutInterval), and the tooltip says
    what the chord becomes. Below, the tones of the chord (theory::chordTones),
    each with a box and one or two sentences on its role: the perfect fifth and
    the root of a seventh chord are optional, the third and the seventh define
    the chord, the 9th / 11th of a 13th chord are implied...

    The owner does the change in onToneToggled (step above the root, true =
    add); the panel follows the state (progression and selection changes).

    Shown in a CallOutBox by CompositionWidget (button "Notes…").
*/
class ChordTonesPanel final : public juce::Component, private AppState::Listener
{
public:
    explicit ChordTonesPanel (AppState&);
    ~ChordTonesPanel() override;

    std::function<void (int step, bool add)> onToneToggled;

    /** Height available in the window: the panel is never higher. */
    void setMaximumHeight (int);

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    /** One interval of the grid: its degree over its note. */
    class IntervalButton final : public juce::Button
    {
    public:
        IntervalButton (juce::String degree, juce::String note, bool lit);
        void paintButton (juce::Graphics&, bool over, bool down) override;

    private:
        juce::String degree, note;
        bool lit;
    };

    struct Row
    {
        theory::ChordTone tone;
        std::unique_ptr<juce::ToggleButton> toggle;
    };

    /** The scrolling part: the grid, then a row per tone. */
    class Body final : public juce::Component
    {
    public:
        void paint (juce::Graphics&) override;
        void resized() override;
        int heightNeeded() const;
        int gridHeight() const;

        std::vector<std::unique_ptr<IntervalButton>> intervals;
        std::vector<Row> rows;
    };

    void appStateChanged (AppState&, int changes) override;
    void rebuild();
    void updateSize();
    void toggleLater (int step, bool add);

    AppState& state;
    juce::String title;
    Body body;
    juce::Viewport viewport;
    juce::TooltipWindow tooltips { this }; // the one of the editor stays behind the pop-up
    int maximumHeight = 10000;

    static constexpr int kWidth = 548;
    static constexpr int kHeader = 58;
    static constexpr int kRowHeight = 60;
    static constexpr int kRowsShown = 5; // more tones: the panel scrolls
    static constexpr int kCellHeight = 36;
    static constexpr int kColumns = 12;
};

} // namespace mbox::composition
