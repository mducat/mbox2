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
        video::VideoSettings settings;  // the motif chosen, and how to draw it and the others
        double time = 0.0;
        juce::Point<int> size;          // of the large picture, in pixels
        juce::Point<int> thumbnailSize;
        std::vector<int> thumbnails;    // the motifs to draw small as well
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

/**
    The library: a button per family, then the thumbnails, as many to a row as
    there is room for. The rest is reached by scrolling, so that the list can grow.
    A click chooses a motif.
*/
class MotifLibrary final : public juce::Component
{
public:
    MotifLibrary();
    ~MotifLibrary() override;

    /** Scrolls to the motif when it was not the one selected. */
    void setSelected (const video::Motif*);
    void setThumbnail (int motif, juce::Image);

    juce::Point<int> thumbnailSize() const;
    std::vector<int> motifsInView() const; // the only ones worth drawing

    std::function<void (const video::Motif&)> onChoose;
    std::function<void()> onViewChanged; // other motifs came into view

    /** Height that shows whole rows, for a given width: two of them if they fit in `most`, else one. */
    static int heightFor (int width, int most);

    void resized() override;

private:
    class Grid;
    struct View final : public juce::Viewport
    {
        std::function<void()> onMove;
        void visibleAreaChanged (const juce::Rectangle<int>&) override { if (onMove) onMove(); }
    };

    void showFamily (int family); // -1: all of them

    std::vector<std::unique_ptr<juce::TextButton>> families;
    std::unique_ptr<Grid> grid;
    View view;
};

} // namespace mbox
