#include "VideoStudio.h"

#include <algorithm>

namespace mbox::video
{

namespace
{
    std::filesystem::path pathOf (const juce::File& file)
    {
       #if JUCE_WINDOWS
        return { file.getFullPathName().toWideCharPointer() };
       #else
        return { file.getFullPathName().toStdString() };
       #endif
    }

    bool isOver (RenderQueue::Status s)
    {
        return s != RenderQueue::Status::waiting && s != RenderQueue::Status::running;
    }
}

const std::vector<VideoSize>& videoSizes()
{
    static const std::vector<VideoSize> list {
        { "Paysage 1920 × 1080", 1920, 1080 },
        { "Portrait 1080 × 1920", 1080, 1920 },
        { "Carré 1080 × 1080", 1080, 1080 },
        { "Paysage 1280 × 720", 1280, 720 },
        { "Paysage 4K 3840 × 2160", 3840, 2160 },
    };
    return list;
}

RenderQueue::RenderQueue() : juce::Thread ("Rendu video") {}

RenderQueue::~RenderQueue()
{
    removeAllChangeListeners();
    stopThread (20000);
}

void RenderQueue::add (std::shared_ptr<const VideoSound> sound, const RenderRequest& request, const juce::File& file)
{
    static int lastId = 0;
    {
        const juce::ScopedLock sl (lock);
        jobs.push_back ({ { ++lastId, file, juce::String::fromUTF8 (request.motif->name), Status::waiting, 0.0f, {} }, std::move (sound), request });
    }
    startThread (juce::Thread::Priority::low); // does nothing when it already runs
    notify();
    sendChangeMessage();
}

void RenderQueue::cancel (int id)
{
    {
        const juce::ScopedLock sl (lock);
        for (auto& job : jobs)
            if (job.item.id == id && ! isOver (job.item.status))
                job.item.status = Status::cancelled; // the running one notices at its next frame
    }
    sendChangeMessage();
}

void RenderQueue::clearFinished()
{
    {
        const juce::ScopedLock sl (lock);
        std::erase_if (jobs, [] (const Job& j) { return isOver (j.item.status); });
    }
    sendChangeMessage();
}

std::vector<RenderQueue::Item> RenderQueue::getItems() const
{
    const juce::ScopedLock sl (lock);
    std::vector<Item> items;
    for (const auto& job : jobs)
        items.push_back (job.item);
    return items;
}

bool RenderQueue::isWriting (const juce::File& file) const
{
    const juce::ScopedLock sl (lock);
    return std::any_of (jobs.begin(), jobs.end(), [&] (const Job& j) { return j.item.file == file && ! isOver (j.item.status); });
}

void RenderQueue::run()
{
    const juce::ScopedNoDenormals noDenormals;
    while (! threadShouldExit())
    {
        Job job;
        {
            const juce::ScopedLock sl (lock);
            const auto next = std::find_if (jobs.begin(), jobs.end(), [] (const Job& j) { return j.item.status == Status::waiting; });
            if (next != jobs.end())
            {
                next->item.status = Status::running;
                job = *next;
            }
        }
        if (job.sound == nullptr)
        {
            wait (-1);
            continue;
        }
        sendChangeMessage();

        // The list may change meanwhile: the job is found again by its id.
        const auto withItem = [this, id = job.item.id] (auto&& action)
        {
            const juce::ScopedLock sl (lock);
            const auto it = std::find_if (jobs.begin(), jobs.end(), [id] (const Job& j) { return j.item.id == id; });
            return it != jobs.end() && action (*it);
        };

        const auto result = renderVideo (job.request, job.sound->track, job.sound->channels, job.sound->sampleRate, pathOf (job.item.file),
                                         [&, shown = -1] (float p) mutable
        {
            const bool wanted = withItem ([p] (Job& j) { j.item.progress = p; return j.item.status == Status::running; });
            if (const int percent = static_cast<int> (p * 100.0f); percent != shown)
            {
                shown = percent;
                sendChangeMessage();
            }
            return wanted && ! threadShouldExit();
        });

        withItem ([&] (Job& j)
        {
            j.item.status = result.ok ? Status::done : result.cancelled ? Status::cancelled : Status::failed;
            j.item.error = juce::String::fromUTF8 (result.error.c_str());
            j.sound.reset();
            return true;
        });
        sendChangeMessage();
    }
}

} // namespace mbox::video
