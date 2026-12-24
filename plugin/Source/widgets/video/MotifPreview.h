#pragma once

#include "../../video/VideoStudio.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <memory>
#include <vector>

namespace mbox
{

/**
    Draws the frames of the preview and of the thumbnails on its own thread, so
    that a heavy motif never holds the interface up. Only the latest request
    counts. When the pictures take too long, they get smaller.
*/
class MotifPainter final : private juce::Thread,
                           private juce::AsyncUpdater
{
public:
    struct Request
    {
        std::shared_ptr<const video::VideoSound> sound;
        const video::Motif* motif = nullptr;
        video::Style style;
        double time = 0.0;
        juce::Point<int> size;          // of the large picture, in pixels
        juce::Point<int> thumbnailSize; // empty: none wanted
        bool allThumbnails = false;     // redraw them all rather than one in turn
    };

    MotifPainter();
    ~MotifPainter() override;

    void draw (const Request&);

    // Called on the message thread.
    std::function<void (juce::Image)> onPicture;
    std::function<void (int motif, juce::Image)> onThumbnail;

private:
    void run() override;
    void handleAsyncUpdate() override;

    juce::CriticalSection lock;
    Request request;
    bool pending = false;
    juce::Image picture;
    std::vector<juce::Image> thumbnails;
};

/** The large picture, letterboxed in the shape of the video. */
class MotifPreview final : public juce::Component
{
public:
    MotifPreview() { setInterceptsMouseClicks (false, false); }

    void setAspect (int width, int height);
    void setPicture (juce::Image);
    void setCaption (const juce::String&); // over the picture, e.g. while there is no sound

    juce::Rectangle<int> pictureArea() const;
    void paint (juce::Graphics&) override;

private:
    juce::Image picture;
    juce::String caption;
    int aspectWidth = 16, aspectHeight = 9;
};

/** The library: one thumbnail per motif, on two rows. A click chooses it. */
class MotifLibrary final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    MotifLibrary();

    void setSelected (const video::Motif*);
    void setThumbnail (int motif, juce::Image);
    juce::Point<int> thumbnailSize() const;

    std::function<void (const video::Motif&)> onChoose;

    static constexpr int kCaptionHeight = 16, kRowGap = 4;
    static int columns();
    static int heightFor (int thumbnailHeight) { return 2 * (thumbnailHeight + kCaptionHeight) + kRowGap; }

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    juce::Rectangle<int> cell (int index) const;
    int indexAt (juce::Point<int>) const;

    std::vector<juce::Image> thumbnails;
    int selected = 0, hovered = -1;
};

} // namespace mbox
