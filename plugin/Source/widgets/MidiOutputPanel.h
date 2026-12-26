#pragma once

#include "../state/ManualNoteOutput.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace mbox
{

/**
    Settings of the microtonal MIDI output (header button "MIDI", shown in a
    call-out): how notes of the tuning reach an external synth (rounded to
    12-TET, pitch bend per channel, MPE, MTS SysEx, mapped keys + MTS-ESP),
    the channels and bend range, what to set on the synth, and the precision
    obtained in the current tuning. Applies to the notes clicked in the
    widgets and to the MIDI file exports.
*/
class MidiOutputPanel final : public juce::Component,
                              private juce::ChangeListener,
                              private AppState::Listener,
                              private juce::Timer
{
public:
    MidiOutputPanel (ManualNoteOutput&, AppState&);
    ~MidiOutputPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kWidth = 470;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void appStateChanged (AppState&, int changes) override;
    void timerCallback() override;

    void refresh();
    int preferredHeight() const;
    static constexpr int kHelpHeight = 70, kPrecisionHeight = 24, kMtsStatusHeight = 40;
    void apply();
    juce::String helpText() const;
    juce::String precisionText() const;
    juce::String mtsEspText() const;

    ManualNoteOutput& output;
    AppState& state;

    juce::Label title, modeLabel, channelLabel, rangeLabel, help, precision, mtsStatus;
    juce::ComboBox modeBox, channelBox, lastChannelBox, rangeBox;
    juce::Label toLabel;
    juce::ToggleButton mtsEspButton { loc ("Maître MTS-ESP (accorde les synthés compatibles)") };
    juce::ToggleButton enabledButton { loc ("Jouer les notes cliquées dans les onglets") };
    juce::TextButton resendButton { loc ("Renvoyer la configuration") };
    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiOutputPanel)
};

} // namespace mbox
