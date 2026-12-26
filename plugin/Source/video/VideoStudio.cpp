#include "VideoStudio.h"

#include "../state/Localisation.h"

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

    /** Only what differs from the usual values. */
    void save (juce::ValueTree& tree, const std::vector<Parameter>& parameters, const Values& given)
    {
        const auto values = completed (parameters, given);
        for (std::size_t i = 0; i < parameters.size(); ++i)
            if (values[i] != parameters[i].usual)
                tree.setProperty (parameters[i].id, values[i], nullptr);
    }

    Values load (const juce::ValueTree& tree, const std::vector<Parameter>& parameters)
    {
        Values values;
        for (const auto& p : parameters)
            values.push_back (static_cast<float> (tree.getProperty (p.id, p.usual)));
        return completed (parameters, values); // within the ranges, whatever the file says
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

// -- VideoSettings -------------------------------------------------------------------

Style VideoSettings::styleFor (const Motif& m) const
{
    auto complete = style;
    const auto found = own.find (m.id);
    complete.own = found != own.end() ? found->second : Values();
    return complete;
}

juce::ValueTree VideoSettings::toValueTree() const
{
    juce::ValueTree tree ("Video");
    tree.setProperty ("motif", juce::String (motif->id), nullptr);
    tree.setProperty ("palette", static_cast<int> (style.palette), nullptr);
    tree.setProperty ("reaction", style.reaction, nullptr);
    tree.setProperty ("halo", style.halo, nullptr);
    tree.setProperty ("speed", style.speed, nullptr);
    tree.setProperty ("names", style.names, nullptr);
    const auto& size = videoSizes()[static_cast<std::size_t> (formatIndex)];
    tree.setProperty ("width", size.width, nullptr);
    tree.setProperty ("height", size.height, nullptr);
    tree.setProperty ("rate", framesPerSecond, nullptr);
    tree.setProperty ("tempo", tempo, nullptr);
    for (const auto& m : allMotifs())
        if (const auto found = own.find (m.id); found != own.end())
        {
            juce::ValueTree child ("Motif");
            child.setProperty ("id", juce::String (m.id), nullptr); // no parameter has this name (see the tests)
            save (child, m.parameters, found->second);
            if (child.getNumProperties() > 1)
                tree.appendChild (child, nullptr);
        }
    juce::ValueTree effects ("Effects");
    save (effects, effectParameters(), style.effects);
    tree.appendChild (effects, nullptr);
    return tree;
}

VideoSettings VideoSettings::fromValueTree (const juce::ValueTree& tree)
{
    VideoSettings s;
    if (! tree.isValid())
        return s;
    const auto fraction = [&] (const char* id, float usual) { return juce::jlimit (0.0f, 1.0f, static_cast<float> (tree.getProperty (id, usual))); };
    if (const auto* found = findMotif (tree.getProperty ("motif").toString().toStdString()))
        s.motif = found;
    s.style.palette = static_cast<Palette> (juce::jlimit (0, static_cast<int> (Palette::count) - 1, static_cast<int> (tree.getProperty ("palette", 0))));
    s.style.reaction = fraction ("reaction", s.style.reaction);
    s.style.halo = fraction ("halo", s.style.halo);
    s.style.speed = fraction ("speed", s.style.speed);
    s.style.names = tree.getProperty ("names", s.style.names);
    const auto& sizes = videoSizes();
    for (std::size_t i = 0; i < sizes.size(); ++i)
        if (sizes[i].width == static_cast<int> (tree.getProperty ("width")) && sizes[i].height == static_cast<int> (tree.getProperty ("height")))
            s.formatIndex = static_cast<int> (i);
    s.framesPerSecond = static_cast<int> (tree.getProperty ("rate", 30)) == 60 ? 60 : 30;
    s.tempo = juce::jlimit (40.0, 220.0, static_cast<double> (tree.getProperty ("tempo", s.tempo)));
    for (const auto& child : tree)
        if (child.hasType ("Motif"))
            if (const auto* m = findMotif (child.getProperty ("id").toString().toStdString()))
                s.own[m->id] = load (child, m->parameters);
    s.style.effects = load (tree.getChildWithName ("Effects"), effectParameters());
    return s;
}

// -- RenderQueue ---------------------------------------------------------------------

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
        jobs.push_back ({ { ++lastId, file, loc (request.motif->name), Status::waiting, 0.0f, {} }, std::move (sound), request });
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
