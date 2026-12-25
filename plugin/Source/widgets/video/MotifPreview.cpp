#include "MotifPreview.h"

#include "../Widget.h"

#include <algorithm>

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
        if (r.sound == nullptr || r.size.x < 2 || r.size.y < 2)
        {
            wait (-1);
            continue;
        }

        const auto start = juce::Time::getMillisecondCounterHiRes();
        video::Canvas canvas (juce::jmax (2, juce::roundToInt (r.size.x * scale)), juce::jmax (2, juce::roundToInt (r.size.y * scale)));
        video::drawFrame (canvas, *r.settings.motif, r.sound->track, r.time, r.settings.styleFor (*r.settings.motif));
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

        const auto wanted = static_cast<int> (r.thumbnails.size());
        if (wanted > 0 && r.thumbnailSize.x > 1 && r.thumbnailSize.y > 1)
            for (int i = 0; i < (r.allThumbnails ? wanted : 1) && ! threadShouldExit(); ++i)
            {
                nextThumbnail = (nextThumbnail + 1) % wanted;
                const auto index = static_cast<std::size_t> (r.thumbnails[static_cast<std::size_t> (nextThumbnail)]);
                // Drawn twice as large: thin lines would vanish at this size.
                video::Canvas small (r.thumbnailSize.x * 2, r.thumbnailSize.y * 2);
                const auto& motif = video::allMotifs()[index];
                auto style = r.settings.styleFor (motif);
                style.names = false; // unreadable at this size
                style.effects.clear(); // the shapes, to tell the motifs apart
                video::drawFrame (small, motif, r.sound->track, r.time, style);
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

namespace
{
    constexpr int kCaptionHeight = 16, kGap = 4, kFamilyHeight = 24, kScrollBar = 8;
    constexpr int kIdealWidth = 112; // of a thumbnail

    int columnsFor (int width) { return juce::jmax (2, width / kIdealWidth); }
    int rowHeightFor (int width) { return (width / columnsFor (width) - kGap) * 9 / 16 + kCaptionHeight + kGap; }
}

/** The thumbnails of the family shown. */
class MotifLibrary::Grid final : public juce::Component,
                                 public juce::SettableTooltipClient
{
public:
    explicit Grid (MotifLibrary& l) : owner (l), images (video::allMotifs().size())
    {
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }

    void setFamily (int family)
    {
        shown.clear();
        for (int i = 0; i < numMotifs(); ++i)
            if (family < 0 || static_cast<int> (motif (i).family) == family)
                shown.push_back (i);
        hovered = -1;
        repaint();
    }

    void setWidth (int width)
    {
        const int columns = columnsFor (width), rows = (static_cast<int> (shown.size()) + columns - 1) / columns;
        setSize (width, rows * rowHeightFor (width));
    }

    /** Of the motif shown in that place. */
    juce::Rectangle<int> cell (int place) const
    {
        const int columns = columnsFor (getWidth()), height = rowHeightFor (getWidth());
        const int left = getWidth() * (place % columns) / columns, right = getWidth() * (place % columns + 1) / columns;
        return { left, place / columns * height, right - left - kGap, height - kGap };
    }

    int placeOf (int index) const
    {
        const auto found = std::find (shown.begin(), shown.end(), index);
        return found != shown.end() ? static_cast<int> (found - shown.begin()) : -1;
    }

    void paint (juce::Graphics& g) override
    {
        for (int place = 0; place < static_cast<int> (shown.size()); ++place)
        {
            auto area = cell (place);
            if (! g.clipRegionIntersects (area))
                continue;
            const int i = shown[static_cast<std::size_t> (place)];
            const auto text = area.removeFromBottom (kCaptionHeight);
            const auto& image = images[static_cast<std::size_t> (i)];
            g.setColour (juce::Colours::black);
            g.fillRect (area);
            if (image.isValid())
                g.drawImage (image, area.toFloat(), juce::RectanglePlacement::centred | juce::RectanglePlacement::fillDestination);
            g.setColour (i == selected ? colours::accent : i == hovered ? colours::textDim : colours::dim);
            g.drawRect (area, i == selected ? 2 : 1);
            g.setColour (i == selected ? colours::accent : i == hovered ? colours::text : colours::textDim);
            g.setFont (juce::FontOptions (11.0f));
            g.drawFittedText (juce::String::fromUTF8 (motif (i).name), text, juce::Justification::centred, 1, 0.7f);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const int now = indexAt (e.getPosition());
        if (now == hovered)
            return;
        hovered = now;
        setTooltip (now < 0 ? juce::String() : juce::String::fromUTF8 (motif (now).description));
        repaint();
    }

    void mouseExit (const juce::MouseEvent&) override
    {
        hovered = -1;
        repaint();
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const int i = indexAt (e.getPosition()); i >= 0 && owner.onChoose)
            owner.onChoose (motif (i));
    }

    static const video::Motif& motif (int index) { return video::allMotifs()[static_cast<std::size_t> (index)]; }

    MotifLibrary& owner;
    std::vector<juce::Image> images; // of every motif, shown or not
    std::vector<int> shown;          // indices of motifs
    int selected = -1, hovered = -1;

private:
    int indexAt (juce::Point<int> p) const
    {
        for (int place = 0; place < static_cast<int> (shown.size()); ++place)
            if (cell (place).contains (p))
                return shown[static_cast<std::size_t> (place)];
        return -1;
    }
};

MotifLibrary::MotifLibrary() : grid (std::make_unique<Grid> (*this))
{
    for (int f = -1; f < static_cast<int> (video::Family::count); ++f)
    {
        auto button = std::make_unique<juce::TextButton> (f < 0 ? juce::String ("Tous") : juce::String::fromUTF8 (video::familyName (static_cast<video::Family> (f))));
        button->setClickingTogglesState (true);
        button->setRadioGroupId (1);
        button->setColour (juce::TextButton::buttonOnColourId, colours::accent.withAlpha (0.45f));
        button->onClick = [this, f, b = button.get()]
        {
            if (b->getToggleState())
                showFamily (f);
        };
        addAndMakeVisible (*button);
        families.push_back (std::move (button));
    }
    families.front()->setToggleState (true, juce::dontSendNotification);
    grid->setFamily (-1);

    view.setViewedComponent (grid.get(), false);
    view.setScrollBarsShown (true, false);
    view.setScrollBarThickness (kScrollBar);
    view.onMove = [this] { if (onViewChanged) onViewChanged(); };
    addAndMakeVisible (view);
}

MotifLibrary::~MotifLibrary()
{
    view.onMove = nullptr;
    view.setViewedComponent (nullptr, false);
}

void MotifLibrary::showFamily (int family)
{
    grid->setFamily (family);
    view.setViewPosition (0, 0);
    resized();
    if (onViewChanged)
        onViewChanged();
}

int MotifLibrary::heightFor (int width, int most)
{
    const int row = rowHeightFor (width - kScrollBar), bar = kFamilyHeight + 6;
    return bar + (bar + 2 * row <= most ? 2 : 1) * row;
}

void MotifLibrary::resized()
{
    auto area = getLocalBounds();
    auto bar = area.removeFromTop (kFamilyHeight);
    area.removeFromTop (6);
    const int width = juce::jmin (100, bar.getWidth() / static_cast<int> (families.size()));
    for (auto& b : families)
        b->setBounds (bar.removeFromLeft (width).withTrimmedRight (kGap));
    view.setBounds (area);
    grid->setWidth (area.getWidth() - kScrollBar);
}

juce::Point<int> MotifLibrary::thumbnailSize() const
{
    const auto c = grid->cell (0).withTrimmedBottom (kCaptionHeight);
    return { juce::jmax (0, c.getWidth()), juce::jmax (0, c.getHeight()) };
}

std::vector<int> MotifLibrary::motifsInView() const
{
    std::vector<int> found;
    for (int place = 0; place < static_cast<int> (grid->shown.size()); ++place)
        if (grid->cell (place).intersects (view.getViewArea()))
            found.push_back (grid->shown[static_cast<std::size_t> (place)]);
    return found;
}

void MotifLibrary::setSelected (const video::Motif* motif)
{
    const int now = motif != nullptr ? static_cast<int> (motif - video::allMotifs().data()) : -1;
    if (now == grid->selected)
        return;
    grid->selected = now;
    grid->repaint();
    if (const int place = grid->placeOf (now); place >= 0)
    {
        const auto cell = grid->cell (place);
        const auto seen = view.getViewArea();
        if (cell.getY() < seen.getY() || cell.getBottom() > seen.getBottom())
            view.setViewPosition (0, cell.getY());
    }
}

void MotifLibrary::setThumbnail (int motif, juce::Image image)
{
    grid->images[static_cast<std::size_t> (motif)] = std::move (image);
    if (const int place = grid->placeOf (motif); place >= 0)
        grid->repaint (grid->cell (place));
}

} // namespace mbox
