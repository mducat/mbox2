#include "ManualNoteOutput.h"

#include <algorithm>
#include <iterator>

namespace mbox
{

ManualNoteOutput::ManualNoteOutput (AppState& s, Sender sender)
    : state (s), send (std::move (sender)), encoder (settings, state.getTuning())
{
    state.addListener (this);
    sendAll (encoder.start());
    sync();
}

ManualNoteOutput::~ManualNoteOutput()
{
    state.removeListener (this);
}

void ManualNoteOutput::sendAll (const std::vector<midi::Message>& messages)
{
    for (const auto& m : messages)
        send (m);
}

void ManualNoteOutput::setEnabled (bool shouldBeEnabled)
{
    if (enabled == shouldBeEnabled)
        return;
    enabled = shouldBeEnabled;
    sync();
    sendChangeMessage();
}

void ManualNoteOutput::releaseAll()
{
    sendAll (encoder.allNotesOff());
    sounding.clear();
}

void ManualNoteOutput::setSettings (const midi::OutputSettings& newSettings)
{
    if (newSettings == settings)
        return;
    settings = newSettings;
    rebuild (true);
    updateMtsEsp();
    sendChangeMessage();
}

void ManualNoteOutput::setMtsEspWanted (bool wanted)
{
    if (mtsEspWanted == wanted)
        return;
    mtsEspWanted = wanted;
    updateMtsEsp();
    sendChangeMessage();
}

void ManualNoteOutput::updateMtsEsp()
{
    mtsEsp.setTuning (state.getTuning());
    mtsEsp.setActive (mtsEspWanted && settings.mode == midi::OutputMode::mappedKeys);
}

void ManualNoteOutput::resendSetup()
{
    rebuild (true);
}

void ManualNoteOutput::rebuild (bool releaseFirst)
{
    if (releaseFirst)
        releaseAll();
    encoder = midi::MicrotonalEncoder (settings, state.getTuning());
    sendAll (encoder.start());
    sync();
}

void ManualNoteOutput::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::tuningChanged) != 0 && ! (state.getTuning() == encoder.tuning()))
    {
        // Notes of the old tuning are released with the old encoder, then replayed.
        rebuild (true);
        mtsEsp.setTuning (state.getTuning());
        sendChangeMessage();
        return;
    }
    if ((changes & AppState::activeNotesChanged) != 0)
        sync();
}

void ManualNoteOutput::sync()
{
    std::vector<int> target;
    if (enabled)
        target = state.getManualNotes();
    std::sort (target.begin(), target.end());
    target.erase (std::unique (target.begin(), target.end()), target.end());

    std::vector<int> off, on;
    std::set_difference (sounding.begin(), sounding.end(), target.begin(), target.end(), std::back_inserter (off));
    std::set_difference (target.begin(), target.end(), sounding.begin(), sounding.end(), std::back_inserter (on));

    for (const int n : off) sendAll (encoder.noteOff (n));
    for (const int n : on)  sendAll (encoder.noteOn (n, 100));
    sounding = std::move (target);
}

juce::ValueTree ManualNoteOutput::toValueTree() const
{
    juce::ValueTree t ("MidiOutput");
    t.setProperty ("mode", static_cast<int> (settings.mode), nullptr);
    t.setProperty ("channel", settings.channel, nullptr);
    t.setProperty ("firstChannel", settings.firstChannel, nullptr);
    t.setProperty ("lastChannel", settings.lastChannel, nullptr);
    t.setProperty ("bendRange", settings.bendRange, nullptr);
    t.setProperty ("mpeChannels", settings.mpeMemberChannels, nullptr);
    t.setProperty ("mpeBendRange", settings.mpeBendRange, nullptr);
    t.setProperty ("mtsEsp", mtsEspWanted, nullptr);
    return t;
}

void ManualNoteOutput::restoreFromValueTree (const juce::ValueTree& t)
{
    if (! t.hasType ("MidiOutput"))
        return;
    midi::OutputSettings s;
    s.mode = static_cast<midi::OutputMode> (juce::jlimit (0, static_cast<int> (midi::OutputMode::mappedKeys), static_cast<int> (t.getProperty ("mode", 0))));
    s.channel = juce::jlimit (1, 16, static_cast<int> (t.getProperty ("channel", 1)));
    s.firstChannel = juce::jlimit (1, 16, static_cast<int> (t.getProperty ("firstChannel", 1)));
    s.lastChannel = juce::jlimit (1, 16, static_cast<int> (t.getProperty ("lastChannel", 16)));
    s.bendRange = juce::jlimit (1, 96, static_cast<int> (t.getProperty ("bendRange", 2)));
    s.mpeMemberChannels = juce::jlimit (1, 15, static_cast<int> (t.getProperty ("mpeChannels", 15)));
    s.mpeBendRange = juce::jlimit (1, 96, static_cast<int> (t.getProperty ("mpeBendRange", 48)));
    mtsEspWanted = static_cast<bool> (t.getProperty ("mtsEsp", true));
    if (s == settings)
        updateMtsEsp();
    setSettings (s);
}

} // namespace mbox
