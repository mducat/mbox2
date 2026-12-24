#pragma once

#include <mbox/sound/Instruments.h>

#include <functional>
#include <vector>

namespace mbox::sound
{

struct OfflineRenderOptions
{
    double sampleRate = 44100.0;

    /** Longest ring-out kept after the last note is released (it usually dies out well before). */
    double maxTailSeconds = 12.0;

    /**
        Highest peak allowed, as a linear gain. A louder mix is turned down as
        a whole (no clipping, no change of its dynamics); a softer one keeps
        the level it has when played live. <= 0: no limit.
    */
    float ceiling = 0.891f; // -1 dBFS

    /** Called regularly with the progress (0..1); returning false cancels the rendering. */
    std::function<bool (float)> onProgress;
};

struct OfflineRenderResult
{
    std::vector<float> samples; // mono
    double sampleRate = 0.0;
    float gain = 1.0f;          // applied to stay under the ceiling (1 = as played live)
    bool cancelled = false;

    double seconds() const noexcept { return sampleRate > 0.0 ? static_cast<double> (samples.size()) / sampleRate : 0.0; }
};

/**
    Renders notes with the voices of VoicePool (same sounds as the live
    preview) as fast as the machine allows. The notes carry frequencies in Hz,
    so any tuning is exact. Unlike the live player, the number of notes is not
    limited: they are handed to the pool as their time comes.

    NoteEvent::startSample is counted from the start of the file, at
    options.sampleRate; the events can be in any order. The file stops when the
    last voice has died out, at most maxTailSeconds after the last release (it
    is then faded out). No events: no samples. The same events always give the
    same samples.
*/
OfflineRenderResult renderOffline (std::vector<NoteEvent> events, const OfflineRenderOptions& options = {});

} // namespace mbox::sound
