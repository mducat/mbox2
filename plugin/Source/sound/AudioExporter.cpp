#include "AudioExporter.h"

#include <juce_audio_formats/juce_audio_formats.h>

namespace mbox::sound
{

AudioExporter::AudioExporter() : juce::Thread ("Export audio") {}

AudioExporter::~AudioExporter()
{
    removeAllChangeListeners();
    stopThread (10000);
}

bool AudioExporter::start (std::vector<NoteEvent> newEvents, double newSampleRate, const juce::File& file)
{
    if (isRunning())
        return false;
    waitForThreadToExit (-1); // the previous export is over, its thread may still be returning

    events = std::move (newEvents);
    sampleRate = newSampleRate;
    {
        const juce::ScopedLock sl (lock);
        outcome = { Status::running, 0.0f, file };
    }
    if (! startThread())
        finish (Status::failed);
    sendChangeMessage();
    return true;
}

AudioExporter::Outcome AudioExporter::getOutcome() const
{
    const juce::ScopedLock sl (lock);
    return outcome;
}

void AudioExporter::finish (Status status, double seconds, float gain)
{
    {
        const juce::ScopedLock sl (lock);
        outcome.status = status;
        outcome.seconds = seconds;
        outcome.gain = gain;
    }
    sendChangeMessage();
}

void AudioExporter::run()
{
    const juce::ScopedNoDenormals noDenormals;

    OfflineRenderOptions options;
    options.sampleRate = sampleRate;
    options.onProgress = [this, shown = -1] (float p) mutable
    {
        if (const int percent = juce::roundToInt (p * 100.0f); percent != shown)
        {
            shown = percent;
            {
                const juce::ScopedLock sl (lock);
                outcome.progress = p;
            }
            sendChangeMessage();
        }
        return ! threadShouldExit();
    };

    const auto rendered = renderOffline (std::move (events), options);
    events = {};
    if (rendered.cancelled)
        return finish (Status::cancelled);

    const bool written = ! rendered.samples.empty() && writeWav (rendered.samples, sampleRate, getOutcome().file);
    finish (written ? Status::done : Status::failed, rendered.seconds(), rendered.gain);
}

bool AudioExporter::writeWav (const std::vector<float>& samples, double rate, const juce::File& file)
{
    // Next to the target, then moved over it: a failure never leaves half a file.
    const juce::TemporaryFile temporary (file);
    {
        std::unique_ptr<juce::OutputStream> stream = temporary.getFile().createOutputStream();
        if (stream == nullptr)
            return false;
        juce::WavAudioFormat wav;
        const auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions {}
                                                             .withSampleRate (rate)
                                                             .withNumChannels (1)
                                                             .withBitsPerSample (kBitsPerSample));
        if (writer == nullptr)
            return false;
        const float* const channels[] { samples.data() };
        if (! writer->writeFromFloatArrays (channels, 1, static_cast<int> (samples.size())) || ! writer->flush())
            return false;
    }
    return temporary.overwriteTargetFileWithTemporary();
}

} // namespace mbox::sound
