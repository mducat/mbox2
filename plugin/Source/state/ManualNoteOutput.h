#pragma once

#include "AppState.h"
#include "MtsEspMaster.h"

#include <mbox/midi/MicrotonalOutput.h>

#include <juce_events/juce_events.h>

#include <functional>
#include <vector>

namespace mbox
{

/**
    Plays the notes switched on by hand in the widgets (AppState manual notes)
    on the plugin's MIDI output: watches the state and emits MIDI for every
    change. Owned by the processor; message thread only.

    Notes of any tuning are sent as the output settings say (mbox::midi):
    rounded to 12-TET, pitch bend per channel, MPE, MIDI Tuning Standard
    SysEx, or one key per note with the plugin as MTS-ESP master. The same
    settings are used by the MIDI file exports. Changing the settings or the
    tuning releases the notes, sends the new setup (bend ranges, MPE zone)
    and plays them again.
*/
class ManualNoteOutput final : private AppState::Listener,
                               public juce::ChangeBroadcaster
{
public:
    /** Sends one raw MIDI message (short message or SysEx) on the output. */
    using Sender = std::function<void (const midi::Message&)>;

    ManualNoteOutput (AppState& state, Sender sender);
    ~ManualNoteOutput() override;

    /** When disabled, every note sent so far is released. */
    void setEnabled (bool shouldBeEnabled);
    bool isEnabled() const noexcept { return enabled; }

    /** Releases every note sent so far (keeps the enabled flag). */
    void releaseAll();

    // -- Microtonal output -----------------------------------------------------

    const midi::OutputSettings& getSettings() const noexcept { return settings; }
    void setSettings (const midi::OutputSettings&);

    /** In mappedKeys mode, act as the MTS-ESP master of the session. */
    void setMtsEspWanted (bool);
    bool isMtsEspWanted() const noexcept { return mtsEspWanted; }
    MtsEspMaster& getMtsEsp() noexcept { return mtsEsp; }

    /** Sends the setup messages again (bend ranges, MPE zone), e.g. after loading the synth. */
    void resendSetup();

    /** Largest pitch error of the notes sent since the last setup change, in cents. */
    double maxErrorCents() const noexcept { return encoder.maxErrorCents(); }

    juce::ValueTree toValueTree() const;
    void restoreFromValueTree (const juce::ValueTree&);

private:
    void appStateChanged (AppState&, int changes) override;
    void sync();
    void rebuild (bool releaseFirst);
    void sendAll (const std::vector<midi::Message>&);
    void updateMtsEsp();

    AppState& state;
    Sender send;
    bool enabled = true;
    midi::OutputSettings settings;
    midi::MicrotonalEncoder encoder;
    bool mtsEspWanted = true;
    MtsEspMaster mtsEsp;
    std::vector<int> sounding; // notes of the tuning currently on, ascending

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ManualNoteOutput)
};

} // namespace mbox
