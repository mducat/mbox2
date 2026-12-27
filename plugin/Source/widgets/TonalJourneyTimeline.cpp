#include "TonalJourneyTimeline.h"
#include "TonalMapComponent.h"
#include "Widget.h"

#include <cmath>

namespace mbox
{

namespace
{
    constexpr float kLabelWidth = 46.0f, kMargin = 8.0f;
    constexpr float kKeyHeight = 20.0f, kNumberHeight = 16.0f, kBandHeight = 20.0f, kSystemGap = 14.0f;
    constexpr float kLaneGap = 10.0f;
    constexpr float kMinDiameter = 38.0f, kMaxDiameter = 58.0f;
    const juce::Colour kKeyColour { 0xffffb74d }, kFamousColour { 0xfff06292 };

    constexpr theory::HarmonicFunction kLanes[] { theory::HarmonicFunction::Tonic, theory::HarmonicFunction::Subdominant,
                                                  theory::HarmonicFunction::Dominant };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }
} // namespace

TonalJourneyTimeline::TonalJourneyTimeline()
{
    viewport.setViewedComponent (&canvas, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);
    addAndMakeVisible (viewport);
}

void TonalJourneyTimeline::setJourney (theory::Journey newJourney, std::vector<juce::String> newSymbols)
{
    journey = std::move (newJourney);
    symbols = std::move (newSymbols);
    first = 0;
    last = static_cast<int> (journey.steps.size()) - 1;
    current = -1;
    rebuild();
}

void TonalJourneyTimeline::setPosition (int newFirst, int newLast, int newCurrent)
{
    const bool sameRange = newFirst == first && newLast == last;
    first = newFirst;
    last = newLast;
    current = newCurrent;
    if (! sameRange)
    {
        rebuild();
        viewport.setViewPosition (0, 0);
    }
    showCurrent();
    canvas.repaint();
}

void TonalJourneyTimeline::resized()
{
    viewport.setBounds (getLocalBounds());
    rebuild();
    showCurrent();
}

float TonalJourneyTimeline::systemHeight() const noexcept
{
    return kKeyHeight + kNumberHeight + 3.0f * (diameter + kLaneGap) + kBandHeight + kSystemGap;
}

std::vector<TonalJourneyTimeline::System> TonalJourneyTimeline::breakIntoSystems (int perSystem) const
{
    // A good place to break before chord i: a new key, or just after a cadence.
    const auto breaksWellBefore = [this] (int i)
    {
        const auto& steps = journey.steps;
        if (steps[static_cast<std::size_t> (i)].reading.region != steps[static_cast<std::size_t> (i - 1)].reading.region)
            return true;
        return std::any_of (journey.passages.begin(), journey.passages.end(), [i] (const theory::Passage& p)
                            { return p.kind == theory::PassageKind::Cadence && p.last == i - 1; });
    };

    std::vector<System> out;
    for (int from = first; from <= last;)
    {
        int next = juce::jmin (last + 1, from + perSystem);
        if (next <= last)
            for (int i = next; i > from + perSystem * 3 / 5; --i)
                if (breaksWellBefore (i))
                {
                    next = i;
                    break;
                }
        out.push_back ({ from, next - 1, 0.0f });
        from = next;
    }
    return out;
}

void TonalJourneyTimeline::rebuild()
{
    hoveredChord = hoveredBand = -1;
    systems.clear();
    bands.clear();
    const float width = static_cast<float> (juce::jmax (100, viewport.getWidth() - viewport.getScrollBarThickness() - 2));
    if (last < first || journey.steps.empty())
    {
        canvas.setSize (static_cast<int> (width), juce::jmax (1, viewport.getHeight()));
        canvas.repaint();
        return;
    }

    // The largest chords with which everything is in sight; small ones scroll.
    const float room = width - kLabelWidth - 2.0f * kMargin;
    for (diameter = kMaxDiameter;; diameter -= 2.0f)
    {
        const int perSystem = juce::jmax (1, static_cast<int> (room / (diameter * 1.6f)));
        systems = breakIntoSystems (perSystem);
        int longest = 1;
        for (const auto& s : systems)
            longest = juce::jmax (longest, s.last - s.first + 1);
        spacing = juce::jmin (diameter * 2.4f, room / static_cast<float> (longest));
        if (diameter <= kMinDiameter || static_cast<float> (systems.size()) * systemHeight() <= static_cast<float> (viewport.getHeight()))
            break;
    }

    float y = 4.0f;
    for (auto& s : systems)
    {
        s.top = y;
        y += systemHeight();
    }
    addBands();
    canvas.setSize (static_cast<int> (width), juce::jmax (viewport.getHeight(), static_cast<int> (std::ceil (y))));
    canvas.repaint();
}

void TonalJourneyTimeline::addBands()
{
    const auto add = [this] (int from, int to, const juce::String& text, bool isKey)
    {
        for (const auto& s : systems)
        {
            const int a = juce::jmax (from, s.first), b = juce::jmin (to, s.last);
            if (a > b)
                continue;
            const float left = centreOf (s, a).x - spacing * 0.5f + 2.0f, right = centreOf (s, b).x + spacing * 0.5f - 2.0f;
            const float top = isKey ? s.top : s.top + systemHeight() - kSystemGap - kBandHeight + 3.0f;
            bands.push_back ({ { left, top, right - left, (isKey ? kKeyHeight : kBandHeight) - 3.0f }, from, to, text, isKey, a == from, b == to });
        }
    };

    for (const auto& region : journey.regions)
        add (region.first, region.last, keyDisplayName (region.key), true);

    // One row of passages: famous progressions first, then the ii-Vs where there is room.
    std::vector<std::pair<int, int>> taken;
    for (const auto kind : { theory::PassageKind::Famous, theory::PassageKind::TwoFive })
        for (const auto& p : journey.passages)
        {
            if (p.kind != kind || p.first < first || p.last > last
                || std::any_of (taken.begin(), taken.end(), [&p] (const auto& t) { return p.first <= t.second && t.first <= p.last; }))
                continue;
            taken.emplace_back (p.first, p.last);
            add (p.first, p.last, p.famous != nullptr ? loc (p.famous->name) : utf8 (p.label), false);
        }
}

float TonalJourneyTimeline::laneY (const System& s, theory::HarmonicFunction f) const
{
    const auto lane = static_cast<float> (std::distance (std::begin (kLanes), std::find (std::begin (kLanes), std::end (kLanes), f)));
    return s.top + kKeyHeight + kNumberHeight + (diameter + kLaneGap) * (lane + 0.5f);
}

juce::Point<float> TonalJourneyTimeline::centreOf (const System& s, int chord) const
{
    return { kLabelWidth + kMargin + spacing * (static_cast<float> (chord - s.first) + 0.5f),
             laneY (s, journey.steps[static_cast<std::size_t> (chord)].reading.function()) };
}

void TonalJourneyTimeline::showCurrent()
{
    for (const auto& s : systems)
        if (current >= s.first && current <= s.last)
        {
            const auto view = viewport.getViewArea().toFloat();
            if (s.top < view.getY() || s.top + systemHeight() > view.getBottom() + kSystemGap)
                viewport.setViewPosition (0, juce::jmax (0, juce::roundToInt (s.top + (systemHeight() - view.getHeight()) * 0.5f)));
        }
}

int TonalJourneyTimeline::chordAt (juce::Point<float> p) const
{
    for (const auto& s : systems)
        for (int i = s.first; i <= s.last; ++i)
            if (centreOf (s, i).getDistanceFrom (p) <= diameter * 0.5f + 2.0f)
                return i;
    return -1;
}

int TonalJourneyTimeline::bandAt (juce::Point<float> p) const
{
    for (std::size_t i = 0; i < bands.size(); ++i)
        if (bands[i].bounds.contains (p))
            return static_cast<int> (i);
    return -1;
}

void TonalJourneyTimeline::paintChord (juce::Graphics& g, juce::Point<float> centre, int chord) const
{
    const auto& step = journey.steps[static_cast<std::size_t> (chord)];
    const auto colour = functionColour (step.reading.function());
    const auto r = juce::Rectangle<float> (diameter, diameter).withCentre (centre);
    const bool isCurrent = chord == current;
    const bool ahead = current >= 0 && chord > current; // not reached yet
    const bool diatonic = step.reading.explained && step.reading.origin() == theory::ChordOrigin::Diatonic;

    g.setColour (isCurrent ? colour : colours::panel.interpolatedWith (colour, chord == hoveredChord ? 0.45f : (ahead ? 0.08f : 0.28f)));
    g.fillEllipse (r);

    // As on the map: a dashed outline for the chords that are not the key's own.
    g.setColour (isCurrent ? juce::Colours::white : colour.withAlpha (ahead ? 0.5f : 1.0f));
    if (diatonic || isCurrent)
    {
        g.drawEllipse (r, isCurrent ? 2.4f : 1.6f);
    }
    else
    {
        juce::Path outline, dashed;
        outline.addEllipse (r);
        const float dashes[] { 4.0f, 3.0f };
        juce::PathStrokeType (1.6f).createDashedStroke (dashed, outline, dashes, 2);
        g.fillPath (dashed);
    }

    auto text = r.reduced (diameter * 0.08f, diameter * 0.17f);
    g.setColour (isCurrent ? colours::background : colours::text.withAlpha (ahead ? 0.55f : 1.0f));
    g.setFont (juce::FontOptions (diameter * 0.31f, juce::Font::bold));
    g.drawFittedText (utf8 (step.reading.numeral), text.removeFromTop (text.getHeight() * 0.58f).toNearestInt(),
                      juce::Justification::centredBottom, 1, 0.5f);
    g.setColour (isCurrent ? colours::background.withAlpha (0.8f) : colours::text.withAlpha (ahead ? 0.4f : 0.7f));
    g.setFont (juce::FontOptions (juce::jmax (10.0f, diameter * 0.22f)));
    const auto index = static_cast<std::size_t> (chord);
    g.drawFittedText (index < symbols.size() ? symbols[index] : juce::String(), text.reduced (diameter * 0.05f, 0.0f).toNearestInt(),
                      juce::Justification::centredTop, 1, 0.55f);
}

void TonalJourneyTimeline::paintSystem (juce::Graphics& g, const System& s) const
{
    const float left = kMargin, right = static_cast<float> (canvas.getWidth()) - kMargin;

    for (const auto f : kLanes)
    {
        const auto lane = juce::Rectangle<float> (left, laneY (s, f) - (diameter + kLaneGap) * 0.5f, right - left, diameter + kLaneGap).reduced (0.0f, 1.0f);
        const auto colour = functionColour (f);
        g.setColour (colours::panel.interpolatedWith (colour, 0.07f));
        g.fillRoundedRectangle (lane, 6.0f);
        g.setColour (colour);
        g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
        g.drawText (theory::functionName (f, true), lane.withWidth (kLabelWidth), juce::Justification::centred);
    }

    // Arrows between neighbours; a system that goes on ends, and starts, with a short one.
    const auto arrow = [&] (juce::Point<float> from, juce::Point<float> to, int chord)
    {
        const auto move = journey.steps[static_cast<std::size_t> (chord)].move;
        drawJourneyArrow (g, { from, to }, move, current >= 0 && chord > current ? 0.35f : 1.0f);
    };
    const float r = diameter * 0.5f + 3.0f;
    for (int i = s.first + 1; i <= s.last; ++i)
    {
        const juce::Line<float> line (centreOf (s, i - 1), centreOf (s, i));
        if (line.getLength() > 2.0f * r)
            arrow (line.getPointAlongLine (r), line.getPointAlongLine (line.getLength() - r), i);
    }
    const float stub = juce::jmax (12.0f, spacing * 0.5f - r - 2.0f);
    if (s.first > first)
    {
        const auto c = centreOf (s, s.first);
        arrow ({ c.x - r - stub, c.y }, { c.x - r, c.y }, s.first);
    }
    if (s.last < last)
    {
        const auto c = centreOf (s, s.last);
        arrow ({ c.x + r, c.y }, { c.x + r + stub, c.y }, s.last + 1);
    }

    for (int i = s.first; i <= s.last; ++i)
    {
        const auto c = centreOf (s, i);
        g.setColour (i == current ? colours::text : colours::textDim);
        g.setFont (juce::FontOptions (11.0f, i == current ? juce::Font::bold : juce::Font::plain));
        g.drawText (juce::String (i + 1), juce::Rectangle<float> (c.x - spacing * 0.5f, s.top + kKeyHeight, spacing, kNumberHeight),
                    juce::Justification::centred);
        paintChord (g, c, i);
    }
}

void TonalJourneyTimeline::Canvas::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    for (const auto& s : owner.systems)
        if (g.clipRegionIntersects (juce::Rectangle<float> (0.0f, s.top, static_cast<float> (getWidth()), owner.systemHeight()).getSmallestIntegerContainer()))
            owner.paintSystem (g, s);

    for (std::size_t i = 0; i < owner.bands.size(); ++i)
    {
        const auto& b = owner.bands[i];
        const auto colour = b.isKey ? kKeyColour : kFamousColour;
        const bool hovered = static_cast<int> (i) == owner.hoveredBand;
        g.setColour (colour.withAlpha (hovered ? 0.40f : 0.18f));
        juce::Path shape;
        shape.addRoundedRectangle (b.bounds.getX(), b.bounds.getY(), b.bounds.getWidth(), b.bounds.getHeight(), 5.0f, 5.0f,
                                   b.starts, b.ends, b.starts, b.ends);
        g.fillPath (shape);
        g.setColour (colour);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawFittedText (b.text, b.bounds.reduced (6.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
    }
}

void TonalJourneyTimeline::Canvas::mouseMove (const juce::MouseEvent& e)
{
    const int chord = owner.chordAt (e.position), band = chord < 0 ? owner.bandAt (e.position) : -1;
    if (chord == owner.hoveredChord && band == owner.hoveredBand)
        return;
    owner.hoveredChord = chord;
    owner.hoveredBand = band;
    setMouseCursor (chord >= 0 || band >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (band >= 0 ? owner.bands[static_cast<std::size_t> (band)].text + "\n" + loc ("Clic : n'étudier que ce passage") : juce::String());
    repaint();
}

void TonalJourneyTimeline::Canvas::mouseExit (const juce::MouseEvent&)
{
    owner.hoveredChord = owner.hoveredBand = -1;
    repaint();
}

void TonalJourneyTimeline::Canvas::mouseUp (const juce::MouseEvent& e)
{
    if (e.mouseWasDraggedSinceMouseDown())
        return;
    if (const int chord = owner.chordAt (e.position); chord >= 0)
    {
        if (owner.onChordClicked)
            owner.onChordClicked (chord);
    }
    else if (const int band = owner.bandAt (e.position); band >= 0 && owner.onRangeChosen)
    {
        const auto b = owner.bands[static_cast<std::size_t> (band)]; // the bands are rebuilt
        owner.onRangeChosen (b.first, b.last);
    }
}

} // namespace mbox
