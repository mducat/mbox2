#include "AudioFilePlayer.h"

namespace mbox::sound
{

void AudioFilePlayer::setRecording (Samples samples, double sampleRate)
{
    stop();
    Samples old;
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        old = std::move (recording);
        recording = std::move (samples);
        recordingRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    }
    position.store (0.0);
    // `old` is released here, on the UI thread.
}

void AudioFilePlayer::play (double fromSeconds)
{
    seekTo.store (juce::jmax (0.0, fromSeconds));
    position.store (juce::jmax (0.0, fromSeconds));
    playing.store (true);
}

void AudioFilePlayer::stop()
{
    playing.store (false);
}

void AudioFilePlayer::prepare (double sampleRate)
{
    deviceRate.store (sampleRate > 0.0 ? sampleRate : 44100.0);
}

void AudioFilePlayer::render (float* mono, int numSamples) noexcept
{
    const bool wantPlaying = playing.load (std::memory_order_relaxed);
    if (! wantPlaying && fade <= 0.0f)
        return;

    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked() || recording == nullptr || recording->empty())
        return;

    const auto& data = *recording;
    const double rate = deviceRate.load (std::memory_order_relaxed);
    const double step = recordingRate / rate;

    if (const double seek = seekTo.exchange (-1.0); seek >= 0.0)
    {
        readPosition = seek * recordingRate;
        fade = 0.0f;
    }

    const float fadeStep = static_cast<float> (1.0 / (0.005 * rate)); // 5 ms
    const float g = gain.load (std::memory_order_relaxed);
    const auto last = static_cast<double> (data.size() - 1);

    for (int i = 0; i < numSamples; ++i)
    {
        fade = wantPlaying ? juce::jmin (1.0f, fade + fadeStep) : juce::jmax (0.0f, fade - fadeStep);
        if (fade <= 0.0f && ! wantPlaying)
            break;
        if (readPosition >= last)
        {
            playing.store (false);
            fade = 0.0f;
            break;
        }

        const auto index = static_cast<std::size_t> (readPosition);
        const auto frac = static_cast<float> (readPosition - static_cast<double> (index));
        const float v = data[index] + frac * (data[index + 1] - data[index]);
        mono[i] += v * g * fade;
        readPosition += step;
    }

    position.store (readPosition / recordingRate, std::memory_order_relaxed);
}

} // namespace mbox::sound
