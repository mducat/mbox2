#pragma once

#include "../../state/AppState.h"
#include "../Toolbar.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/AdaptiveIntonation.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/**
    "Intonation": adaptive intonation of the playback (AppState::getIntonation),
    every chord retuned towards pure ratios while it sounds
    (theory::ji::adaptProgression), to compare by ear with the tuning.

    "Tempéré" / "Juste" switch what is heard at once, even in the middle of a
    chord: the notes that sound glide to their new pitch. "Justesse" goes only
    part of the way, "Accords" chooses pure thirds or harmonic sevenths too,
    and "Hauteur" whether the piece keeps its pitch or the notes common to two
    chords are held still (the piece may then drift by a comma). "Comparer"
    strikes the selected chord as tuned, then pure.

    Under them, the selected chord: the ratios it is tuned to, how far each
    note moves, how fast its roughest interval beats either way.

    The owner calls refresh() when the progression, the selection, the tuning,
    the form, the note naming or the intonation change.
*/
class IntonationPanel final : public juce::Component
{
public:
    explicit IntonationPanel (AppState&);

    void refresh();

    /** Called before the comparison is played (to stop the progression). */
    std::function<void()> onWillPlay;

    int heightForWidth (int width) const;
    std::function<void()> onHeightChanged;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        juce::String name, ratio;
        double cents = 0.0; // to pure
    };

    void change (const std::function<void (AdaptiveIntonation&)>&);
    void compare();

    AppState& state;
    ToolButton temperedButton { Icon::none, juce::String::fromUTF8 ("Tempéré"), true }, pureButton { Icon::none, "Juste", true };
    juce::Label amountLabel, limitLabel, anchorLabel;
    juce::Slider amountSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::ComboBox limitBox, anchorBox;
    ToolButton compareButton { Icon::play, "Comparer" };

    // The selected chord.
    theory::ji::ChordIntonation intonation;
    std::vector<Row> rows;
    juce::String title, message;
    juce::StringArray remarks;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (IntonationPanel)
};

} // namespace mbox::composition
