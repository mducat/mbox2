#include "NoteRoll.h"

#include "../Widget.h"

#include <mbox/theory/MelodyPattern.h>

#include <algorithm>
#include <cmath>

namespace mbox::patterns
{

namespace
{
    constexpr double kMinPixelsPerQuarter = 10.0, kMaxPixelsPerQuarter = 200.0;

    const juce::Colour chordToneColour { 0xff4fc3f7 };
    const juce::Colour passingColour   { 0xffffb74d };
    const juce::Colour foreignColour   { 0xffef5350 };
    const juce::Colour selectionColour { 0xffffffff };

    void sortByStart (theory::Motif& m)
    {
        std::stable_sort (m.begin(), m.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    }

    /** Indices of `wanted` notes (same pitch and start) in `notes`. */
    std::vector<int> indicesOf (const theory::Motif& notes, const theory::Motif& wanted)
    {
        std::vector<int> out;
        for (int i = 0; i < static_cast<int> (notes.size()); ++i)
            for (const auto& w : wanted)
                if (notes[(std::size_t) i].note == w.note && notes[(std::size_t) i].start == w.start)
                {
                    out.push_back (i);
                    break;
                }
        return out;
    }
} // namespace

NoteRoll::NoteRoll()
{
    setOpaque (true);
    setWantsKeyboardFocus (true);
}

void NoteRoll::setTuning (const theory::Tuning& t)
{
    if (t == tuning)
        return;
    tuning = t;
    rangeFitted = false;
    fitPitchRange();
    repaint();
}

void NoteRoll::setKey (const theory::Scale& k)
{
    key = k;
    repaint();
}

void NoteRoll::setMeter (int bar, int beat)
{
    barTicks = juce::jmax (1, bar);
    beatTicks = juce::jmax (1, beat);
    repaint();
}

void NoteRoll::setNotes (const theory::Motif& newNotes)
{
    const auto kept = selectedNotes();
    notes = newNotes;
    sortByStart (notes);
    selection = indicesOf (notes, kept);
    if (! rangeFitted)
        fitPitchRange();
    repaint();
}

void NoteRoll::setGhostNotes (const theory::Motif& g)
{
    ghosts = g;
    repaint();
}

void NoteRoll::setChords (std::vector<RollChord> c)
{
    chords = std::move (c);
    repaint();
}

void NoteRoll::setShowsChordLane (bool shows)
{
    showChordLane = shows;
    resized();
    repaint();
}

void NoteRoll::setLimit (int endTick)
{
    limit = juce::jmax (0, endTick);
    repaint();
}

void NoteRoll::setNoteLength (int ticks)
{
    noteLength = juce::jmax (1, ticks);
}

void NoteRoll::setPlayhead (int tick)
{
    if (tick == playhead)
        return;
    playhead = tick;
    if (tick >= 0)
    {
        const double visible = gridArea().getWidth() / tickWidth();
        if (tick < scrollTicks || tick > scrollTicks + visible * 0.9)
        {
            scrollTicks = std::max (0.0, tick - visible * 0.1);
            clampScroll();
        }
    }
    repaint();
}

void NoteRoll::scrollToTick (int tick)
{
    const double visible = gridArea().getWidth() / tickWidth();
    if (tick < scrollTicks || tick > scrollTicks + visible * 0.8)
        scrollTicks = std::max (0.0, tick - visible * 0.2);
    clampScroll();
    repaint();
}

void NoteRoll::setPastePreview (std::function<theory::Motif (int, int)> preview)
{
    pastePreview = std::move (preview);
    previewNotes.clear();
    if (pastePreview != nullptr && isMouseOver (true))
        updatePastePreview (getMouseXYRelative().toFloat());
    setMouseCursor (pastePreview != nullptr ? juce::MouseCursor::CopyingCursor : juce::MouseCursor::NormalCursor);
    repaint();
}

void NoteRoll::setSelection (std::vector<int> s)
{
    std::sort (s.begin(), s.end());
    s.erase (std::unique (s.begin(), s.end()), s.end());
    std::erase_if (s, [this] (int i) { return ! juce::isPositiveAndBelow (i, static_cast<int> (notes.size())); });
    if (s == selection)
        return;
    selection = std::move (s);
    repaint();
    if (onSelectionChanged)
        onSelectionChanged();
}

void NoteRoll::selectAll()
{
    std::vector<int> all ((std::size_t) notes.size());
    for (int i = 0; i < static_cast<int> (all.size()); ++i)
        all[(std::size_t) i] = i;
    setSelection (std::move (all));
}

theory::Motif NoteRoll::selectedNotes() const
{
    theory::Motif out;
    for (const int i : selection)
        if (juce::isPositiveAndBelow (i, static_cast<int> (notes.size())))
            out.push_back (notes[(std::size_t) i]);
    return out;
}

// ---------------------------------------------------------------------------
// Geometry

juce::Rectangle<int> NoteRoll::gridArea() const
{
    return getLocalBounds().withTrimmedLeft (kKeyboardWidth).withTrimmedTop (kRulerHeight).withTrimmedBottom (showChordLane ? kChordLaneHeight : 0);
}

juce::Rectangle<int> NoteRoll::chordLaneArea() const
{
    return showChordLane ? getLocalBounds().withTrimmedLeft (kKeyboardWidth).removeFromBottom (kChordLaneHeight) : juce::Rectangle<int>();
}

juce::Rectangle<int> NoteRoll::keyboardArea() const
{
    return getLocalBounds().withTrimmedTop (kRulerHeight).withTrimmedBottom (showChordLane ? kChordLaneHeight : 0).removeFromLeft (kKeyboardWidth);
}

double NoteRoll::rowHeight() const
{
    return juce::jlimit (4.0, 14.0, 14.0 * 12.0 / tuning.divisions());
}

float NoteRoll::yOfNote (int note) const
{
    return static_cast<float> (gridArea().getY() + (topNote - note) * rowHeight());
}

int NoteRoll::noteAtY (float y) const
{
    return static_cast<int> (std::floor (topNote - (y - gridArea().getY()) / rowHeight())) + 1;
}

float NoteRoll::xOfTick (double tick) const
{
    return static_cast<float> (gridArea().getX() + (tick - scrollTicks) * tickWidth());
}

double NoteRoll::tickAtX (float x) const
{
    return scrollTicks + (x - gridArea().getX()) / tickWidth();
}

int NoteRoll::snapStep() const
{
    // The note value itself up to a quarter note (triplets snap to their own grid), then quarter notes.
    return juce::jmin (noteLength, theory::kTicksPerQuarter);
}

int NoteRoll::snapTick (double tick) const
{
    const int step = snapStep();
    return juce::jmax (0, static_cast<int> (std::floor (tick / step + 1.0e-6)) * step);
}

bool NoteRoll::isNatural (int note) const
{
    const int n = tuning.divisions();
    const int step = theory::modN (note, n);
    for (const int s : { 0, 2, 4, 5, 7, 9, 11 })
        if (theory::edo::fromSemitones (s, n) == step)
            return true;
    return false;
}

const RollChord* NoteRoll::chordAt (int tick) const
{
    for (const auto& c : chords)
        if (tick >= c.start && tick < c.end)
            return &c;
    return nullptr;
}

juce::Rectangle<float> NoteRoll::noteBounds (const theory::MotifNote& m) const
{
    return { xOfTick (m.start), yOfNote (m.note), static_cast<float> (m.length * tickWidth()), static_cast<float> (rowHeight()) };
}

juce::Colour NoteRoll::colourFor (const theory::MotifNote& m) const
{
    const auto* c = chordAt (m.start);
    if (c == nullptr)
        return noteColour;
    if (c->chord.pitchClasses().contains (theory::PitchClass::fromNote (m.note, tuning.divisions())))
        return chordToneColour;
    // A short note off the beat passes; a note on the beat or a long one is foreign to the chord.
    return (m.start % beatTicks != 0 && m.length <= beatTicks / 2) ? passingColour : foreignColour;
}

void NoteRoll::fitPitchRange()
{
    const auto grid = gridArea();
    if (grid.getHeight() <= 0)
        return;
    const double rows = grid.getHeight() / rowHeight();
    const int n = tuning.divisions();

    double centre = 5.5 * n;
    if (! notes.empty() || ! ghosts.empty())
    {
        const auto& source = notes.empty() ? ghosts : notes;
        const auto [lo, hi] = std::minmax_element (source.begin(), source.end(), [] (const auto& a, const auto& b) { return a.note < b.note; });
        centre = 0.5 * (lo->note + hi->note);
    }
    topNote = centre + rows * 0.5;
    rangeFitted = true;
    clampScroll();
    repaint();
}

void NoteRoll::clampScroll()
{
    const int n = tuning.divisions();
    const double rows = gridArea().getHeight() / rowHeight();
    topNote = juce::jlimit (std::min (rows + 1.0 * n, 9.0 * n), 9.0 * n, topNote); // C0 .. C8
    scrollTicks = std::max (0.0, scrollTicks);
}

int NoteRoll::noteIndexAt (juce::Point<float> p) const
{
    for (int i = static_cast<int> (notes.size()) - 1; i >= 0; --i)
        if (noteBounds (notes[(std::size_t) i]).expanded (0.0f, 1.0f).contains (p))
            return i;
    return -1;
}

bool NoteRoll::onRightEdge (int index, juce::Point<float> p) const
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (notes.size())))
        return false;
    const auto r = noteBounds (notes[(std::size_t) index]);
    return r.getWidth() >= 10.0f && p.x >= r.getRight() - 5.0f;
}

// ---------------------------------------------------------------------------
// Painting

void NoteRoll::resized()
{
    const int height = gridArea().getHeight();
    if (rangeFitted && lastGridHeight > 0)
        topNote += 0.5 * (height - lastGridHeight) / rowHeight();
    lastGridHeight = height;
    if (! rangeFitted)
        fitPitchRange();
    clampScroll();
}

void NoteRoll::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    const auto grid = gridArea();
    const int n = tuning.divisions();
    const auto rh = static_cast<float> (rowHeight());
    const int lowest = noteAtY (static_cast<float> (grid.getBottom())) - 1;
    const int highest = static_cast<int> (std::ceil (topNote)) + 1;
    const auto& shown = (dragged && (dragMode == DragMode::move || dragMode == DragMode::resize)) ? dragShown : notes;

    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (grid);

        // Rows: the notes of the key lighter, a line under each C.
        const auto keyClasses = key.pitchClasses();
        for (int note = lowest; note <= highest; ++note)
        {
            const float y = yOfNote (note);
            const bool inKey = keyClasses.divisions() == n && keyClasses.contains (theory::PitchClass::fromNote (note, n));
            g.setColour (inKey ? colours::panel : colours::background);
            g.fillRect (juce::Rectangle<float> ((float) grid.getX(), y, (float) grid.getWidth(), rh));
            if (theory::modN (note, n) == 0)
            {
                g.setColour (colours::dim);
                g.drawHorizontalLine (static_cast<int> (y + rh), (float) grid.getX(), (float) grid.getRight());
            }
        }

        // Chord tones of each chord, tinted (the root more).
        for (const auto& c : chords)
        {
            const float x0 = xOfTick (c.start), x1 = xOfTick (c.end);
            if (x1 < grid.getX() || x0 > grid.getRight())
                continue;
            const auto tones = c.chord.pitchClasses();
            const auto root = c.chord.root().convertedTo (n);
            for (int note = lowest; note <= highest; ++note)
            {
                const auto pc = theory::PitchClass::fromNote (note, n);
                if (tones.divisions() != n || ! tones.contains (pc))
                    continue;
                g.setColour (chordToneColour.withAlpha (pc == root ? 0.17f : 0.09f));
                g.fillRect (juce::Rectangle<float> (x0, yOfNote (note), x1 - x0, rh));
            }
        }

        // Beat and bar lines.
        const int firstBeat = static_cast<int> (std::floor (scrollTicks / beatTicks)) * beatTicks;
        for (int t = firstBeat; xOfTick (t) < grid.getRight(); t += beatTicks)
        {
            const bool bar = t % barTicks == 0;
            g.setColour (bar ? colours::textDim.withAlpha (0.55f) : colours::dim.withAlpha (0.6f));
            g.drawVerticalLine (static_cast<int> (xOfTick (t)), (float) grid.getY(), (float) grid.getBottom());
        }

        // Chord changes.
        g.setColour (colours::secondary.withAlpha (0.35f));
        for (const auto& c : chords)
            g.drawVerticalLine (static_cast<int> (xOfTick (c.start)), (float) grid.getY(), (float) grid.getBottom());

        // No room after the limit.
        if (limit > 0 && xOfTick (limit) < grid.getRight())
        {
            const float x = juce::jmax ((float) grid.getX(), xOfTick (limit));
            const juce::Rectangle<float> after (x, (float) grid.getY(), (float) grid.getRight() - x, (float) grid.getHeight());
            g.setColour (juce::Colours::black.withAlpha (0.35f));
            g.fillRect (after);
            g.setColour (colours::dim.withAlpha (0.5f));
            for (float d = after.getX() - after.getHeight(); d < after.getRight(); d += 14.0f)
                g.drawLine (d, after.getBottom(), d + after.getHeight(), after.getY(), 1.0f);
            g.setColour (colours::secondary.withAlpha (0.7f));
            g.drawVerticalLine (static_cast<int> (x), (float) grid.getY(), (float) grid.getBottom());
        }

        // The other line, in grey.
        for (const auto& m : ghosts)
        {
            const auto r = noteBounds (m).reduced (1.0f, 0.5f);
            if (r.getRight() < grid.getX() || r.getX() > grid.getRight())
                continue;
            g.setColour (colours::textDim.withAlpha (0.28f));
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (colours::textDim.withAlpha (0.5f));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
        }

        // The line.
        const bool showSelection = ! (dragged && dragMode == DragMode::move);
        for (int i = 0; i < static_cast<int> (shown.size()); ++i)
        {
            const auto& m = shown[(std::size_t) i];
            const auto r = noteBounds (m).reduced (1.0f, 0.5f);
            if (r.getRight() < grid.getX() || r.getX() > grid.getRight())
                continue;
            const bool selected = (showSelection && std::find (selection.begin(), selection.end(), i) != selection.end())
                               || (! showSelection && std::find (dragSelection.begin(), dragSelection.end(), i) != dragSelection.end());
            const auto colour = colourFor (m);
            g.setColour (colour);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (selected ? selectionColour : colour.brighter (0.6f));
            g.drawRoundedRectangle (r, 3.0f, selected ? 2.0f : 1.0f);
            if (rh >= 10.0f && r.getWidth() > 24.0f)
            {
                g.setColour (colours::background);
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (juce::String::fromUTF8 (tuning.noteName (m.note).c_str()), r.reduced (3.0f, 0.0f), juce::Justification::centredLeft, false);
            }
        }

        // The pasted notes following the mouse.
        if (pastePreview != nullptr)
        {
            for (const auto& m : previewNotes)
            {
                const auto r = noteBounds (m).reduced (1.0f, 0.5f);
                g.setColour (colours::secondary.withAlpha (0.35f));
                g.fillRoundedRectangle (r, 3.0f);
                g.setColour (colours::secondary);
                g.drawRoundedRectangle (r, 3.0f, 1.5f);
            }
            if (! previewNotes.empty())
            {
                int from = previewNotes.front().start, to = previewNotes.front().end();
                for (const auto& m : previewNotes)
                {
                    from = juce::jmin (from, m.start);
                    to = juce::jmax (to, m.end());
                }
                g.setColour (colours::secondary.withAlpha (0.08f));
                g.fillRect (juce::Rectangle<float> (xOfTick (from), (float) grid.getY(), static_cast<float> ((to - from) * tickWidth()), (float) grid.getHeight()));
            }
        }

        // Rubber band.
        if (dragMode == DragMode::select && dragged)
        {
            const auto band = juce::Rectangle<float> (dragStart, dragNow);
            g.setColour (colours::accent.withAlpha (0.12f));
            g.fillRect (band);
            g.setColour (colours::accent.withAlpha (0.8f));
            g.drawRect (band, 1.0f);
        }

        if (notes.empty() && emptyText.isNotEmpty() && pastePreview == nullptr)
        {
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (13.0f));
            g.drawFittedText (emptyText, grid.reduced (20), juce::Justification::centred, 4);
        }
    }

    // Ruler: bar numbers.
    {
        auto ruler = getLocalBounds().withTrimmedLeft (kKeyboardWidth).removeFromTop (kRulerHeight);
        g.setColour (colours::panel.darker (0.2f));
        g.fillRect (ruler);
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (ruler);
        g.setFont (juce::FontOptions (11.0f));
        for (int bar = static_cast<int> (std::floor (scrollTicks / barTicks)); xOfTick (bar * barTicks) < ruler.getRight(); ++bar)
        {
            const float x = xOfTick (bar * barTicks);
            g.setColour (colours::textDim);
            g.drawVerticalLine (static_cast<int> (x), (float) ruler.getY() + 4.0f, (float) ruler.getBottom());
            g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 3.0f, (float) ruler.getY(), 40.0f, (float) ruler.getHeight()),
                        juce::Justification::centredLeft, false);
        }
    }

    // Keyboard.
    {
        const auto keys = keyboardArea();
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (keys);
        for (int note = lowest; note <= highest; ++note)
        {
            const auto r = juce::Rectangle<float> ((float) keys.getX(), yOfNote (note), (float) keys.getWidth(), rh);
            g.setColour (isNatural (note) ? juce::Colour (0xffd8d8d8) : juce::Colour (0xff2a2d34));
            g.fillRect (r.reduced (0.0f, 0.5f));
            if (theory::modN (note, n) == 0 && rh >= 4.0f)
            {
                g.setColour (juce::Colour (0xff15171c));
                g.setFont (juce::FontOptions (std::min (11.0f, std::max (9.0f, rh))));
                g.drawText (juce::String::fromUTF8 (tuning.noteName (note).c_str()),
                            r.withTrimmedRight (3.0f).withHeight (std::max (rh, 11.0f)).withBottomY (r.getBottom()),
                            juce::Justification::centredRight, false);
            }
        }
        g.setColour (colours::dim);
        g.drawVerticalLine (keys.getRight() - 1, (float) keys.getY(), (float) keys.getBottom());
    }

    // Chord lane.
    if (showChordLane)
    {
        const auto lane = chordLaneArea();
        g.setColour (colours::panel.darker (0.3f));
        g.fillRect (lane);
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (lane);
        for (const auto& c : chords)
        {
            const auto r = juce::Rectangle<float> (xOfTick (c.start), (float) lane.getY(), static_cast<float> ((c.end - c.start) * tickWidth()),
                                                   (float) lane.getHeight()).reduced (1.5f, 3.0f);
            if (r.getRight() < lane.getX() || r.getX() > lane.getRight())
                continue;
            g.setColour (colours::accent.withAlpha (0.14f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (colours::accent.withAlpha (0.55f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
            auto text = r.reduced (4.0f, 2.0f);
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawFittedText (c.symbol, text.removeFromTop (text.getHeight() * 0.55f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (11.0f));
            g.drawFittedText (c.degree, text.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
        if (chords.empty())
        {
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (12.0f));
            g.drawText (juce::String::fromUTF8 ("Pas d'accords : écrivez une progression dans l'onglet Composition"), lane.reduced (8, 0),
                        juce::Justification::centredLeft, true);
        }
    }

    // Playhead.
    if (playhead >= 0)
    {
        const float x = xOfTick (playhead);
        if (x >= grid.getX() && x <= grid.getRight())
        {
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.drawVerticalLine (static_cast<int> (x), (float) kRulerHeight, (float) getHeight());
        }
    }

    // Corners.
    g.setColour (colours::panel.darker (0.2f));
    g.fillRect (getLocalBounds().removeFromTop (kRulerHeight).removeFromLeft (kKeyboardWidth));
    if (showChordLane)
    {
        const auto corner = getLocalBounds().removeFromBottom (kChordLaneHeight).removeFromLeft (kKeyboardWidth);
        g.fillRect (corner);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText ("Accords", corner, juce::Justification::centred, false);
    }
    if (hasKeyboardFocus (false))
    {
        g.setColour (colours::accent.withAlpha (0.35f));
        g.drawRect (getLocalBounds(), 1);
    }
}

// ---------------------------------------------------------------------------
// Editing

void NoteRoll::edit (theory::Motif newNotes, const theory::Motif& toSelect)
{
    sortByStart (newNotes);
    notes = std::move (newNotes);
    const auto before = selection;
    selection = indicesOf (notes, toSelect);
    repaint();
    if (onEdited)
        onEdited (notes);
    if (selection != before && onSelectionChanged)
        onSelectionChanged();
}

void NoteRoll::deleteSelection()
{
    if (selection.empty())
        return;
    theory::Motif kept;
    for (int i = 0; i < static_cast<int> (notes.size()); ++i)
        if (std::find (selection.begin(), selection.end(), i) == selection.end())
            kept.push_back (notes[(std::size_t) i]);
    edit (std::move (kept));
}

void NoteRoll::transposeSelection (int direction, const juce::ModifierKeys& mods)
{
    if (selection.empty())
        return;
    auto moved = notes;
    theory::Motif selected;
    for (const int i : selection)
    {
        auto& m = moved[(std::size_t) i];
        if (mods.isCommandDown() || mods.isCtrlDown())
            m.note += direction * tuning.divisions();
        else if (mods.isShiftDown())
            m.note += direction;
        else
            m.note = theory::motif::transposedDiatonic ({ { m.note, 0, 1 } }, direction, key).front().note;
        selected.push_back (m);
    }
    if (onNotePreview && ! selected.empty())
        onNotePreview (selected.front().note);
    edit (std::move (moved), selected);
}

void NoteRoll::showMenu (int index)
{
    juce::PopupMenu menu;
    if (onContextMenu)
        onContextMenu (menu);

    if (juce::isPositiveAndBelow (index, static_cast<int> (notes.size())))
    {
        if (menu.getNumItems() > 0)
            menu.addSeparator();
        struct Choice { int ticks; const char* label; };
        static constexpr Choice choices[] {
            { 3, "Double croche" }, { 6, "Croche" }, { 9, "Croche point\xc3\xa9" "e" }, { 12, "Noire" },
            { 18, "Noire point\xc3\xa9" "e" }, { 24, "Blanche" }, { 36, "Blanche point\xc3\xa9" "e" }, { 48, "Ronde" },
        };
        juce::PopupMenu lengths;
        const auto current = notes[(std::size_t) index];
        for (const auto& c : choices)
            lengths.addItem (juce::String::fromUTF8 (c.label), true, current.length == c.ticks, [this, current, c]
            {
                auto rest = notes;
                std::erase (rest, current);
                auto changed = current;
                changed.length = c.ticks;
                if (limit > 0)
                    changed.length = juce::jmin (changed.length, limit - changed.start);
                edit (theory::pasteIntoLine (std::move (rest), { changed }), { changed });
            });
        menu.addSubMenu (juce::String::fromUTF8 ("Durée de la note"), lengths);
        menu.addItem ("Supprimer la note", [this, current]
        {
            auto rest = notes;
            std::erase (rest, current);
            edit (std::move (rest));
        });
    }
    if (selection.size() > 1)
        menu.addItem (juce::String::fromUTF8 ("Supprimer la sélection (") + juce::String ((int) selection.size()) + " notes)", [this] { deleteSelection(); });
    if (! notes.empty())
        menu.addItem (juce::String::fromUTF8 ("Tout sélectionner"), [this] { selectAll(); });

    if (menu.getNumItems() > 0)
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void NoteRoll::updatePastePreview (juce::Point<float> p)
{
    if (pastePreview == nullptr || ! gridArea().toFloat().contains (p))
    {
        if (! previewNotes.empty())
        {
            previewNotes.clear();
            repaint();
        }
        return;
    }
    auto preview = pastePreview (snapTick (tickAtX (p.x)), noteAtY (p.y));
    if (preview != previewNotes)
    {
        previewNotes = std::move (preview);
        repaint();
    }
}

void NoteRoll::mouseMove (const juce::MouseEvent& e)
{
    if (pastePreview != nullptr)
    {
        updatePastePreview (e.position);
        return;
    }
    const int index = noteIndexAt (e.position);
    setMouseCursor (onRightEdge (index, e.position) ? juce::MouseCursor::LeftRightResizeCursor
                    : index >= 0                    ? juce::MouseCursor::DraggingHandCursor
                                                    : juce::MouseCursor::NormalCursor);
}

void NoteRoll::mouseExit (const juce::MouseEvent&)
{
    if (! previewNotes.empty())
    {
        previewNotes.clear();
        repaint();
    }
}

void NoteRoll::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    dragMode = DragMode::none;
    dragged = false;
    dragIndex = -1;
    dragStart = dragNow = e.position;
    const auto p = e.position;

    if (keyboardArea().toFloat().contains (p))
    {
        if (onNotePreview)
            onNotePreview (noteAtY (p.y));
        return;
    }
    if (! gridArea().toFloat().contains (p))
        return;

    if (pastePreview != nullptr)
    {
        if (e.mods.isPopupMenu())
        {
            if (onPasteCancelled)
                onPasteCancelled();
            return;
        }
        if (onPaste)
            onPaste (snapTick (tickAtX (p.x)), noteAtY (p.y));
        return;
    }

    const int index = noteIndexAt (p);
    if (e.mods.isPopupMenu())
    {
        if (index >= 0 && std::find (selection.begin(), selection.end(), index) == selection.end())
            setSelection ({ index });
        showMenu (index);
        return;
    }

    if (index >= 0)
    {
        if (e.mods.isShiftDown())
        {
            auto s = selection;
            if (const auto it = std::find (s.begin(), s.end(), index); it != s.end())
                s.erase (it);
            else
                s.push_back (index);
            setSelection (std::move (s));
            return;
        }
        if (std::find (selection.begin(), selection.end(), index) == selection.end())
            setSelection ({ index });
        dragIndex = index;
        dragMode = onRightEdge (index, p) ? DragMode::resize : DragMode::move;
        dragOrigin = notes;
        dragSelection = selection;
        dragShown = notes;
        if (onNotePreview)
            onNotePreview (notes[(std::size_t) index].note);
        return;
    }

    dragMode = DragMode::write; // a click writes a note, a drag selects
    dragSelection = e.mods.isShiftDown() ? selection : std::vector<int> {};
}

void NoteRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode == DragMode::none)
        return;
    if (! dragged && e.position.getDistanceFrom (dragStart) < 4.0f)
        return;
    dragged = true;
    dragNow = e.position;

    if (dragMode == DragMode::write)
        dragMode = DragMode::select;

    if (dragMode == DragMode::select)
    {
        const auto band = juce::Rectangle<float> (dragStart, dragNow);
        auto s = dragSelection;
        for (int i = 0; i < static_cast<int> (notes.size()); ++i)
            if (band.intersects (noteBounds (notes[(std::size_t) i])))
                s.push_back (i);
        setSelection (std::move (s));
        repaint();
        return;
    }

    if (! juce::isPositiveAndBelow (dragIndex, static_cast<int> (dragOrigin.size())))
        return;
    const auto& origin = dragOrigin[(std::size_t) dragIndex];
    dragShown = dragOrigin;

    if (dragMode == DragMode::resize)
    {
        const int end = juce::jmax (origin.start + snapStep(), snapTick (tickAtX (e.position.x) + snapStep() * 0.5));
        dragShown[(std::size_t) dragIndex].length = (limit > 0 ? juce::jmin (end, limit) : end) - origin.start;
        repaint();
        return;
    }

    // Move: the whole selection, by whole grid steps and rows.
    const int dTicks = snapTick (origin.start + (e.position.x - dragStart.x) / tickWidth() + snapStep() * 0.5) - origin.start;
    const int dNotes = static_cast<int> (std::lround ((dragStart.y - e.position.y) / rowHeight()));
    int minStart = origin.start;
    for (const int i : dragSelection)
        minStart = juce::jmin (minStart, dragOrigin[(std::size_t) i].start);
    const int shift = juce::jmax (dTicks, -minStart);
    const int previousNote = dragShown[(std::size_t) dragIndex].note;
    for (const int i : dragSelection)
    {
        dragShown[(std::size_t) i].start += shift;
        dragShown[(std::size_t) i].note += dNotes;
    }
    if (dNotes != 0 && onNotePreview && dragShown[(std::size_t) dragIndex].note != previousNote)
        onNotePreview (dragShown[(std::size_t) dragIndex].note);
    repaint();
}

void NoteRoll::mouseUp (const juce::MouseEvent& e)
{
    const auto mode = dragMode;
    dragMode = DragMode::none;

    if (mode == DragMode::write && ! dragged)
    {
        const int start = snapTick (tickAtX (e.position.x));
        if (limit > 0 && start >= limit)
            return;
        theory::MotifNote note { noteAtY (e.position.y), start, limit > 0 ? juce::jmin (noteLength, limit - start) : noteLength };
        if (onNotePreview)
            onNotePreview (note.note);
        edit (theory::pasteIntoLine (notes, { note }), { note });
        return;
    }

    if (mode == DragMode::select)
    {
        dragged = false;
        repaint();
        return;
    }

    if ((mode == DragMode::move || mode == DragMode::resize) && juce::isPositiveAndBelow (dragIndex, static_cast<int> (dragOrigin.size())))
    {
        if (! dragged)
        {
            // A click on a note (alone in the selection) deletes it, as in the harmonisation roll.
            if (dragSelection.size() <= 1)
            {
                auto rest = dragOrigin;
                rest.erase (rest.begin() + dragIndex);
                edit (std::move (rest));
            }
            else
            {
                setSelection ({ dragIndex });
            }
            return;
        }
        dragged = false;

        // The moved notes go in one by one over the others (the line stays monophonic).
        theory::Motif rest, moved;
        for (int i = 0; i < static_cast<int> (dragShown.size()); ++i)
        {
            const bool isMoved = std::find (dragSelection.begin(), dragSelection.end(), i) != dragSelection.end();
            auto m = dragShown[(std::size_t) i];
            if (! isMoved)
            {
                rest.push_back (m);
                continue;
            }
            if (limit > 0)
            {
                if (m.start >= limit)
                    continue;
                m.length = juce::jmin (m.length, limit - m.start);
            }
            moved.push_back (m);
        }
        sortByStart (moved);
        // Inside the moved group, a note stops where the next one starts.
        for (std::size_t i = 0; i + 1 < moved.size(); ++i)
            if (moved[i].end() > moved[i + 1].start)
                moved[i].length = juce::jmax (1, moved[i + 1].start - moved[i].start);
        auto result = rest;
        for (const auto& m : moved)
            result = theory::pasteIntoLine (std::move (result), { m });
        if (result == dragOrigin)
        {
            repaint();
            return;
        }
        edit (std::move (result), moved);
    }
}

bool NoteRoll::keyPressed (const juce::KeyPress& press)
{
    if (press == juce::KeyPress::escapeKey)
    {
        if (pastePreview != nullptr)
        {
            if (onPasteCancelled)
                onPasteCancelled();
        }
        else
        {
            setSelection ({});
        }
        return true;
    }
    if (press == juce::KeyPress::deleteKey || press == juce::KeyPress::backspaceKey)
    {
        deleteSelection();
        return true;
    }
    if (press.getModifiers().isCommandDown() && (press.getKeyCode() == 'A' || press.getKeyCode() == 'a'))
    {
        selectAll();
        return true;
    }
    if (press.getKeyCode() == juce::KeyPress::upKey || press.getKeyCode() == juce::KeyPress::downKey)
    {
        transposeSelection (press.getKeyCode() == juce::KeyPress::upKey ? 1 : -1, press.getModifiers());
        return ! selection.empty();
    }
    return false;
}

void NoteRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const double anchor = tickAtX (e.position.x);
        pixelsPerQuarter = juce::jlimit (kMinPixelsPerQuarter, kMaxPixelsPerQuarter, pixelsPerQuarter * std::pow (1.25, w.deltaY * 4.0));
        scrollTicks = anchor - (e.position.x - gridArea().getX()) / tickWidth();
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        const double delta = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        scrollTicks -= delta * 16.0 * 44.0 / tickWidth();
    }
    else
    {
        topNote += w.deltaY * 12.0 * 14.0 / rowHeight();
    }
    clampScroll();
    repaint();
    if (pastePreview != nullptr)
        updatePastePreview (e.position);
}

} // namespace mbox::patterns
