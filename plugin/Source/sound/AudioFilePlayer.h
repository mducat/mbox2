#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

#include <atomic>
#include <memory>
#include <vector>

namespace mbox::sound
{

/**
    Plays a loaded recording (mono) on the plugin output, for the "Analyse
    audio" widget. Rendered by the SpectrumEngine with the piano / guitar
    voices, so the spectrogram sees it too.

    UI thread: setRecording() / play() / stop() / getPosition().
    Audio thread: prepare() / render(). The recording is swapped under a spin
    lock that the audio thread only try-locks (it outputs silence for one
    block if it ever meets the UI there); the UI keeps its own reference, so
    the audio thread never frees memory.
*/
class AudioFilePlayer
{
public:
    using Samples = std::shared_ptr<const std::vector<float>>;

    // -- UI thread -------------------------------------------------------------

    /** Replaces the recording (nullptr = none) and stops. */
    void setRecording (Samples samples, double sampleRate);

    /** Starts playing from a position in seconds. */
    void play (double fromSeconds);
    void stop();

    bool isPlaying() const noexcept { return playing.load(); }

    /** Current position in seconds (the audio thread's, ~one block behind). */
    double getPosition() const noexcept { return position.load(); }

    std::atomic<float> gain { 0.8f };

    // -- Audio thread ----------------------------------------------------------

    void prepare (double sampleRate);

    /** Adds the recording to `mono` (numSamples samples). */
    void render (float* mono, int numSamples) noexcept;

private:
    juce::SpinLock lock;
    Samples recording;      // UI-owned, read by the audio thread under `lock`
    double recordingRate = 44100.0;

    std::atomic<double> deviceRate { 44100.0 };
    std::atomic<double> position { 0.0 };   // seconds
    std::atomic<double> seekTo { -1.0 };    // seconds, set by play()
    std::atomic<bool> playing { false };
    double readPosition = 0.0;              // audio thread: in recording samples
    float fade = 0.0f;                      // audio thread: de-click ramp
};

} // namespace mbox::sound
