#include "mbox/sound/OfflineRender.h"

#include <algorithm>
#include <cmath>
#include <memory>

namespace mbox::sound
{

OfflineRenderResult renderOffline (std::vector<NoteEvent> events, const OfflineRenderOptions& options)
{
    OfflineRenderResult result;
    result.sampleRate = options.sampleRate;

    std::erase_if (events, [] (const NoteEvent& e) { return e.instrument != Instrument::drum && ! (e.frequencyHz > 0.0); });
    if (events.empty() || ! (options.sampleRate > 0.0))
        return result;

    for (auto& e : events)
        e.startSample = std::max<std::int64_t> (0, e.startSample);
    std::stable_sort (events.begin(), events.end(), [] (const NoteEvent& a, const NoteEvent& b) { return a.startSample < b.startSample; });

    std::int64_t lastRelease = 0;
    for (const auto& e : events)
        lastRelease = std::max (lastRelease, e.startSample + std::max<std::int64_t> (0, e.lengthSamples));
    const auto tail = static_cast<std::int64_t> (std::max (0.0, options.maxTailSeconds) * options.sampleRate);
    const std::int64_t limit = lastRelease + tail;

    const auto pool = std::make_unique<VoicePool>(); // large: not on the stack
    pool->prepare (options.sampleRate);

    constexpr std::int64_t block = 4096;
    auto& out = result.samples;
    std::size_t next = 0;
    std::int64_t pos = 0;
    while (pos < limit)
    {
        const auto count = std::min (block, limit - pos);

        // The events of this block. Should there be more than the pool can hold (thousands in 0.1 s), the rest is dropped by queue().
        for (; next < events.size() && events[next].startSample < pos + count; ++next)
        {
            auto e = events[next];
            e.startSample -= pos;
            pool->queue (e);
        }

        out.resize (static_cast<std::size_t> (pos + count), 0.0f);
        pool->render (out.data() + pos, static_cast<int> (count));
        pos += count;

        if (options.onProgress && ! options.onProgress (static_cast<float> (std::min (1.0, static_cast<double> (pos) / static_cast<double> (std::max<std::int64_t> (1, lastRelease))))))
        {
            result.cancelled = true;
            out.clear();
            return result;
        }
        if (next == events.size() && pool->numActiveVoices() == 0 && pos >= lastRelease)
            break;
    }

    // Cut while something still rings: fade out instead of a click.
    if (pool->numActiveVoices() > 0)
    {
        const auto fade = std::min<std::size_t> (out.size(), static_cast<std::size_t> (std::min (0.5, options.maxTailSeconds) * options.sampleRate));
        for (std::size_t i = 0; i < fade; ++i)
            out[out.size() - 1 - i] *= static_cast<float> (i) / static_cast<float> (fade);
    }

    if (options.ceiling > 0.0f)
    {
        float peak = 0.0f;
        for (const float s : out)
            peak = std::max (peak, std::abs (s));
        if (peak > options.ceiling)
        {
            result.gain = options.ceiling / peak;
            for (auto& s : out)
                s *= result.gain;
        }
    }
    return result;
}

} // namespace mbox::sound
