#include "AnalysisTimeline.h"

#include "../Widget.h"

#include <algorithm>
#include <cmath>

namespace mbox::audio
{

namespace
{
    constexpr int kGutter = 52;
    constexpr int kRulerHeight = 20;
    constexpr int kChordHeight = 38;
    constexpr int kChromaHeight = 56;
    constexpr int kScrollBarHeight = 10;

    const juce::Colour melodyColour = colours::accent;
    const juce::Colour bassColour = colours::secondary;
    const juce::Colour chromaColour { 0xffb39ddb };

    juce::String formatTime (double seconds)
    {
        const int total = static_cast<int> (std::floor (seconds));
        return juce::String (total / 60) + ":" + juce::String (total % 60).paddedLeft ('0', 2);
    }
} // namespace

AnalysisTimeline::AnalysisTimeline()
{
    scrollBar.setAutoHide (false);
    scrollBar.addListener (this);
    addAndMakeVisible (scrollBar);
}

AnalysisTimeline::~AnalysisTimeline()
{
    scrollBar.removeListener (this);
}

void AnalysisTimeline::setTranscription (const analysis::Transcription* t, const theory::Tuning& tun,
                                         std::vector<juce::String> chordLabels, double length)
{
    const bool firstTime = tr == nullptr || std::abs (duration - length) > 1.0e-6;
    tr = t;
    tuning = tun;
    scrollBar.setVisible (tr != nullptr);
    labels = std::move (chordLabels);
    duration = length;
    selectedChord = -1;

    // Piano roll range: every transcribed note, plus a margin.
    lowNote = tuning.middleC() - tuning.divisions();
    highNote = tuning.middleC() + tuning.divisions();
    if (tr != nullptr)
    {
        int lo = std::numeric_limits<int>::max(), hi = std::numeric_limits<int>::min();
        for (const auto* list : { &tr->melody, &tr->bass })
            for (const auto& n : *list)
                lo = std::min (lo, n.note), hi = std::max (hi, n.note);
        if (lo <= hi)
        {
            const int margin = juce::jmax (2, tuning.divisions() / 6);
            lowNote = lo - margin;
            highNote = hi + margin;
        }
    }

    if (firstTime)
        zoomToFit();
    else
        updateScrollBar();
    repaint();
}

void AnalysisTimeline::setPlayhead (double seconds, bool keepVisible)
{
    playhead = seconds;
    if (keepVisible && rollArea.getWidth() > 0)
    {
        const double visible = rollArea.getWidth() / pps;
        if (seconds < viewStart || seconds > viewStart + visible * 0.92)
            setView (seconds - visible * 0.1, pps);
    }
    repaint();
}

void AnalysisTimeline::setSelectedChord (int index)
{
    if (selectedChord != index)
    {
        selectedChord = index;
        repaint();
    }
}

void AnalysisTimeline::setPlaceholder (const juce::String& text)
{
    placeholder = text;
    repaint();
}

void AnalysisTimeline::setShowChroma (bool b) { showChroma = b; resized(); repaint(); }
void AnalysisTimeline::setShowMelody (bool b) { showMelody = b; repaint(); }
void AnalysisTimeline::setShowBass (bool b)   { showBass = b; repaint(); }

void AnalysisTimeline::zoomToFit()
{
    const int width = juce::jmax (100, getWidth() - kGutter);
    setView (0.0, duration > 0.0 ? width / duration : 60.0);
}

void AnalysisTimeline::setView (double start, double pixelsPerSecond)
{
    const int width = juce::jmax (1, rollArea.getWidth());
    const double minPps = duration > 0.0 ? juce::jmin (5.0, width / duration) : 5.0;
    pps = juce::jlimit (minPps, 800.0, pixelsPerSecond);
    const double visible = width / pps;
    viewStart = juce::jlimit (0.0, juce::jmax (0.0, duration - visible), start);
    updateScrollBar();
    repaint();
}

void AnalysisTimeline::updateScrollBar()
{
    const double visible = juce::jmax (1, rollArea.getWidth()) / pps;
    scrollBar.setRangeLimits (0.0, juce::jmax (duration, visible), juce::dontSendNotification);
    scrollBar.setCurrentRange (viewStart, visible, juce::dontSendNotification);
}

void AnalysisTimeline::scrollBarMoved (juce::ScrollBar*, double newRangeStart)
{
    viewStart = newRangeStart;
    repaint();
}

float AnalysisTimeline::timeToX (double seconds) const noexcept
{
    return static_cast<float> (rollArea.getX() + (seconds - viewStart) * pps);
}

double AnalysisTimeline::xToTime (float x) const noexcept
{
    return viewStart + (x - static_cast<float> (rollArea.getX())) / pps;
}

float AnalysisTimeline::noteToY (double note) const noexcept
{
    const double range = juce::jmax (1, highNote - lowNote + 1);
    const double rel = (note - lowNote) / range;
    return static_cast<float> (rollArea.getBottom() - rel * rollArea.getHeight());
}

void AnalysisTimeline::resized()
{
    auto area = getLocalBounds();
    scrollBar.setBounds (area.removeFromBottom (kScrollBarHeight).withTrimmedLeft (kGutter));
    gutterArea = area.removeFromLeft (kGutter);
    rulerArea = area.removeFromTop (kRulerHeight);
    chordArea = area.removeFromTop (kChordHeight);
    chromaArea = showChroma ? area.removeFromTop (kChromaHeight) : juce::Rectangle<int> (area.getX(), area.getY(), area.getWidth(), 0);
    area.removeFromTop (4);
    rollArea = area;
    setView (viewStart, pps);
}

void AnalysisTimeline::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    g.setColour (colours::panel);
    g.fillRect (getLocalBounds().withTrimmedLeft (kGutter).withTrimmedBottom (kScrollBarHeight));

    if (tr == nullptr || duration <= 0.0)
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (placeholder, getLocalBounds().reduced (30), juce::Justification::centred, 4);
        return;
    }

    const auto full = getLocalBounds().withTrimmedLeft (kGutter).withTrimmedBottom (kScrollBarHeight);
    const double t0 = viewStart, t1 = viewStart + rollArea.getWidth() / pps;

    // -- Gutter labels -------------------------------------------------------------
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (colours::textDim);
    g.drawText ("Mesure", gutterArea.withY (rulerArea.getY()).withHeight (rulerArea.getHeight()).reduced (4, 0), juce::Justification::centredRight);
    g.drawText ("Accords", gutterArea.withY (chordArea.getY()).withHeight (chordArea.getHeight()).reduced (4, 0), juce::Justification::centredRight);
    if (showChroma && chromaArea.getHeight() > 0)
        g.drawText ("Chroma", gutterArea.withY (chromaArea.getY()).withHeight (chromaArea.getHeight()).reduced (4, 0), juce::Justification::centredRight);

    // -- Piano roll background: one row per note, octaves labelled -------------------
    {
        const int n = tuning.divisions();
        for (int note = lowNote; note <= highNote; ++note)
        {
            const int pc = theory::modN (note, n);
            const float yTop = noteToY (note + 1), yBottom = noteToY (note);
            if (n == 12 && (pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10))
            {
                g.setColour (colours::background.withAlpha (0.35f));
                g.fillRect (juce::Rectangle<float> (static_cast<float> (rollArea.getX()), yTop, static_cast<float> (rollArea.getWidth()), yBottom - yTop));
            }
            if (pc == 0)
            {
                g.setColour (colours::dim);
                g.drawHorizontalLine (static_cast<int> (yBottom), static_cast<float> (rollArea.getX()), static_cast<float> (rollArea.getRight()));
                g.setColour (colours::textDim);
                g.drawText (juce::String (tuning.noteName (note)), juce::Rectangle<float> (0.0f, yBottom - 14.0f, kGutter - 4.0f, 14.0f),
                            juce::Justification::centredRight);
            }
        }
    }

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (full);

    // -- Beats and bars --------------------------------------------------------------
    const auto& beats = tr->beats;
    int lastLabelX = -1000;
    for (std::size_t i = 0; i < beats.size(); ++i)
    {
        if (beats[i] < t0 - 1.0 || beats[i] > t1 + 1.0)
            continue;
        const float x = timeToX (beats[i]);
        const int fromDownbeat = static_cast<int> (i) - tr->firstDownbeat;
        const bool bar = theory::modN (fromDownbeat, 4) == 0;
        g.setColour (bar ? colours::dim.brighter (0.3f) : colours::dim.withAlpha (0.45f));
        if (bar || pps * (beats.size() > 1 ? (beats[1] - beats[0]) : 0.5) > 6.0)
            g.drawVerticalLine (static_cast<int> (x), static_cast<float> (chordArea.getY()), static_cast<float> (rollArea.getBottom()));

        if (bar && static_cast<int> (x) - lastLabelX > 34)
        {
            lastLabelX = static_cast<int> (x);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (11.0f));
            const int barNumber = fromDownbeat >= 0 ? fromDownbeat / 4 + 1 : 0;
            g.drawText (juce::String (barNumber), juce::Rectangle<float> (x + 3.0f, static_cast<float> (rulerArea.getY()), 40.0f, static_cast<float> (rulerArea.getHeight())),
                        juce::Justification::centredLeft);
        }
    }

    // -- Chords -------------------------------------------------------------------------
    for (std::size_t i = 0; i < tr->chords.size(); ++i)
    {
        const auto& c = tr->chords[i];
        if (c.end < t0 || c.start > t1)
            continue;
        auto r = juce::Rectangle<float> (timeToX (c.start), static_cast<float> (chordArea.getY()) + 3.0f,
                                         static_cast<float> ((c.end - c.start) * pps), static_cast<float> (chordArea.getHeight()) - 6.0f)
                     .reduced (1.0f, 0.0f);
        const bool selected = static_cast<int> (i) == selectedChord;
        const bool playing = playhead >= c.start && playhead < c.end;

        if (c.chord)
        {
            g.setColour (colours::dim.withAlpha (0.55f + 0.45f * c.confidence));
            g.fillRoundedRectangle (r, 4.0f);
        }
        else
        {
            g.setColour (colours::dim.withAlpha (0.25f));
            g.drawRoundedRectangle (r, 4.0f, 1.0f);
        }
        if (playing)
        {
            g.setColour (colours::secondary.withAlpha (0.25f));
            g.fillRoundedRectangle (r, 4.0f);
        }
        if (selected)
        {
            g.setColour (colours::accent);
            g.drawRoundedRectangle (r, 4.0f, 2.0f);
        }

        if (r.getWidth() > 14.0f)
        {
            const auto& label = i < labels.size() ? labels[i] : juce::String (c.symbol());
            const auto lines = juce::StringArray::fromTokens (label, "\n", "");
            auto textArea = r.reduced (4.0f, 1.0f);
            g.setColour (c.chord ? colours::text : colours::textDim);
            g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
            g.drawFittedText (lines[0], textArea.removeFromTop (textArea.getHeight() * 0.55f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            if (lines.size() > 1)
            {
                g.setColour (colours::textDim);
                g.setFont (juce::FontOptions (11.0f));
                g.drawFittedText (lines[1], textArea.toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            }
        }
    }

    // -- Chroma -------------------------------------------------------------------------
    if (showChroma && chromaArea.getHeight() > 0 && ! tr->beatChroma.empty())
    {
        g.setColour (colours::background.withAlpha (0.5f));
        g.fillRect (chromaArea);
        const int n = tuning.divisions();
        const float rowH = static_cast<float> (chromaArea.getHeight()) / static_cast<float> (n);
        for (std::size_t b = 0; b < tr->beatChroma.size() && b < beats.size(); ++b)
        {
            const double start = beats[b];
            const double end = b + 1 < beats.size() ? beats[b + 1] : duration;
            if (end < t0 || start > t1)
                continue;
            const float x0 = timeToX (start), x1 = timeToX (end);
            for (int k = 0; k < n; ++k)
            {
                const float v = tr->beatChroma[b][static_cast<std::size_t> (k)];
                if (v < 0.05f)
                    continue;
                g.setColour (chromaColour.withAlpha (v * v * 0.9f));
                const float y = static_cast<float> (chromaArea.getBottom()) - static_cast<float> (k + 1) * rowH;
                g.fillRect (juce::Rectangle<float> (x0, y, x1 - x0, rowH).reduced (0.0f, rowH > 3.0f ? 0.5f : 0.0f));
            }
        }
    }

    // -- Notes --------------------------------------------------------------------------
    auto drawNotes = [&] (const std::vector<analysis::TranscribedNote>& notes, juce::Colour colour)
    {
        for (const auto& note : notes)
        {
            if (note.end < t0 || note.start > t1)
                continue;
            const float yTop = noteToY (note.note + 1), yBottom = noteToY (note.note);
            auto r = juce::Rectangle<float> (timeToX (note.start), yTop, static_cast<float> ((note.end - note.start) * pps), juce::jmax (2.0f, yBottom - yTop));
            g.setColour (colour.withAlpha (0.45f + 0.55f * note.confidence));
            g.fillRoundedRectangle (r.reduced (0.5f, r.getHeight() > 4.0f ? 0.5f : 0.0f), 2.0f);
        }
    };
    if (showBass)
        drawNotes (tr->bass, bassColour);
    if (showMelody)
        drawNotes (tr->melody, melodyColour);

    // -- Playhead -----------------------------------------------------------------------
    const float px = timeToX (playhead);
    g.setColour (colours::secondary);
    g.drawVerticalLine (static_cast<int> (px), static_cast<float> (rulerArea.getY()), static_cast<float> (rollArea.getBottom()));
    if (playhead > 0.0)
    {
        g.setFont (juce::FontOptions (10.0f));
        g.drawText (formatTime (playhead), juce::Rectangle<float> (px + 3.0f, static_cast<float> (rulerArea.getBottom()) - 11.0f, 40.0f, 11.0f),
                    juce::Justification::centredLeft);
    }

    // -- Legend / hover -----------------------------------------------------------------
    g.setFont (juce::FontOptions (11.0f));
    auto legend = rollArea.reduced (6, 4).removeFromTop (14);
    if (hoverText.isNotEmpty())
    {
        g.setColour (colours::text);
        g.drawText (hoverText, legend, juce::Justification::topRight);
    }
    else
    {
        g.setColour (melodyColour);
        g.drawText (juce::String::fromUTF8 ("■ mélodie"), legend.removeFromRight (70), juce::Justification::topRight);
        g.setColour (bassColour);
        g.drawText (juce::String::fromUTF8 ("■ basse"), legend.removeFromRight (60), juce::Justification::topRight);
    }
}

int AnalysisTimeline::chordAt (juce::Point<float> p) const
{
    if (tr == nullptr || ! chordArea.toFloat().contains (p))
        return -1;
    const double t = xToTime (p.x);
    for (std::size_t i = 0; i < tr->chords.size(); ++i)
        if (t >= tr->chords[i].start && t < tr->chords[i].end)
            return static_cast<int> (i);
    return -1;
}

juce::String AnalysisTimeline::describeAt (juce::Point<float> p) const
{
    if (tr == nullptr || p.x < static_cast<float> (rollArea.getX()))
        return {};
    const double t = xToTime (p.x);

    if (const int c = chordAt (p); c >= 0)
    {
        const auto& chord = tr->chords[static_cast<std::size_t> (c)];
        return juce::String (chord.symbol()) + "  " + formatTime (chord.start) + " - " + formatTime (chord.end) + "  ("
               + juce::String (chord.beats) + " temps, confiance " + juce::String (juce::roundToInt (chord.confidence * 100.0f)) + " %)";
    }

    if (rollArea.toFloat().contains (p))
    {
        for (const auto* list : { &tr->melody, &tr->bass })
        {
            if ((list == &tr->melody && ! showMelody) || (list == &tr->bass && ! showBass))
                continue;
            for (const auto& note : *list)
            {
                if (t < note.start || t >= note.end)
                    continue;
                if (std::abs (p.y - (noteToY (note.note) + noteToY (note.note + 1)) * 0.5f) > juce::jmax (6.0f, noteToY (note.note) - noteToY (note.note + 1)))
                    continue;
                const auto cents = juce::roundToInt (note.centsOffset);
                return juce::String::fromUTF8 (list == &tr->melody ? "Mélodie : " : "Basse : ") + juce::String (tuning.noteName (note.note))
                       + (cents != 0 ? juce::String (" (") + (cents > 0 ? "+" : "") + juce::String (cents) + " c)" : juce::String())
                       + "  " + formatTime (note.start);
            }
        }
    }
    return formatTime (juce::jmax (0.0, t));
}

void AnalysisTimeline::mouseDown (const juce::MouseEvent& e)
{
    downPos = e.position;
    downViewStart = viewStart;
    dragging = false;
}

void AnalysisTimeline::mouseDrag (const juce::MouseEvent& e)
{
    if (tr == nullptr)
        return;
    if (! dragging && e.position.getDistanceFrom (downPos) > 4.0f)
        dragging = true;
    if (dragging)
        setView (downViewStart - (e.position.x - downPos.x) / pps, pps);
}

void AnalysisTimeline::mouseUp (const juce::MouseEvent& e)
{
    if (tr == nullptr || dragging || e.position.x < static_cast<float> (rollArea.getX()))
        return;

    if (const int c = chordAt (e.position); c >= 0)
    {
        setSelectedChord (c);
        if (onChordClicked)
            onChordClicked (c);
        return;
    }
    if (onSeek)
        onSeek (juce::jlimit (0.0, duration, xToTime (e.position.x)));
}

void AnalysisTimeline::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int c = chordAt (e.position); c >= 0 && onChordDoubleClicked)
        onChordDoubleClicked (c);
}

void AnalysisTimeline::mouseMove (const juce::MouseEvent& e)
{
    const auto text = describeAt (e.position);
    if (text != hoverText)
    {
        hoverText = text;
        repaint (rollArea.withHeight (24));
    }
}

void AnalysisTimeline::mouseExit (const juce::MouseEvent&)
{
    hoverText.clear();
    repaint (rollArea.withHeight (24));
}

void AnalysisTimeline::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (tr == nullptr)
        return;

    if (std::abs (wheel.deltaX) > 0.0f || e.mods.isShiftDown())
    {
        const float delta = std::abs (wheel.deltaX) > 0.0f ? wheel.deltaX : wheel.deltaY;
        setView (viewStart - delta * 300.0 / pps, pps);
        return;
    }

    const double anchor = xToTime (e.position.x);
    const double factor = std::pow (1.25, wheel.deltaY * 4.0);
    const double newPps = pps * factor;
    setView (anchor - (e.position.x - static_cast<float> (rollArea.getX())) / juce::jlimit (5.0, 800.0, newPps), newPps);
}

} // namespace mbox::audio
