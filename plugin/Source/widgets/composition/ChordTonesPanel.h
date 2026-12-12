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
    "Notes de l'accord": the tones of the selected chord of the progression
    (theory::chordTones), each with a box to leave it out or put it back and
    one or two sentences on why it can (or cannot) be left out: the perfect
    fifth and the root of a seventh chord are optional, the third and the
    seventh define the chord, the 9th / 11th of a 13th chord are implied...

    Essential tones that are heard cannot be unticked; a tone that is missing
    (left out, or absent from the voicing) can always be put back. The owner
    does the change in onToneToggled (step above the root, true = put back);
    the panel follows the state (progression and selection changes).

    Shown in a CallOutBox by CompositionWidget (button "Notes…").
*/
class ChordTonesPanel final : public juce::Component, private AppState::Listener
{
public:
    explicit ChordTonesPanel (AppState&);
    ~ChordTonesPanel() override;

    std::function<void (int step, bool putBack)> onToneToggled;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Row
    {
        theory::ChordTone tone;
        std::unique_ptr<juce::ToggleButton> toggle;
    };

    void appStateChanged (AppState&, int changes) override;
    void rebuild();

    AppState& state;
    juce::String title;
    std::vector<Row> rows;

    static constexpr int kWidth = 540;
    static constexpr int kHeader = 58;
    static constexpr int kRowHeight = 60;
};

} // namespace mbox::composition
