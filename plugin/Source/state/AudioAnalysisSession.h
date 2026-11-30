#pragma once

#include <mbox/analysis/Transcription.h>

#include <juce_core/juce_core.h>

#include <memory>
#include <optional>
#include <vector>

namespace mbox
{

/**
    The recording loaded in the "Analyse audio" widget and its transcription.
    Owned by the processor so that closing and reopening the plugin window
    keeps them (not saved with the project: audio files can be large).
    Message thread only.
*/
struct AudioAnalysisSession
{
    juce::File file;
    std::shared_ptr<const std::vector<float>> samples; // mono
    double sampleRate = 0.0;

    std::optional<analysis::Transcription> transcription;
    analysis::TranscriptionOptions options;

    double duration() const noexcept { return samples != nullptr && sampleRate > 0.0 ? static_cast<double> (samples->size()) / sampleRate : 0.0; }
};

} // namespace mbox
