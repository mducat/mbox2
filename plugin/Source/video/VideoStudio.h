#pragma once

#include <mbox/video/VideoRenderer.h>

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include <memory>
#include <vector>

namespace mbox::video
{

/** A sound ready to be drawn. Never changes once made: the preview and the renders share it. */
struct VideoSound
{
    juce::String name;
    juce::File file;                          // empty for the composition
    std::vector<std::vector<float>> channels; // 1 or 2
    std::shared_ptr<const std::vector<float>> mono;
    double sampleRate = 0.0;
    FeatureTrack track;
};

/** What is chosen in the tab. */
struct VideoSettings
{
    const Motif* motif = &allMotifs().front();
    Style style;
    int formatIndex = 0; // in videoSizes()
    int framesPerSecond = 30;
    double tempo = 90.0; // of the composition, when it is the sound
};

struct VideoSize
{
    const char* name; // UTF-8
    int width, height;
};

const std::vector<VideoSize>& videoSizes();

/**
    Renders videos one after the other, in the background. Listeners are told
    (on the message thread) when a render progresses or ends. Everything is
    called on the message thread.
*/
class RenderQueue final : public juce::ChangeBroadcaster,
                          private juce::Thread
{
public:
    enum class Status { waiting, running, done, failed, cancelled };

    struct Item
    {
        int id = 0;
        juce::File file;
        juce::String motif;
        Status status = Status::waiting;
        float progress = 0.0f;
        juce::String error;
    };

    RenderQueue();
    ~RenderQueue() override;

    void add (std::shared_ptr<const VideoSound>, const RenderRequest&, const juce::File&);

    /** Stops a render, or takes it off the queue before its turn. */
    void cancel (int id);

    /** Forgets the renders that are over (the files stay). */
    void clearFinished();

    /** Oldest first. */
    std::vector<Item> getItems() const;

    /** A render waiting or running already writes this file. */
    bool isWriting (const juce::File&) const;

private:
    struct Job
    {
        Item item;
        std::shared_ptr<const VideoSound> sound;
        RenderRequest request;
    };

    void run() override;

    juce::CriticalSection lock;
    std::vector<Job> jobs;
};

/** State of the "Vidéo" tab, owned by the processor so that closing the window keeps it. */
struct VideoStudio
{
    std::shared_ptr<const VideoSound> sound; // nullptr: none chosen yet
    VideoSettings settings;
    RenderQueue queue;
};

} // namespace mbox::video
