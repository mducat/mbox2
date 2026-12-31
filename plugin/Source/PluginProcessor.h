#pragma once

#include "sound/HostPlayback.h"
#include "spectrum/SpectrumEngine.h"
#include "spectrum/SpectrumStateSync.h"
#include "state/AppState.h"
#include "state/AudioAnalysisSession.h"
#include "state/DetachedTab.h"
#include "state/ManualNoteOutput.h"
#include "state/NoteOnLog.h"
#include "state/ProjectFiles.h"
#include "sound/AudioExporter.h"
#include "video/VideoStudio.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <array>
#include <atomic>
#include <vector>

/**
    MIDI-oriented processor. For now it passes MIDI through unchanged and keeps
    track of the currently held notes so the editor can display them (and the
    chord they form). Theory logic lives in the JUCE-free mbox::theory library.
    It also owns the AppState shared by the editor's widgets, saved with the project.
*/
class MusicBox2Processor final : public juce::AudioProcessor,
                                 private juce::AsyncUpdater
{
public:
    MusicBox2Processor();
    ~MusicBox2Processor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Held MIDI notes as a 128-bit mask (two 64-bit words), readable from the UI thread. */
    std::array<std::uint64_t, 2> getHeldNotes() const noexcept
    {
        return { heldNotes[0].load (std::memory_order_relaxed), heldNotes[1].load (std::memory_order_relaxed) };
    }

    /** Every key struck on the MIDI input with its time, for what needs more than the held notes (reading in time). */
    const mbox::NoteOnLog& getNoteOnLog() const noexcept { return noteOnLog; }

    /** Shared UI state (tuning, key, progression, active notes). Message thread only. */
    mbox::AppState& getAppState() noexcept { return appState; }

    /** Built-in synth + FFT feed of the harmonic decomposition (spectrogram) widget. */
    mbox::spectrum::SpectrumEngine& getSpectrumEngine() noexcept { return spectrumEngine; }
    /** Plays the widgets' manual notes on the MIDI output (can be switched off). Message thread only. */
    mbox::ManualNoteOutput& getManualNoteOutput() noexcept { return manualNoteOutput; }

    /**
        Queues a raw MIDI message from the UI (short message or SysEx of at
        most kMaxUiMessageBytes bytes); it is sent on the MIDI output at the
        start of the next audio block. Message thread only (single producer).
    */
    void queueUiMessage (const mbox::midi::Message&) noexcept;

    /**
        Sound of the widgets' piano / guitar previews, shared by every selector
        (mbox::SoundChoice: 1 = piano, 2 = guitar, 3 = muted). Message thread only.
    */
    juce::Value& getSoundChoice() noexcept { return soundChoice; }

    /** Plays the composition or the rhythms along with the DAW (AppState::getHostSync). */
    mbox::sound::HostPlayback& getHostPlayback() noexcept { return hostPlayback; }

    /** Recording and transcription of the "Analyse audio" widget (kept while the window is closed). Message thread only. */
    mbox::AudioAnalysisSession& getAudioAnalysis() noexcept { return audioAnalysis; }

    /** Writes the composition to a WAV file in the background. Message thread only. */
    mbox::sound::AudioExporter& getAudioExporter() noexcept { return audioExporter; }

    /** Sound, settings and renders of the "Vidéo" tab (they go on while the window is closed). Message thread only. */
    mbox::video::VideoStudio& getVideoStudio() noexcept { return videoStudio; }

    /** The project as a file: open, save, recent files. Message thread only. */
    mbox::ProjectFiles& getProjectFiles() noexcept { return projectFiles; }

    /** Applies a state restored off the message thread, if any. Message thread only. */
    void applyPendingState();

    // Editor layout, remembered while the plugin instance lives (and saved).
    juce::String lastTabId { "composition" }; // mbox::WidgetInfo::id of the current tab
    int lastEditorWidth = 900, lastEditorHeight = 640;
    /** The tabs in a window of their own. Any thread: some hosts save and restore off the message thread. */
    std::vector<mbox::DetachedTab> getDetachedTabs() const;
    void setDetachedTabs (std::vector<mbox::DetachedTab>);

private:
    void setNote (int note, bool on) noexcept;
    void handleAsyncUpdate() override { applyPendingState(); }

    std::array<std::atomic<std::uint64_t>, 2> heldNotes {};
    mbox::NoteOnLog noteOnLog;
    mbox::AppState appState;
    mbox::spectrum::SpectrumEngine spectrumEngine;
    mbox::spectrum::SpectrumStateSync spectrumSync { appState, spectrumEngine };

    // UI -> audio thread MIDI queue (lock-free, single producer / single consumer).
    static constexpr int kMaxUiMessageBytes = 15; // an MTS single note tuning change is 12
    struct UiMessage
    {
        std::uint8_t size = 0;
        std::array<std::uint8_t, kMaxUiMessageBytes> bytes {};
    };
    juce::AbstractFifo uiMidiFifo { 1024 };
    std::array<UiMessage, 1024> uiMessages {};
    mbox::ManualNoteOutput manualNoteOutput { appState, [this] (const mbox::midi::Message& m) { queueUiMessage (m); } };
    juce::Value soundChoice { juce::var (1) };
    mbox::sound::HostPlayback hostPlayback { appState, soundChoice };
    mbox::AudioAnalysisSession audioAnalysis;
    mbox::sound::AudioExporter audioExporter;
    mbox::video::VideoStudio videoStudio;
    mutable juce::CriticalSection detachedTabsLock;
    std::vector<mbox::DetachedTab> detachedTabs;
    juce::SpinLock pendingStateLock;
    juce::ValueTree pendingState, pendingMidiOutput, pendingVideo;
    bool videoPending = false; // pendingVideo is not valid for a project saved before it existed: the defaults
    int pendingSound = 0; // SoundChoice, 0 = none

    /** The whole state; `forFile`: without the layout of the window. */
    juce::ValueTree createState (bool forFile);
    void restoreState (const juce::ValueTree&, bool fromFile);
    void clearProject();
    juce::ValueTree projectContent() const;
    mbox::ProjectFiles projectFiles { { [this] { return createState (true); }, [this] (const juce::ValueTree& t) { restoreState (t, true); },
                                        [this] { clearProject(); }, [this] { return projectContent(); } } }; // last: it reads the others

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MusicBox2Processor)
};
