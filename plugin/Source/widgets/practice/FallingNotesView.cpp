#include "FallingNotesView.h"

#include "../Widget.h"

#include <mbox/theory/NoteNaming.h>

#include <algorithm>
#include <cmath>
#include <set>

namespace mbox
{

namespace practice = theory::practice;

namespace
{
    constexpr float kUpperKeyHeight = 0.62f;
    constexpr double kFlashMs = 450.0, kWordMs = 900.0;

    juce::Colour colourOf (const practice::Note& n, FallingNotesView::NoteLook look)
    {
        switch (look)
        {
            case FallingNotesView::NoteLook::correct: return practice_colours::correct;
            case FallingNotesView::NoteLook::missed:  return practice_colours::wrong;
            case FallingNotesView::NoteLook::muted:   return colours::dim.brighter (0.15f);
            case FallingNotesView::NoteLook::normal:  break;
        }
        return practice_colours::of (n.hand);
    }

    double nowMs() { return juce::Time::getMillisecondCounterHiRes(); }
} // namespace

//==============================================================================
FallingNotesView::FallingNotesView() { setOpaque (true); }

void FallingNotesView::setPiece (const PracticePiece* p)
{
    piece = p;
    looks.clear();
    flashes.clear();
    int low = 127, high = 0;
    longestNote = 0.0;
    if (piece != nullptr)
        for (const auto& n : piece->notes)
        {
            low = juce::jmin (low, n.key);
            high = juce::jmax (high, n.key);
            longestNote = juce::jmax (longestNote, n.end - n.start);
        }
    if (low > high)
        low = 60, high = 72;
    // Whole octaves, three of them at least.
    low = low / 12 * 12;
    high = high / 12 * 12 + 11;
    while (high - low < 35)
    {
        if (60 - low < high - 60)
            low -= 12;
        else
            high += 12;
    }
    first = juce::jmax (0, low);
    last = juce::jmin (127, high);

    // Two bars or so, readable whatever the tempo.
    secondsShown = piece != nullptr && piece->numBars() > 0 ? juce::jlimit (2.5, 5.0, 2.0 * piece->length() / piece->numBars()) : 4.0;
    repaint();
}

void FallingNotesView::flash (int key, juce::Colour colour, const juce::String& word)
{
    std::erase_if (flashes, [key] (const Flash& f) { return f.key == key; });
    flashes.push_back ({ key, colour, word, nowMs() });
}

void FallingNotesView::setMessage (const juce::String& title, const juce::String& details)
{
    message = title;
    messageDetails = details;
}

float FallingNotesView::keyboardTop() const
{
    const float h = static_cast<float> (getHeight());
    return h - juce::jlimit (50.0f, 120.0f, h * 0.24f);
}

float FallingNotesView::yOf (double seconds) const
{
    return static_cast<float> (keyboardTop() * (1.0 - (seconds - time) / secondsShown));
}

juce::Rectangle<float> FallingNotesView::keyBounds (int key) const
{
    const double left = layout.xOfPitch (first);
    const auto end = layout.keyForPitch (last);
    const double unit = getWidth() / (end.x + end.width - left);
    const auto k = layout.keyForPitch (key);
    const float top = keyboardTop(), height = static_cast<float> (getHeight()) - top;
    return { static_cast<float> ((k.x - left) * unit), top, static_cast<float> (k.width * unit), k.upper ? height * kUpperKeyHeight : height };
}

void FallingNotesView::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    {
        const juce::Graphics::ScopedSaveState saved (g);
        g.reduceClipRegion (getLocalBounds().withBottom (juce::roundToInt (keyboardTop())));
        paintLanes (g);
        paintNotes (g);
        paintFlashes (g);
        if (message.isNotEmpty())
        {
            auto area = getLocalBounds().toFloat().withBottom (keyboardTop());
            const float height = messageDetails.isEmpty() ? 62.0f : 88.0f;
            const juce::Font titleFont (juce::FontOptions (24.0f, juce::Font::bold));
            const float width = messageDetails.isEmpty() ? juce::GlyphArrangement::getStringWidth (titleFont, message) + 60.0f : 580.0f;
            auto box = area.withSizeKeepingCentre (juce::jmin (area.getWidth() - 20.0f, width), juce::jmin (height, area.getHeight()));
            if (messageDetails.isEmpty())
                box.setY (10.0f); // the count-in leaves the first notes in sight
            g.setColour (colours::panel.withAlpha (0.93f));
            g.fillRoundedRectangle (box, 8.0f);
            g.setColour (colours::accent.withAlpha (0.5f));
            g.drawRoundedRectangle (box, 8.0f, 1.0f);
            box.reduce (14.0f, 8.0f);
            g.setColour (colours::text);
            g.setFont (titleFont);
            g.drawFittedText (message, (messageDetails.isEmpty() ? box : box.removeFromTop (34.0f)).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            g.setColour (colours::text.withAlpha (0.8f));
            g.setFont (juce::FontOptions (14.0f));
            if (messageDetails.isNotEmpty())
                g.drawFittedText (messageDetails, box.toNearestInt(), juce::Justification::centred, 2, 0.8f);
        }
    }
    paintKeyboard (g);
}

void FallingNotesView::paintLanes (juce::Graphics& g)
{
    // The black keys go on as darker lanes, the octaves as lines.
    const float top = keyboardTop(), width = static_cast<float> (getWidth());
    for (int key = first; key <= last; ++key)
    {
        const auto r = keyBounds (key);
        if (layout.key (key).upper)
        {
            g.setColour (juce::Colours::black.withAlpha (0.22f));
            g.fillRect (r.getX(), 0.0f, r.getWidth(), top);
        }
        else if (key % 12 == 0 || key % 12 == 5)
        {
            g.setColour (colours::text.withAlpha (key % 12 == 0 ? 0.13f : 0.05f));
            g.fillRect (r.getX(), 0.0f, 1.0f, top);
        }
    }
    if (piece == nullptr)
        return;

    g.setColour (colours::text.withAlpha (0.06f));
    for (const double beat : piece->beats)
        if (beat > time && beat < time + secondsShown)
            g.fillRect (0.0f, yOf (beat), width, 1.0f);
    for (int bar = 0; bar < piece->numBars(); ++bar)
    {
        const double at = piece->bars[static_cast<std::size_t> (bar)];
        if (at < time - 0.1 || at > time + secondsShown)
            continue;
        const float y = yOf (at);
        g.setColour (colours::text.withAlpha (0.22f));
        g.fillRect (0.0f, y, width, 1.0f);
        g.setColour (colours::textDim);
        paintMovingName (g, juce::String (bar + 1), 11.0f, 40.0f, { 12.0f, y - 7.5f });
    }
}

void FallingNotesView::paintNotes (juce::Graphics& g)
{
    if (piece == nullptr)
        return;
    const auto& notes = piece->notes;
    const auto begin = std::lower_bound (notes.begin(), notes.end(), time - longestNote, [] (const practice::Note& n, double t) { return n.start < t; });
    // White keys first: the blocks of the black ones are over them.
    for (const bool upper : { false, true })
        for (auto it = begin; it != notes.end() && it->start < time + secondsShown; ++it)
        {
            if (it->end < time || layout.key (it->key).upper != upper)
                continue;
            const auto i = static_cast<std::size_t> (it - notes.begin());
            const auto look = i < looks.size() ? looks[i] : NoteLook::normal;
            const auto k = keyBounds (it->key);
            const float bottom = yOf (it->start), top = juce::jmin (bottom - 5.0f, yOf (it->end) + 1.5f);
            const auto r = juce::Rectangle<float>::leftTopRightBottom (k.getX() + 1.0f, top, k.getRight() - 1.0f, bottom);
            const auto colour = colourOf (*it, look);

            g.setColour (upper ? colour.darker (0.35f) : colour);
            g.fillRoundedRectangle (r, juce::jmin (4.0f, r.getHeight() * 0.4f));
            g.setColour (colours::background.withAlpha (0.55f));
            g.drawRoundedRectangle (r, juce::jmin (4.0f, r.getHeight() * 0.4f), 1.0f);

            if (showsNames && nameOf && look != NoteLook::muted && r.getHeight() >= 13.0f && r.getWidth() >= 9.0f)
            {
                g.setColour (upper ? juce::Colours::white : colours::background);
                paintMovingName (g, nameOf (it->key), juce::jlimit (8.0f, 13.0f, r.getWidth() * 0.55f), r.getWidth() - 2.0f, { r.getCentreX(), r.getBottom() - 7.5f });
            }
        }
}

void FallingNotesView::paintMovingName (juce::Graphics& g, const juce::String& name, float height, float maxWidth, juce::Point<float> centre)
{
    // Text is drawn on whole pixels, and would jump from one to the next under a block that glides: its outline doesn't.
    auto [entry, isNew] = outlines.try_emplace (name);
    auto& path = entry->second;
    if (isNew)
    {
        const juce::Font font (juce::FontOptions (100.0f, juce::Font::bold));
        juce::GlyphArrangement glyphs;
        glyphs.addLineOfText (font, name, 0.0f, 0.0f);
        glyphs.createPath (path);
        // Centred on the height of a capital, the same for every name.
        path.applyTransform (juce::AffineTransform::translation (-path.getBounds().getCentreX(), 0.36f * font.getAscent()));
    }
    const float scale = height / 100.0f, width = path.getBounds().getWidth() * scale;
    g.fillPath (path, juce::AffineTransform::scale (width > maxWidth ? scale * maxWidth / width : scale, scale).translated (centre));
}

void FallingNotesView::paintFlashes (juce::Graphics& g)
{
    const double now = nowMs();
    std::erase_if (flashes, [now] (const Flash& f) { return now - f.startMs > (f.word.isEmpty() ? kFlashMs : kWordMs); });
    const float top = keyboardTop();
    for (const auto& f : flashes)
    {
        const auto k = keyBounds (f.key);
        const float glow = static_cast<float> (juce::jmax (0.0, 1.0 - (now - f.startMs) / kFlashMs));
        const float height = juce::jmin (90.0f, top * 0.4f);
        const auto beam = juce::Rectangle<float> (k.getX(), top - height, k.getWidth(), height);
        g.setGradientFill (juce::ColourGradient (f.colour.withAlpha (0.75f * glow), 0.0f, top, f.colour.withAlpha (0.0f), 0.0f, top - height, false));
        g.fillRect (beam);
        if (f.word.isEmpty())
            continue;
        const auto age = static_cast<float> ((now - f.startMs) / kWordMs);
        g.setColour (f.colour.brighter (0.3f).withAlpha (1.0f - age * age));
        paintMovingName (g, f.word, 13.0f, 70.0f, { k.getCentreX(), top - 24.0f - 22.0f * age });
    }
}

void FallingNotesView::paintKeyboard (juce::Graphics& g)
{
    for (const bool upper : { false, true })
        for (int key = first; key <= last; ++key)
        {
            if (layout.key (key).upper != upper)
                continue;
            const auto r = keyBounds (key);
            const auto body = r.reduced (upper ? 0.5f : 0.6f, 0.0f);
            const auto lit = keyColours.find (key);
            g.setColour (lit != keyColours.end() ? lit->second : (upper ? juce::Colour (0xff23262e) : juce::Colour (0xffe9ecf1)));
            g.fillRect (body.withHeight (body.getHeight() - 3.0f));
            g.fillRoundedRectangle (body.withTop (body.getBottom() - 8.0f), 3.0f);
            if (upper)
            {
                g.setColour (juce::Colours::black);
                g.drawRect (body, 0.8f);
            }
            if (const auto wanted = keysToStrike.find (key); wanted != keysToStrike.end() && lit == keyColours.end())
            {
                const auto spot = body.withTop (body.getBottom() - (upper ? 26.0f : 36.0f)).withHeight (body.getWidth()).reduced (body.getWidth() * 0.18f);
                g.setColour (wanted->second);
                g.fillEllipse (spot.withSizeKeepingCentre (juce::jmin (16.0f, spot.getWidth()), juce::jmin (16.0f, spot.getWidth())));
            }

            if (! upper && (key % 12 == 0 || (lit != keyColours.end() && nameOf)))
            {
                g.setColour (lit != keyColours.end() ? colours::background : juce::Colours::grey);
                g.setFont (juce::FontOptions (juce::jlimit (8.0f, 12.0f, body.getWidth() * 0.55f)));
                const auto name = key % 12 == 0 ? juce::String::fromUTF8 (theory::letterName (0).c_str()) + juce::String (key / 12 - 1) : nameOf (key);
                g.drawFittedText (name, body.withTop (body.getBottom() - 19.0f).withHeight (15.0f).toNearestInt(), juce::Justification::centred, 1, 0.6f);
            }
        }
    g.setColour (colours::accent);
    g.fillRect (0.0f, keyboardTop() - 1.0f, static_cast<float> (getWidth()), 2.0f);
}

void FallingNotesView::mouseDown (const juce::MouseEvent& e)
{
    const float top = keyboardTop();
    if (e.position.y < top || ! onKeyClicked)
        return;
    // The black keys are over the white ones.
    for (const bool upper : { true, false })
        for (int key = first; key <= last; ++key)
            if (layout.key (key).upper == upper && keyBounds (key).contains (e.position))
                return onKeyClicked (key);
}

//==============================================================================
void PracticeTimeline::setPiece (const PracticePiece* p)
{
    piece = p;
    looks.clear();
    passageFrom = passageTo = 0;
    time = 0.0;
    repaint();
}

void PracticeTimeline::setTime (double seconds)
{
    const auto before = xOf (time), after = xOf (seconds);
    time = seconds;
    if (std::abs (before - after) > 0.2f)
    {
        repaint (juce::roundToInt (before) - 3, 0, 7, getHeight());
        repaint (juce::roundToInt (after) - 3, 0, 7, getHeight());
    }
}

void PracticeTimeline::setLooks (std::vector<FallingNotesView::NoteLook> l)
{
    looks = std::move (l);
    repaint();
}

void PracticeTimeline::setPassage (int from, int to)
{
    passageFrom = from;
    passageTo = to;
    repaint();
}

float PracticeTimeline::xOf (double seconds) const
{
    const double length = piece != nullptr ? piece->length() : 0.0;
    return length > 0.0 ? static_cast<float> (juce::jlimit (0.0, 1.0, seconds / length) * getWidth()) : 0.0f;
}

int PracticeTimeline::barAt (float x) const
{
    return piece != nullptr ? piece->barAt (piece->length() * juce::jlimit (0.0f, 1.0f, x / static_cast<float> (juce::jmax (1, getWidth())))) : 0;
}

void PracticeTimeline::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (area, 4.0f);
    if (piece == nullptr || piece->empty())
        return;

    const auto barTime = [&] (int bar) { return piece->bars[static_cast<std::size_t> (juce::jlimit (0, piece->numBars(), bar))]; };
    int from = passageFrom, to = passageTo;
    if (dragFrom >= 0)
    {
        from = juce::jmin (dragFrom, dragTo);
        to = juce::jmax (dragFrom, dragTo) + 1;
    }
    if (to > from)
    {
        const auto r = juce::Rectangle<float>::leftTopRightBottom (xOf (barTime (from)), 0.0f, xOf (barTime (to)), area.getBottom());
        g.setColour (colours::accent.withAlpha (0.2f));
        g.fillRect (r);
        g.setColour (colours::accent);
        g.fillRect (r.withWidth (2.0f));
        g.fillRect (r.withLeft (r.getRight() - 2.0f));
    }

    // One bar line in 1, 2, 4... so that the numbers have room.
    int every = 1;
    while (every < piece->numBars() && area.getWidth() * static_cast<float> (every) / static_cast<float> (piece->numBars()) < 26.0f)
        every *= 2;
    g.setFont (juce::FontOptions (10.0f));
    for (int bar = 0; bar < piece->numBars(); bar += every)
    {
        const float x = xOf (barTime (bar));
        g.setColour (colours::text.withAlpha (0.15f));
        g.fillRect (x, 0.0f, 1.0f, area.getHeight());
        g.setColour (colours::textDim);
        g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 3.0f, 0.0f, 24.0f, 11.0f), juce::Justification::centredLeft);
    }

    int low = 127, high = 0;
    for (const auto& n : piece->notes)
    {
        low = juce::jmin (low, n.key);
        high = juce::jmax (high, n.key);
    }
    const auto staff = area.withTrimmedTop (12.0f).withTrimmedBottom (4.0f);
    for (std::size_t i = 0; i < piece->notes.size(); ++i)
    {
        const auto& n = piece->notes[i];
        const auto look = i < looks.size() ? looks[i] : FallingNotesView::NoteLook::normal;
        const float x = xOf (n.start), w = juce::jmax (1.5f, xOf (n.end) - x - 0.5f);
        const float y = staff.getBottom() - staff.getHeight() * static_cast<float> (n.key - low) / static_cast<float> (juce::jmax (1, high - low));
        g.setColour (colourOf (n, look).withAlpha (look == FallingNotesView::NoteLook::normal ? 0.65f : 1.0f));
        g.fillRect (x, y - 1.0f, w, 2.0f);
    }

    g.setColour (colours::text);
    g.fillRect (xOf (time) - 1.0f, 0.0f, 2.0f, area.getHeight());
}

void PracticeTimeline::mouseDown (const juce::MouseEvent& e)
{
    if (piece != nullptr && ! piece->empty())
        dragFrom = dragTo = barAt (e.position.x);
}

void PracticeTimeline::mouseDrag (const juce::MouseEvent& e)
{
    if (dragFrom < 0 || ! e.mouseWasDraggedSinceMouseDown())
        return;
    dragTo = barAt (e.position.x);
    repaint();
}

void PracticeTimeline::mouseUp (const juce::MouseEvent& e)
{
    if (dragFrom < 0)
        return;
    const int from = juce::jmin (dragFrom, dragTo), to = juce::jmax (dragFrom, dragTo) + 1;
    dragFrom = dragTo = -1;
    repaint();
    if (e.mouseWasDraggedSinceMouseDown())
    {
        if (onPassageChosen)
            onPassageChosen (from, to);
    }
    else if (onBarClicked)
        onBarClicked (from);
}

} // namespace mbox
