#pragma once

#include "mbox/video/FeatureTrack.h"
#include "mbox/video/Motifs.h"
#include "mbox/video/Mp4Writer.h"

#include <filesystem>
#include <functional>
#include <string>

namespace mbox::video
{

struct RenderRequest
{
    const Motif* motif = nullptr;
    Style style;
    VideoFormat format;
    double start = 0.0, end = 0.0; // seconds of the recording; end <= start: up to its end
};

struct RenderResult
{
    bool ok = false, cancelled = false;
    std::string error; // UTF-8, French
    int frames = 0;
};

/**
    Draws and encodes a whole video, frames spread over every core but one.
    `channels` is the sound of the whole recording (1 or 2 channels). The file
    only appears under its name once complete. Blocking: call it from a
    background thread. `progress` (0..1, on the calling thread) returns false to cancel.
*/
RenderResult renderVideo (const RenderRequest&, const FeatureTrack&, const std::vector<std::vector<float>>& channels, double sampleRate,
                          const std::filesystem::path& file, const std::function<bool (float)>& progress = {});

} // namespace mbox::video
