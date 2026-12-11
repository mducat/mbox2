#pragma once

#include "../Widget.h"

#include <mbox/rhythm/Rhythm.h>

#include <functional>

namespace mbox
{

/**
    One line of the rhythm tab: a header (name, sound, mute / solo, volume,
    remove) and the step grid of one bar.

    Grid: click a step to switch it on / off (drag to paint several), right
    click or shift-click for an accent. Beats of the meter are shaded in
    alternation; with swing the hits are drawn where they really sound.
*/
class VoiceLane final : public juce::Component
{
public:
    VoiceLane();

    /** Shows `voice` (index `index` of `section`). */
    void setVoice (const rhythm::Section& section, int index, bool isSelected, const juce::String& noteLabel);

    /** Position of the playhead in quarter notes from the start of the bar, < 0 = stopped. */
    void setPlayhead (double quarterNotes);

    std::function<void (rhythm::Voice)> onChange;
    std::function<void()> onSelect, onRemove;
    /** A step was switched on by hand (to hear it). */
    std::function<void (int step)> onStepAdded;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    static constexpr int kHeaderWidth = 300;

    /** Combo box ids of the sounds: drums first, then the pitched kinds. */
    static int soundId (const rhythm::VoiceSound&);
    static rhythm::VoiceSound soundFromId (int id, const rhythm::VoiceSound& previous);
    static void fillSoundBox (juce::ComboBox&);

private:
    int stepAt (juce::Point<int> p) const;
    juce::Rectangle<float> cellBounds (int step) const;
    void emit();

    rhythm::Section section; // copy of what is shown (meter, swing...)
    rhythm::Voice voice;
    int index = 0;
    bool selected = false;
    double playhead = -1.0;
    std::vector<int> weights;

    juce::Label nameLabel, infoLabel;
    juce::ComboBox soundBox;
    juce::TextButton muteButton { "M" }, soloButton { "S" }, removeButton { juce::String::fromUTF8 ("\xc3\x97") };
    juce::Slider volume { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Rectangle<int> grid;

    bool painting = false;
    rhythm::Step paintValue = rhythm::Step::hit;
    int lastPainted = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoiceLane)
};

} // namespace mbox
