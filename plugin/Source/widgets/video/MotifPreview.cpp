#include "MotifPreview.h"

#include "../Widget.h"

namespace mbox
{

namespace
{
    juce::Image toImage (const video::Canvas& canvas)
    {
        juce::Image image (juce::Image::ARGB, canvas.width(), canvas.height(), false, juce::SoftwareImageType());
        const juce::Image::BitmapData data (image, juce::Image::BitmapData::writeOnly);
        canvas.toBgra (data.data, static_cast<std::size_t> (data.lineStride));
        return image;
    }

    int numMotifs() { return static_cast<int> (video::allMotifs().size()); }
}

// -- MotifPainter -------------------------------------------------------------------

MotifPainter::MotifPainter() : juce::Thread (juce::String::fromUTF8 ("Aperçu vidéo")), thumbnails (video::allMotifs().size())
{
    startThread();
}

MotifPainter::~MotifPainter()
{
    cancelPendingUpdate();
    signalThreadShouldExit();
    notify();
    stopThread (5000);
    cancelPendingUpdate();
}

void MotifPainter::draw (const Request& r)
{
    {
        const juce::ScopedLock sl (lock);
        const bool all = pending && request.allThumbnails;
        request = r;
        request.allThumbnails |= all; // a request that was replaced before being drawn
        pending = true;
    }
    notify();
}

void MotifPainter::run()
{
    const juce::ScopedNoDenormals noDenormals;
    double scale = 1.0;
    int nextThumbnail = 0;
    while (! threadShouldExit())
    {
        Request r;
        {
            const juce::ScopedLock sl (lock);
            if (pending)
                r = request;
            pending = false;
        }
        if (r.sound == nullptr || r.motif == nullptr || r.size.x < 2 || r.size.y < 2)
        {
            wait (-1);
            continue;
        }

        const auto start = juce::Time::getMillisecondCounterHiRes();
        video::Canvas canvas (juce::jmax (2, juce::roundToInt (r.size.x * scale)), juce::jmax (2, juce::roundToInt (r.size.y * scale)));
        video::drawFrame (canvas, *r.motif, r.sound->track, r.time, r.style);
        auto image = toImage (canvas);
        const double elapsed = juce::Time::getMillisecondCounterHiRes() - start;
        // About 30 pictures a second, the thumbnail in turn included.
        if (elapsed > 26.0)
            scale = juce::jmax (0.3, scale * 0.85);
        else if (elapsed < 13.0)
            scale = juce::jmin (1.0, scale * 1.08);
        {
            const juce::ScopedLock sl (lock);
            picture = image;
        }
        triggerAsyncUpdate();

        if (r.thumbnailSize.x > 1 && r.thumbnailSize.y > 1)
            for (int i = 0; i < (r.allThumbnails ? numMotifs() : 1) && ! threadShouldExit(); ++i)
            {
                const auto index = static_cast<std::size_t> (nextThumbnail);
                nextThumbnail = (nextThumbnail + 1) % numMotifs();
                // Drawn twice as large: thin lines would vanish at this size.
                video::Canvas small (r.thumbnailSize.x * 2, r.thumbnailSize.y * 2);
                auto style = r.style;
                style.names = false; // unreadable at this size
                video::drawFrame (small, video::allMotifs()[index], r.sound->track, r.time, style);
                auto drawn = toImage (small);
                {
                    const juce::ScopedLock sl (lock);
                    thumbnails[index] = drawn;
                }
                triggerAsyncUpdate();
            }
    }
}

void MotifPainter::handleAsyncUpdate()
{
    juce::Image image;
    std::vector<juce::Image> small (thumbnails.size());
    {
        const juce::ScopedLock sl (lock);
        std::swap (image, picture);
        std::swap (small, thumbnails);
    }
    if (image.isValid() && onPicture)
        onPicture (image);
    for (std::size_t i = 0; i < small.size(); ++i)
        if (small[i].isValid() && onThumbnail)
            onThumbnail (static_cast<int> (i), small[i]);
}

// -- MotifPreview -------------------------------------------------------------------

void MotifPreview::setAspect (int width, int height)
{
    aspectWidth = width;
    aspectHeight = height;
    repaint();
}

void MotifPreview::setPicture (juce::Image image)
{
    picture = std::move (image);
    repaint();
}

void MotifPreview::setCaption (const juce::String& text)
{
    if (caption != text)
    {
        caption = text;
        repaint();
    }
}

juce::Rectangle<int> MotifPreview::pictureArea() const
{
    const auto area = getLocalBounds();
    const double fit = juce::jmin (area.getWidth() / static_cast<double> (aspectWidth), area.getHeight() / static_cast<double> (aspectHeight));
    return area.withSizeKeepingCentre (juce::roundToInt (aspectWidth * fit), juce::roundToInt (aspectHeight * fit));
}

void MotifPreview::paint (juce::Graphics& g)
{
    const auto area = pictureArea();
    g.setColour (juce::Colours::black);
    g.fillRect (area);
    if (picture.isValid())
        g.drawImage (picture, area.toFloat(), juce::RectanglePlacement::stretchToFit);
    if (caption.isNotEmpty())
    {
        auto strip = area.withTrimmedTop (juce::jmax (0, area.getHeight() - 26));
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRect (strip);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText (caption, strip.reduced (8, 0), juce::Justification::centred, 1);
    }
    g.setColour (colours::dim);
    g.drawRect (area);
}

// -- MotifLibrary -------------------------------------------------------------------

MotifLibrary::MotifLibrary() : thumbnails (video::allMotifs().size())
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

juce::Rectangle<int> MotifLibrary::cell (int index) const
{
    const int column = index % columns(), height = (getHeight() - kRowGap) / 2;
    const int left = getWidth() * column / columns(), right = getWidth() * (column + 1) / columns();
    return juce::Rectangle<int> (left, index / columns() * (height + kRowGap), right - left, height).reduced (2, 0);
}

int MotifLibrary::columns()
{
    return (numMotifs() + 1) / 2;
}

juce::Point<int> MotifLibrary::thumbnailSize() const
{
    const auto c = cell (0).withTrimmedBottom (kCaptionHeight);
    return { juce::jmax (0, c.getWidth()), juce::jmax (0, c.getHeight()) };
}

int MotifLibrary::indexAt (juce::Point<int> p) const
{
    for (int i = 0; i < numMotifs(); ++i)
        if (cell (i).contains (p))
            return i;
    return -1;
}

void MotifLibrary::setSelected (const video::Motif* motif)
{
    selected = motif != nullptr ? static_cast<int> (motif - video::allMotifs().data()) : -1;
    repaint();
}

void MotifLibrary::setThumbnail (int motif, juce::Image image)
{
    thumbnails[static_cast<std::size_t> (motif)] = std::move (image);
    repaint (cell (motif));
}

void MotifLibrary::paint (juce::Graphics& g)
{
    for (int i = 0; i < numMotifs(); ++i)
    {
        auto area = cell (i);
        const auto text = area.removeFromBottom (kCaptionHeight);
        const auto& image = thumbnails[static_cast<std::size_t> (i)];
        g.setColour (juce::Colours::black);
        g.fillRect (area);
        if (image.isValid())
            g.drawImage (image, area.toFloat(), juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
        g.setColour (i == selected ? colours::accent : i == hovered ? colours::textDim : colours::dim);
        g.drawRect (area, i == selected ? 2 : 1);
        g.setColour (i == selected ? colours::accent : i == hovered ? colours::text : colours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawFittedText (juce::String::fromUTF8 (video::allMotifs()[static_cast<std::size_t> (i)].name), text, juce::Justification::centred, 1, 0.7f);
    }
}

void MotifLibrary::mouseMove (const juce::MouseEvent& e)
{
    const int now = indexAt (e.getPosition());
    if (now == hovered)
        return;
    hovered = now;
    setTooltip (now < 0 ? juce::String() : juce::String::fromUTF8 (video::allMotifs()[static_cast<std::size_t> (now)].description));
    repaint();
}

void MotifLibrary::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}

void MotifLibrary::mouseDown (const juce::MouseEvent& e)
{
    if (const int i = indexAt (e.getPosition()); i >= 0 && onChoose)
        onChoose (video::allMotifs()[static_cast<std::size_t> (i)]);
}

} // namespace mbox
