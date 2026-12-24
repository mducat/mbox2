#include "mbox/video/Mp4Writer.h"

#include <mbox/analysis/Transcription.h> // resample

#include <algorithm>
#include <cmath>

namespace mbox::video
{

int VideoFormat::bitRate() const noexcept
{
    // 10 Mbit/s in 1080p at 30 frames per second. Smaller pictures need more
    // bits per pixel; twice the frames do not need twice the bits, they differ less.
    const double pixels = static_cast<double> (width) * height / (1920.0 * 1080.0);
    return static_cast<int> (std::clamp (10.0e6 * std::pow (pixels, 0.75) * std::pow (std::max (1, framesPerSecond) / 30.0, 0.6), 1.0e6, 60.0e6));
}

Soundtrack Soundtrack::fromFloat (const std::vector<std::vector<float>>& channels, double sampleRate)
{
    Soundtrack out;
    if (channels.empty() || channels.front().empty() || sampleRate <= 0.0)
        return out;

    const bool kept = sampleRate == 44100.0 || sampleRate == 48000.0;
    out.sampleRate = kept ? static_cast<int> (sampleRate) : 48000;
    out.channels = static_cast<int> (std::min<std::size_t> (2, channels.size()));

    std::vector<std::vector<float>> converted;
    std::size_t length = 0;
    for (int c = 0; c < out.channels; ++c)
    {
        const auto& in = channels[static_cast<std::size_t> (c)];
        converted.push_back (kept ? in : analysis::resample (in, sampleRate, out.sampleRate));
        length = c == 0 ? converted.back().size() : std::min (length, converted.back().size());
    }

    const auto stride = static_cast<std::size_t> (out.channels);
    out.samples.resize (length * stride);
    for (std::size_t c = 0; c < stride; ++c)
        for (std::size_t i = 0; i < length; ++i)
            out.samples[i * stride + c] = static_cast<std::int16_t> (std::lround (std::clamp (converted[c][i], -1.0f, 1.0f) * 32767.0f));
    return out;
}

} // namespace mbox::video
