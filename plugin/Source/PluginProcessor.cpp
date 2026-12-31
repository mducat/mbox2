#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "state/StateFormat.h"

MusicBox2Processor::MusicBox2Processor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          // Optional audio input, analysed by the spectrogram when its source is "sidechain".
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false))
{
}

void MusicBox2Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    spectrumEngine.prepare (sampleRate, samplesPerBlock);
    hostPlayback.prepare();
    heldNotes[0].store (0);
    heldNotes[1].store (0);
}

bool MusicBox2Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto monoOrStereo = [] (const juce::AudioChannelSet& set)
    {
        return set == juce::AudioChannelSet::stereo() || set == juce::AudioChannelSet::mono();
    };

    const auto in = layouts.getMainInputChannelSet();
    return monoOrStereo (layouts.getMainOutputChannelSet()) && (in.isDisabled() || monoOrStereo (in));
}

void MusicBox2Processor::setNote (int note, bool on) noexcept
{
    if (note < 0 || note > 127)
        return;

    auto& word = heldNotes[static_cast<std::size_t> (note / 64)];
    const auto bit = std::uint64_t { 1 } << (note % 64);

    if (on)
        word.fetch_or (bit, std::memory_order_relaxed);
    else
        word.fetch_and (~bit, std::memory_order_relaxed);
}

void MusicBox2Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const double blockTimeMs = juce::Time::getMillisecondCounterHiRes();
    const double msPerSample = getSampleRate() > 0.0 ? 1000.0 / getSampleRate() : 0.0;
    for (const auto metadata : midi)
    {
        const auto msg = metadata.getMessage();

        if (msg.isNoteOn())
        {
            setNote (msg.getNoteNumber(), true);
            noteOnLog.push (msg.getNoteNumber(), blockTimeMs + metadata.samplePosition * msPerSample);
        }
        else if (msg.isNoteOff())
            setNote (msg.getNoteNumber(), false);
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            heldNotes[0].store (0, std::memory_order_relaxed);
            heldNotes[1].store (0, std::memory_order_relaxed);
        }
    }

    // Notes of the composition / the rhythms due in this block, when they follow the DAW.
    hostPlayback.process (getPlayHead(), buffer.getNumSamples(), getSampleRate(), spectrumEngine.getInstruments());

    // Silent output, unless the spectrogram's internal synth is made audible.
    // Reads the sidechain input (if enabled) before overwriting the buffer.
    spectrumEngine.process (buffer, getTotalNumInputChannels(), midi);

    // MIDI is passed through unchanged for now (it stays in `midi`).
    // Notes switched on by hand in the widgets are added to the output
    // (already encoded for the microtonal output mode: bends, MPE, SysEx...).
    uiMidiFifo.read (uiMidiFifo.getNumReady()).forEach ([&] (int index)
    {
        const auto& m = uiMessages[static_cast<std::size_t> (index)];
        midi.addEvent (m.bytes.data(), m.size, 0);
    });
}

void MusicBox2Processor::queueUiMessage (const mbox::midi::Message& message) noexcept
{
    if (message.empty() || message.size() > kMaxUiMessageBytes)
        return;

    // If the queue is full (audio not running) the event is dropped.
    uiMidiFifo.write (1).forEach ([&] (int index)
    {
        auto& slot = uiMessages[static_cast<std::size_t> (index)];
        slot.size = static_cast<std::uint8_t> (message.size());
        std::copy (message.begin(), message.end(), slot.bytes.begin());
    });
}

void MusicBox2Processor::applyPendingState()
{
    juce::ValueTree app, midiOutput, video;
    bool restored = false;
    int sound = 0;
    {
        const juce::SpinLock::ScopedLockType lock (pendingStateLock);
        std::swap (app, pendingState);
        std::swap (midiOutput, pendingMidiOutput);
        std::swap (video, pendingVideo);
        std::swap (restored, videoPending);
        std::swap (sound, pendingSound);
    }
    if (sound != 0)
        soundChoice = sound;
    if (app.isValid())
        appState.restoreFromValueTree (app);
    if (midiOutput.isValid())
        manualNoteOutput.restoreFromValueTree (midiOutput);
    if (restored)
        videoStudio.restore (video);
}

juce::AudioProcessorEditor* MusicBox2Processor::createEditor()
{
    applyPendingState();
    return new MusicBox2Editor (*this);
}

void MusicBox2Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = createState (false);
    if (wrapperType == wrapperType_Standalone)
        projectFiles.addSession (state); // the application starts again on the same file
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

juce::ValueTree MusicBox2Processor::createState (bool forFile)
{
    juce::ValueTree state ("MusicBox2State");
    mbox::stateformat::stamp (state);
    state.setProperty ("version", JucePlugin_VersionString, nullptr);

    juce::ValueTree editor ("Editor");
    if (! forFile)
    {
        editor.setProperty ("tabId", lastTabId, nullptr);
        // Index in the tab order of earlier versions, which only read this.
        editor.setProperty ("tab", juce::jmax (0, mbox::legacyWidgetOrder().indexOf (lastTabId)), nullptr);
        editor.setProperty ("width", lastEditorWidth, nullptr);
        editor.setProperty ("height", lastEditorHeight, nullptr);
        for (const auto& tab : getDetachedTabs())
            editor.appendChild (juce::ValueTree ("DetachedTab", { { "id", tab.id }, { "window", tab.window } }), nullptr);
    }
    editor.setProperty ("sound", static_cast<int> (soundChoice.getValue()), nullptr);
    state.appendChild (editor, nullptr);

    juce::ValueTree spectrum ("Spectrum");
    spectrum.setProperty ("source", static_cast<int> (spectrumEngine.source.load()), nullptr);
    spectrum.setProperty ("synthAudible", spectrumEngine.synthAudible.load(), nullptr);
    spectrum.setProperty ("numPartials", spectrumEngine.getSynth().settings().numPartials.load(), nullptr);
    state.appendChild (spectrum, nullptr);

    state.appendChild (manualNoteOutput.toValueTree(), nullptr);
    state.appendChild (videoStudio.settings.toValueTree(), nullptr);

    // AppState is a message-thread object; hosts call this from the message thread in practice.
    state.appendChild (appState.toValueTree(), nullptr);
    return state;
}

std::vector<mbox::DetachedTab> MusicBox2Processor::getDetachedTabs() const
{
    const juce::ScopedLock lock (detachedTabsLock);
    return detachedTabs;
}

void MusicBox2Processor::setDetachedTabs (std::vector<mbox::DetachedTab> tabs)
{
    const juce::ScopedLock lock (detachedTabsLock);
    detachedTabs = std::move (tabs);
}

juce::ValueTree MusicBox2Processor::projectContent() const
{
    // Neither what is being looked at (selection, open space) nor the notes being tried out modify the project.
    juce::ValueTree content ("Content");
    auto app = appState.toValueTree();
    app.removeProperty ("manualNotes", nullptr);
    app.getChildWithName ("Progression").removeProperty ("selected", nullptr);
    auto project = app.getChildWithName ("Project");
    project.removeProperty ("current", nullptr);
    project.removeProperty ("nextId", nullptr);
    for (auto section : project)
        section.getChildWithName ("Content").getChildWithName ("Progression").removeProperty ("selected", nullptr);
    content.appendChild (app, nullptr);
    content.appendChild (videoStudio.settings.toValueTree(), nullptr);
    return content;
}

void MusicBox2Processor::clearProject()
{
    // The MIDI output and the spectrum belong to the installation more than to the piece: kept.
    appState.restoreFromValueTree (mbox::AppState().toValueTree());
    videoStudio.restore ({});
    hostPlayback.update();
}

void MusicBox2Processor::setStateInformation (const void* data, int sizeInBytes)
{
    const auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr)
        return;

    const auto state = juce::ValueTree::fromXml (*xml);
    if (! state.hasType ("MusicBox2State"))
        return;
    restoreState (state, false);
    if (wrapperType == wrapperType_Standalone && juce::MessageManager::existsAndIsCurrentThread())
        projectFiles.restoreSession (state);
}

void MusicBox2Processor::restoreState (const juce::ValueTree& saved, bool fromFile)
{
    const auto state = mbox::stateformat::upgraded (saved);
    if (const auto editor = state.getChildWithName ("Editor"); editor.isValid())
    {
        if (! fromFile)
        {
            lastTabId = editor.getProperty ("tabId", juce::String()).toString();
            if (lastTabId.isEmpty()) // saved before the tabs were grouped: an index in their old order
                lastTabId = mbox::legacyWidgetOrder()[static_cast<int> (editor.getProperty ("tab", 0))];
            lastEditorWidth = editor.getProperty ("width", 900);
            lastEditorHeight = editor.getProperty ("height", 640);
            std::vector<mbox::DetachedTab> detached;
            for (const auto& tab : editor)
                if (tab.hasType ("DetachedTab"))
                    detached.push_back ({ tab.getProperty ("id").toString(), tab.getProperty ("window").toString() });
            setDetachedTabs (std::move (detached));
        }
        const int sound = editor.getProperty ("sound", 1);
        if (juce::MessageManager::existsAndIsCurrentThread())
        {
            soundChoice = juce::jlimit (1, 3, sound);
        }
        else
        {
            const juce::SpinLock::ScopedLockType lock (pendingStateLock);
            pendingSound = juce::jlimit (1, 3, sound);
        }
    }

    if (const auto spectrum = state.getChildWithName ("Spectrum"); spectrum.isValid())
    {
        using mbox::spectrum::Source;
        spectrumEngine.source.store (static_cast<int> (spectrum.getProperty ("source", 0)) == 1 ? Source::sidechain : Source::internalSynth);
        spectrumEngine.synthAudible.store (static_cast<bool> (spectrum.getProperty ("synthAudible", false)));
        spectrumEngine.getSynth().settings().numPartials.store (
            juce::jlimit (1, mbox::spectrum::AdditiveSynth::kMaxPartials, static_cast<int> (spectrum.getProperty ("numPartials", 12))));
    }

    const auto app = state.getChildWithName ("AppState");
    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        appState.restoreFromValueTree (app);
        manualNoteOutput.restoreFromValueTree (state.getChildWithName ("MidiOutput"));
        videoStudio.restore (state.getChildWithName ("Video"));
        hostPlayback.update(); // ready to play with the DAW at once
    }
    else
    {
        // Rare: some hosts restore state off the message thread. Keep it for
        // the message thread (applyPendingState(), called by the update or the editor).
        {
            const juce::SpinLock::ScopedLockType lock (pendingStateLock);
            pendingState = app.createCopy();
            pendingMidiOutput = state.getChildWithName ("MidiOutput").createCopy();
            pendingVideo = state.getChildWithName ("Video").createCopy();
            videoPending = true;
        }
        triggerAsyncUpdate();
    }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MusicBox2Processor();
}
