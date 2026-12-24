#pragma once

#include "InstrumentPlayer.h"
#include "../state/AppState.h"

#include <mbox/sound/TransportFollower.h>

#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <vector>

namespace mbox::sound
{

/**
    Plays the composition (or the voices of the "Rythmes" tab) along with the
    DAW: at its tempo, from its position, through its loops and jumps, as set
    by AppState::getHostSync. Owned by the processor, so it plays with the
    editor closed and in offline exports.

    Message thread: whatever changes in the piece, the notes are written again
    (once per burst of changes) and handed to the audio thread, which goes on
    from where it is. Audio thread: process(), before InstrumentPlayer::render.
*/
class HostPlayback final : private AppState::Listener,
                           private juce::Value::Listener,
                           private juce::AsyncUpdater
{
public:
    /** `soundChoice`: the shared SoundChoice of the "Son" boxes (piano, guitar, muted). */
    HostPlayback (AppState&, const juce::Value& soundChoice);
    ~HostPlayback() override;

    // -- Audio thread ----------------------------------------------------------

    /** Forgets the transport (the audio restarts). */
    void prepare() noexcept { follower.reset(); }

    void process (juce::AudioPlayHead*, int numSamples, double sampleRate, InstrumentPlayer&);

    // -- Message thread ----------------------------------------------------------

    struct Status
    {
        bool available = false; // a DAW gives its position (and audio is running)
        bool playing = false;
        double bpm = 0.0;       // quarter notes per minute
        double position = 0.0;  // quarter notes
        double barStart = 0.0;  // start of the DAW's current bar, quarter notes
    };
    Status getStatus() const noexcept;

    /** Position of the DAW in what is played, in quarter notes; -1 outside of it or when it is stopped. */
    double getLocalPosition() const noexcept;

    /** Chord of the progression at that position, -1 if none (or when the rhythms are played). */
    int getPlayingChord() const noexcept;

    /** Writes the notes now if a change is waiting. */
    void update() { handleUpdateNowIfNeeded(); }

private:
    struct Program
    {
        bool active = false;
        Sequence sequence;
    };
    struct Step { int chord; double end; };

    void appStateChanged (AppState&, int changes) override;
    void valueChanged (juce::Value&) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;

    AppState& state;
    juce::Value soundChoice;

    juce::SpinLock programLock; // held by the message thread only for a swap
    Program program;
    TransportFollower follower;
    bool wasActive = false;
    double lastBpm = 120.0;

    // What the message thread knows of the program: the same without its notes, and the chords.
    Sequence outline;
    bool outlineActive = false;
    std::vector<Step> steps;

    std::atomic<double> hostBpm { 0.0 }, hostPosition { 0.0 }, hostBarStart { 0.0 };
    std::atomic<bool> hostPlaying { false };
    std::atomic<juce::uint32> hostSeen { 0 }; // Time::getMillisecondCounter of the last position, 0 = never

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HostPlayback)
};

} // namespace mbox::sound
