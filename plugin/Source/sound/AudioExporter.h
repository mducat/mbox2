#pragma once

#include <mbox/sound/OfflineRender.h>

#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <atomic>
#include <vector>

namespace mbox::sound
{

/**
    Renders notes with the piano / guitar / percussion voices and writes them
    to a WAV file (mono, 24 bits), on a background thread. Owned by the
    processor, so that an export goes on when the plugin window is closed.

    Listeners are told (on the message thread) when the progress or the
    outcome changes. Everything else is called on the message thread.
*/
class AudioExporter final : public juce::ChangeBroadcaster,
                            private juce::Thread
{
public:
    enum class Status { idle, running, done, failed, cancelled };

    struct Outcome
    {
        Status status = Status::idle;
        float progress = 0.0f; // running: 0..1
        juce::File file;
        double seconds = 0.0;  // done: length of the file
        float gain = 1.0f;     // done: applied to avoid clipping (1 = as played live)
    };

    AudioExporter();
    ~AudioExporter() override;

    /**
        Starts writing `file` (replaced once the rendering is complete, left
        alone if it fails). The events are timed in samples at `sampleRate`.
        False, with nothing changed, when an export is already running.
    */
    bool start (std::vector<NoteEvent> events, double sampleRate, const juce::File& file);

    void cancel() { signalThreadShouldExit(); }
    bool isRunning() const { return getOutcome().status == Status::running; }
    Outcome getOutcome() const;

    static constexpr int kBitsPerSample = 24;

private:
    void run() override;
    void finish (Status, double seconds = 0.0, float gain = 1.0f);
    static bool writeWav (const std::vector<float>& samples, double sampleRate, const juce::File&);

    // Set by start() before the thread runs, then used by the thread only.
    std::vector<NoteEvent> events;
    double sampleRate = 44100.0;

    juce::CriticalSection lock;
    Outcome outcome;
};

} // namespace mbox::sound
