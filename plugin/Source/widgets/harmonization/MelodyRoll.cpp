#include "MelodyRoll.h"

#include "../Widget.h"

#include <algorithm>
#include <cmath>

namespace mbox::harmonization
{

namespace
{
    constexpr double kEps = 1.0e-6;
    constexpr double kMinBeatWidth = 12.0, kMaxBeatWidth = 160.0;

    const juce::Colour chordToneColour { 0xff4fc3f7 };
    const juce::Colour passingColour   { 0xffffb74d };
    const juce::Colour foreignColour   { 0xffef5350 };

    int pitchClass12 (int note, int divisions)
    {
        return theory::PitchClass (theory::modN (note, divisions), divisions).convertedTo (theory::kDefaultDivisions).value();
    }
} // namespace

MelodyRoll::MelodyRoll()
{
    setOpaque (true);
}

void MelodyRoll::setTuning (const theory::Tuning& t)
{
    if (t == tuning)
        return;
    tuning = t;
    rangeFitted = false;
    fitPitchRange();
    repaint();
}

void MelodyRoll::setMelody (const std::vector<theory::MelodyNote>& notes)
{
    melody = notes;
    if (! rangeFitted)
        fitPitchRange();
    repaint();
}

void MelodyRoll::setChords (const std::vector<theory::HarmonizedChord>& c)
{
    chords = c;
    repaint();
}

void MelodyRoll::setPlayhead (double beat)
{
    if (std::abs (beat - playhead) < kEps)
        return;
    playhead = beat;

    // Follow the playhead.
    if (beat >= 0.0)
    {
        const auto grid = gridArea();
        const double visibleBeats = grid.getWidth() / beatWidth;
        if (beat < scrollBeats || beat > scrollBeats + visibleBeats * 0.9)
        {
            scrollBeats = std::max (0.0, beat - visibleBeats * 0.1);
            clampScroll();
        }
    }
    repaint();
}

void MelodyRoll::scrollToEnd()
{
    double end = 0.0;
    for (const auto& m : melody)
        end = std::max (end, m.end());
    const double visibleBeats = gridArea().getWidth() / beatWidth;
    if (end > scrollBeats + visibleBeats - 1.0)
        scrollBeats = std::max (0.0, end - visibleBeats + 2.0);
    clampScroll();
    repaint();
}

// ---------------------------------------------------------------------------
// Geometry
// ---------------------------------------------------------------------------

juce::Rectangle<int> MelodyRoll::gridArea() const
{
    return getLocalBounds().withTrimmedLeft (kKeyboardWidth).withTrimmedTop (kRulerHeight).withTrimmedBottom (kChordLaneHeight);
}

juce::Rectangle<int> MelodyRoll::chordLaneArea() const
{
    return getLocalBounds().withTrimmedLeft (kKeyboardWidth).removeFromBottom (kChordLaneHeight);
}

juce::Rectangle<int> MelodyRoll::keyboardArea() const
{
    return getLocalBounds().withTrimmedTop (kRulerHeight).withTrimmedBottom (kChordLaneHeight).removeFromLeft (kKeyboardWidth);
}

double MelodyRoll::rowHeight() const
{
    return juce::jlimit (4.0, 14.0, 14.0 * 12.0 / tuning.divisions());
}

float MelodyRoll::yOfNote (int note) const
{
    return static_cast<float> (gridArea().getY() + (topNote - note) * rowHeight());
}

int MelodyRoll::noteAtY (float y) const
{
    return static_cast<int> (std::floor (topNote - (y - gridArea().getY()) / rowHeight())) + 1;
}

float MelodyRoll::xOfBeat (double beat) const
{
    return static_cast<float> (gridArea().getX() + (beat - scrollBeats) * beatWidth);
}

double MelodyRoll::beatAtX (float x) const
{
    return scrollBeats + (x - gridArea().getX()) / beatWidth;
}

double MelodyRoll::snap (double beat) const
{
    // Half a beat, or a quarter beat for sixteenth notes.
    const double step = noteBeats < 0.5 - kEps ? 0.25 : 0.5;
    return std::max (0.0, std::floor (beat / step + kEps) * step);
}

bool MelodyRoll::isNatural (int note) const
{
    const int n = tuning.divisions();
    const int step = theory::modN (note, n);
    for (const int s : { 0, 2, 4, 5, 7, 9, 11 })
        if (theory::edo::fromSemitones (s, n) == step)
            return true;
    return false;
}

void MelodyRoll::fitPitchRange()
{
    const auto grid = gridArea();
    if (grid.getHeight() <= 0)
        return;
    const double rows = grid.getHeight() / rowHeight();
    const int n = tuning.divisions();

    double centre = 5.5 * n; // around F#4 / G4 when empty
    if (! melody.empty())
    {
        const auto [lo, hi] = std::minmax_element (melody.begin(), melody.end(), [] (const auto& a, const auto& b) { return a.note < b.note; });
        centre = 0.5 * (lo->note + hi->note);
    }
    topNote = centre + rows * 0.5;
    rangeFitted = true;
    clampScroll();
}

void MelodyRoll::clampScroll()
{
    const int n = tuning.divisions();
    const double rows = gridArea().getHeight() / rowHeight();
    topNote = juce::jlimit (std::min (rows + 2.0 * n, 9.0 * n), 9.0 * n, topNote); // C1 .. C8
    scrollBeats = std::max (0.0, scrollBeats);
}

int MelodyRoll::noteIndexAt (juce::Point<float> p) const
{
    for (int i = static_cast<int> (melody.size()) - 1; i >= 0; --i)
    {
        const auto& m = melody[(std::size_t) i];
        const auto r = juce::Rectangle<float> (xOfBeat (m.start), yOfNote (m.note), static_cast<float> (m.beats * beatWidth), static_cast<float> (rowHeight()));
        if (r.expanded (0.0f, 1.0f).contains (p))
            return i;
    }
    return -1;
}

int MelodyRoll::chordIndexAt (juce::Point<float> p) const
{
    if (! chordLaneArea().toFloat().contains (p))
        return -1;
    const double beat = beatAtX (p.x);
    for (std::size_t i = 0; i < chords.size(); ++i)
        if (beat >= chords[i].start && beat < chords[i].start + chords[i].beats)
            return static_cast<int> (i);
    return -1;
}

juce::Colour MelodyRoll::colourForNote (const theory::MelodyNote& m) const
{
    for (const auto& c : chords)
    {
        if (m.start < c.start - kEps || m.start >= c.start + c.beats - kEps)
            continue;
        const int iv = theory::mod12 (pitchClass12 (m.note, tuning.divisions()) - c.chord.chord.root().value());
        for (const int i : c.intervals())
            if (theory::mod12 (i) == iv)
                return chordToneColour;
        return m.beats <= 0.5 + kEps ? passingColour : foreignColour;
    }
    return colours::text.withAlpha (0.85f);
}

// ---------------------------------------------------------------------------
// Painting
// ---------------------------------------------------------------------------

void MelodyRoll::resized()
{
    // Keep the same pitch in the middle when the height changes.
    const int height = gridArea().getHeight();
    if (rangeFitted && lastGridHeight > 0)
        topNote += 0.5 * (height - lastGridHeight) / rowHeight();
    lastGridHeight = height;

    if (! rangeFitted)
        fitPitchRange();
    clampScroll();
}

void MelodyRoll::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    const auto grid = gridArea();
    const int n = tuning.divisions();
    const auto rh = static_cast<float> (rowHeight());
    const int lowest = noteAtY (static_cast<float> (grid.getBottom())) - 1;
    const int highest = static_cast<int> (std::ceil (topNote)) + 1;

    // Rows
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (grid);
        for (int note = lowest; note <= highest; ++note)
        {
            const float y = yOfNote (note);
            g.setColour (isNatural (note) ? colours::panel : colours::background);
            g.fillRect (juce::Rectangle<float> ((float) grid.getX(), y, (float) grid.getWidth(), rh));
            if (theory::modN (note, n) == 0)
            {
                g.setColour (colours::dim);
                g.drawHorizontalLine (static_cast<int> (y + rh), (float) grid.getX(), (float) grid.getRight());
            }
        }

        // Chord tones of each chord, tinted.
        for (const auto& c : chords)
        {
            const float x0 = xOfBeat (c.start), x1 = xOfBeat (c.start + c.beats);
            if (x1 < grid.getX() || x0 > grid.getRight())
                continue;
            const auto root = c.chord.chord.root().convertedTo (n);
            std::vector<int> steps;
            for (const int iv : c.intervals())
                steps.push_back (theory::modN (root.value() + theory::edo::fromSemitones (theory::mod12 (iv), n), n));
            const int rootStep = root.value();
            for (int note = lowest; note <= highest; ++note)
            {
                const int step = theory::modN (note, n);
                if (std::find (steps.begin(), steps.end(), step) == steps.end())
                    continue;
                g.setColour (chordToneColour.withAlpha (step == rootStep ? 0.16f : 0.09f));
                g.fillRect (juce::Rectangle<float> (x0, yOfNote (note), x1 - x0, rh));
            }
        }

        // Beat and bar lines
        const double firstBeat = std::floor (scrollBeats);
        for (double b = firstBeat; xOfBeat (b) < grid.getRight(); b += 1.0)
        {
            const bool bar = theory::modN (static_cast<int> (b), 4) == 0;
            g.setColour (bar ? colours::textDim.withAlpha (0.55f) : colours::dim.withAlpha (0.6f));
            g.drawVerticalLine (static_cast<int> (xOfBeat (b)), (float) grid.getY(), (float) grid.getBottom());
        }

        // Chord boundaries
        g.setColour (colours::secondary.withAlpha (0.35f));
        for (const auto& c : chords)
            g.drawVerticalLine (static_cast<int> (xOfBeat (c.start)), (float) grid.getY(), (float) grid.getBottom());

        // Melody
        for (const auto& m : melody)
        {
            auto r = juce::Rectangle<float> (xOfBeat (m.start), yOfNote (m.note), static_cast<float> (m.beats * beatWidth), rh)
                         .reduced (1.0f, 0.5f);
            const auto colour = colourForNote (m);
            g.setColour (colour);
            g.fillRoundedRectangle (r, 3.0f);
            g.setColour (colour.brighter (0.6f));
            g.drawRoundedRectangle (r, 3.0f, 1.0f);
            if (rh >= 10.0f && r.getWidth() > 24.0f)
            {
                g.setColour (colours::background);
                g.setFont (juce::FontOptions (10.0f));
                g.drawText (juce::String::fromUTF8 (tuning.noteName (m.note).c_str()), r.reduced (3.0f, 0.0f), juce::Justification::centredLeft, false);
            }
        }

        if (melody.empty())
        {
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (13.0f));
            g.drawFittedText (juce::String::fromUTF8 ("Cliquez dans la grille pour écrire une mélodie,\n"
                                                      "ou jouez-la note par note au clavier MIDI / sur le clavier à gauche."),
                              grid.reduced (20), juce::Justification::centred, 3);
        }
    }

    // Ruler
    {
        auto ruler = getLocalBounds().withTrimmedLeft (kKeyboardWidth).removeFromTop (kRulerHeight);
        g.setColour (colours::panel.darker (0.2f));
        g.fillRect (ruler);
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (ruler);
        g.setFont (juce::FontOptions (11.0f));
        for (int bar = static_cast<int> (std::floor (scrollBeats / 4.0)); xOfBeat (bar * 4.0) < ruler.getRight(); ++bar)
        {
            const float x = xOfBeat (bar * 4.0);
            g.setColour (colours::textDim);
            g.drawVerticalLine (static_cast<int> (x), (float) ruler.getY() + 4.0f, (float) ruler.getBottom());
            g.drawText (juce::String (bar + 1), juce::Rectangle<float> (x + 3.0f, (float) ruler.getY(), 40.0f, (float) ruler.getHeight()),
                        juce::Justification::centredLeft, false);
        }
    }

    // Keyboard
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
                g.drawText (juce::String::fromUTF8 (tuning.noteName (note).c_str()), r.withTrimmedRight (3.0f).withHeight (std::max (rh, 11.0f)).withBottomY (r.getBottom()),
                            juce::Justification::centredRight, false);
            }
        }
        g.setColour (colours::dim);
        g.drawVerticalLine (keys.getRight() - 1, (float) keys.getY(), (float) keys.getBottom());
    }

    // Chord lane
    {
        const auto lane = chordLaneArea();
        g.setColour (colours::panel.darker (0.3f));
        g.fillRect (lane);
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (lane);
        for (const auto& c : chords)
        {
            const auto r = juce::Rectangle<float> (xOfBeat (c.start), (float) lane.getY(), static_cast<float> (c.beats * beatWidth), (float) lane.getHeight())
                               .reduced (1.5f, 3.0f);
            if (r.getRight() < lane.getX() || r.getX() > lane.getRight())
                continue;
            const auto fill = c.fit >= 0.999 ? colours::accent : (c.fit >= 0.6 ? colours::secondary : foreignColour);
            g.setColour (fill.withAlpha (0.18f));
            g.fillRoundedRectangle (r, 4.0f);
            g.setColour (fill.withAlpha (0.7f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);

            auto text = r.reduced (4.0f, 2.0f);
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawFittedText (juce::String::fromUTF8 (c.symbol.c_str()), text.removeFromTop (text.getHeight() * 0.55f).toNearestInt(),
                              juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (11.0f));
            g.drawFittedText (juce::String::fromUTF8 (c.numeral.c_str()), text.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
        }
    }

    // Playhead
    if (playhead >= 0.0)
    {
        const float x = xOfBeat (playhead);
        if (x >= grid.getX() && x <= grid.getRight())
        {
            g.setColour (juce::Colours::white.withAlpha (0.8f));
            g.drawVerticalLine (static_cast<int> (x), (float) kRulerHeight, (float) getHeight());
        }
    }

    // Corner
    g.setColour (colours::panel.darker (0.2f));
    g.fillRect (getLocalBounds().removeFromTop (kRulerHeight).removeFromLeft (kKeyboardWidth));
    g.fillRect (getLocalBounds().removeFromBottom (kChordLaneHeight).removeFromLeft (kKeyboardWidth));
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("Accords", getLocalBounds().removeFromBottom (kChordLaneHeight).removeFromLeft (kKeyboardWidth),
                juce::Justification::centred, false);
}

// ---------------------------------------------------------------------------
// Editing
// ---------------------------------------------------------------------------

void MelodyRoll::insertMonophonic (std::vector<theory::MelodyNote>& notes, theory::MelodyNote note)
{
    std::vector<theory::MelodyNote> out;
    for (const auto& m : notes)
    {
        if (m.end() <= note.start + kEps || m.start >= note.end() - kEps)
        {
            out.push_back (m);
            continue;
        }
        // Keep the part before the new note.
        if (m.start < note.start - kEps)
            out.push_back ({ m.note, m.start, note.start - m.start });
    }
    out.push_back (note);
    std::stable_sort (out.begin(), out.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });
    notes = std::move (out);
}

void MelodyRoll::edit (std::vector<theory::MelodyNote> notes)
{
    melody = notes;
    repaint();
    if (onMelodyEdited)
        onMelodyEdited (std::move (notes));
}

void MelodyRoll::showNoteMenu (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (melody.size())))
        return;

    struct Choice { double beats; const char* label; };
    static constexpr Choice choices[] {
        { 0.25, "Double croche" }, { 0.5, "Croche" }, { 0.75, "Croche pointée" }, { 1.0, "Noire" },
        { 1.5, "Noire pointée" }, { 2.0, "Blanche" }, { 3.0, "Blanche pointée" }, { 4.0, "Ronde" },
    };

    juce::PopupMenu menu;
    const auto current = melody[(std::size_t) index];
    for (const auto& c : choices)
        menu.addItem (juce::String::fromUTF8 (c.label), true, std::abs (current.beats - c.beats) < kEps, [this, index, c]
        {
            if (! juce::isPositiveAndBelow (index, static_cast<int> (melody.size())))
                return;
            auto notes = melody;
            auto note = notes[(std::size_t) index];
            notes.erase (notes.begin() + index);
            note.beats = c.beats;
            insertMonophonic (notes, note);
            edit (std::move (notes));
        });
    menu.addSeparator();
    menu.addItem ("Supprimer", [this, index]
    {
        if (! juce::isPositiveAndBelow (index, static_cast<int> (melody.size())))
            return;
        auto notes = melody;
        notes.erase (notes.begin() + index);
        edit (std::move (notes));
    });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withMousePosition());
}

void MelodyRoll::mouseDown (const juce::MouseEvent& e)
{
    dragIndex = -1;
    dragged = false;
    const auto p = e.position;

    if (const int chord = chordIndexAt (p); chord >= 0)
    {
        if (e.mods.isPopupMenu())
        {
            if (onChordMenuRequested) onChordMenuRequested (chord);
        }
        else if (onChordClicked)
        {
            onChordClicked (chord);
        }
        return;
    }

    if (keyboardArea().toFloat().contains (p))
    {
        if (onKeyClicked)
            onKeyClicked (noteAtY (p.y));
        return;
    }

    if (! gridArea().toFloat().contains (p))
        return;

    const int index = noteIndexAt (p);
    if (e.mods.isPopupMenu())
    {
        showNoteMenu (index);
        return;
    }

    if (index >= 0)
    {
        dragIndex = index;
        dragOrigin = melody[(std::size_t) index];
        dragStart = p;
        return;
    }

    // New note
    const theory::MelodyNote note { noteAtY (p.y), snap (beatAtX (p.x)), noteBeats };
    auto notes = melody;
    insertMonophonic (notes, note);
    if (onNotePreview)
        onNotePreview (note.note);
    edit (std::move (notes));
}

void MelodyRoll::mouseDrag (const juce::MouseEvent& e)
{
    if (dragIndex < 0 || dragIndex >= static_cast<int> (melody.size()))
        return;
    if (! dragged && e.position.getDistanceFrom (dragStart) < 4.0f)
        return;
    dragged = true;

    const double dBeats = (e.position.x - dragStart.x) / beatWidth;
    const int dNotes = static_cast<int> (std::lround ((dragStart.y - e.position.y) / rowHeight()));
    auto moved = dragOrigin;
    moved.start = snap (dragOrigin.start + dBeats + (noteBeats < 0.5 - kEps ? 0.125 : 0.25));
    moved.note = dragOrigin.note + dNotes;

    auto& current = melody[(std::size_t) dragIndex];
    if (current == moved)
        return;
    const bool newPitch = current.note != moved.note;
    current = moved;
    if (newPitch && onNotePreview)
        onNotePreview (moved.note);
    repaint();
}

void MelodyRoll::mouseUp (const juce::MouseEvent&)
{
    if (dragIndex < 0 || dragIndex >= static_cast<int> (melody.size()))
    {
        dragIndex = -1;
        return;
    }

    auto notes = melody;
    if (! dragged)
    {
        notes.erase (notes.begin() + dragIndex); // a click on a note deletes it
    }
    else
    {
        const auto moved = notes[(std::size_t) dragIndex];
        notes.erase (notes.begin() + dragIndex);
        insertMonophonic (notes, moved);
    }
    dragIndex = -1;
    edit (std::move (notes));
}

void MelodyRoll::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    if (e.mods.isCtrlDown() || e.mods.isCommandDown())
    {
        const double anchor = beatAtX (e.position.x);
        beatWidth = juce::jlimit (kMinBeatWidth, kMaxBeatWidth, beatWidth * std::pow (1.25, w.deltaY * 4.0));
        scrollBeats = anchor - (e.position.x - gridArea().getX()) / beatWidth;
    }
    else if (e.mods.isShiftDown() || std::abs (w.deltaX) > std::abs (w.deltaY))
    {
        const double delta = std::abs (w.deltaX) > std::abs (w.deltaY) ? w.deltaX : w.deltaY;
        scrollBeats -= delta * 16.0 * 44.0 / beatWidth;
    }
    else
    {
        topNote += w.deltaY * 12.0 * 14.0 / rowHeight();
    }
    clampScroll();
    repaint();
}

} // namespace mbox::harmonization
