#include "mbox/video/VideoRenderer.h"
#include "mbox/i18n/Translation.h"

#ifdef _WIN32
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
#endif

#include <algorithm>
#include <atomic>
#include <cmath>
#include <thread>

namespace mbox::video
{

namespace
{
    /** The drawing takes every core for minutes: the DAW and its sound go first. */
    void lowerThreadPriority()
    {
       #ifdef _WIN32
        ::SetThreadPriority (::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
       #endif
    }
}

RenderResult renderVideo (const RenderRequest& request, const FeatureTrack& track, const std::vector<std::vector<float>>& channels, double sampleRate,
                          const std::filesystem::path& file, const std::function<bool (float)>& progress)
{
    RenderResult result;
    const auto& format = request.format;
    if (request.motif == nullptr || track.empty() || format.width < 2 || format.height < 2 || (format.width | format.height) % 2 != 0 || format.framesPerSecond < 1)
    {
        result.error = tr ("Rien à dessiner");
        return result;
    }

    const double start = std::clamp (request.start, 0.0, track.duration());
    const double end = request.end > start ? std::min (request.end, track.duration()) : track.duration();
    const int total = static_cast<int> (std::ceil ((end - start) * format.framesPerSecond));
    if (total <= 0)
    {
        result.error = tr ("Rien à dessiner");
        return result;
    }

    std::vector<std::vector<float>> excerpt;
    for (const auto& channel : channels)
    {
        const auto size = static_cast<double> (channel.size());
        const auto from = static_cast<std::ptrdiff_t> (std::min (size, start * sampleRate));
        const auto to = static_cast<std::ptrdiff_t> (std::min (size, end * sampleRate));
        excerpt.emplace_back (channel.begin() + from, channel.begin() + to);
    }

    // Under another name until it is complete: a failure never leaves half a file, nor replaces a good one.
    auto partial = file;
    partial.replace_extension (".partiel.mp4");
    std::error_code ignored;
    auto discard = [&] { std::filesystem::remove (partial, ignored); };

    auto writer = Mp4Writer::open (partial, format, Soundtrack::fromFloat (excerpt, sampleRate), result.error);
    if (writer == nullptr)
    {
        discard();
        return result;
    }

    // Two batches in turn: one is drawn while the other is encoded.
    const int workers = static_cast<int> (std::clamp (std::thread::hardware_concurrency(), 2u, 17u)) - 1;
    const int batchSize = workers * 2;
    struct Batch
    {
        std::vector<std::vector<std::uint8_t>> pictures;
        std::vector<std::thread> threads;
        std::atomic<int> next { 0 };
        int first = 0, count = 0;
    };
    Batch batches[2];
    for (auto& b : batches)
        b.pictures.assign (static_cast<std::size_t> (batchSize), std::vector<std::uint8_t> (format.frameBytes()));
    std::vector<Canvas> canvases;
    for (int i = 0; i < workers; ++i)
        canvases.emplace_back (format.width, format.height);

    auto draw = [&] (Batch& b, int first)
    {
        b.first = first;
        b.count = std::clamp (total - first, 0, batchSize);
        b.next.store (0);
        for (int i = 0; i < std::min (workers, b.count); ++i)
            b.threads.emplace_back ([&b, &canvas = canvases[static_cast<std::size_t> (i)], &request, &track, start]
            {
                lowerThreadPriority();
                for (int k; (k = b.next.fetch_add (1)) < b.count;)
                {
                    drawFrame (canvas, *request.motif, track, start + static_cast<double> (b.first + k) / request.format.framesPerSecond, request.style);
                    canvas.toNv12 (b.pictures[static_cast<std::size_t> (k)].data());
                }
            });
    };
    auto wait = [] (Batch& b)
    {
        for (auto& t : b.threads)
            t.join();
        b.threads.clear();
    };

    int current = 0;
    bool going = true;
    draw (batches[0], 0);
    while (going && batches[current].count > 0)
    {
        Batch &ready = batches[current], &following = batches[1 - current];
        wait (ready);
        draw (following, ready.first + ready.count);
        for (int k = 0; k < ready.count && going; ++k)
        {
            if (! writer->write (ready.pictures[static_cast<std::size_t> (k)]))
            {
                result.error = writer->getError();
                going = false;
            }
            else if (++result.frames; progress && ! progress (static_cast<float> (result.frames) / static_cast<float> (total)))
            {
                result.cancelled = true;
                going = false;
            }
        }
        current = 1 - current;
    }
    for (auto& b : batches)
    {
        b.next.store (b.count);
        wait (b);
    }

    if (going && ! writer->finish())
    {
        result.error = writer->getError();
        going = false;
    }
    writer.reset(); // closes the file
    if (! going)
    {
        discard();
        return result;
    }

    std::error_code failure;
    std::filesystem::rename (partial, file, failure); // replaces an older file
    if (failure)
    {
        discard();
        result.error = tr ("Impossible d'écrire le fichier (ouvert dans un autre programme ?)");
        return result;
    }
    result.ok = true;
    return result;
}

} // namespace mbox::video
