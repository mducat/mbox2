#include "ReadingScoreView.h"

#include "../Widget.h"
#include "../composition/SmuflGlyphs.h"

#include <algorithm>
#include <cmath>

namespace mbox
{

namespace reading = theory::reading;
namespace smufl = composition::smufl;
using composition::SmuflFont;

namespace
{
    const juce::Colour kLine { 0xff7d8490 };
    const juce::Colour kSign { 0xffb0b6c0 };
    const juce::Colour kWrong { 0xffe57373 };

    constexpr float kNamesUnits = 2.0f; // line of names under each staff
    constexpr float kLargestSpace = 13.0f;

    /** Number of flags or beams of a length in ticks. */
    int numFlags (int length) noexcept { return length >= 12 ? 0 : length == 3 || length == 2 ? 2 : 1; }

    bool isDotted (int length) noexcept { return length == 36 || length == 18 || length == 9; }

    smufl::Glyph headFor (int length) noexcept
    {
        return length >= 48 ? smufl::noteheadWhole : length >= 24 ? smufl::noteheadHalf : smufl::noteheadBlack;
    }

    smufl::Glyph restFor (int length) noexcept
    {
        return length >= 48 ? smufl::restWhole : length >= 24 ? smufl::restHalf
             : length >= 12 ? smufl::restQuarter : length >= 6 ? smufl::rest8th : smufl::rest16th;
    }

    /** Steps (0 = bottom line) of the accidentals of a key signature. */
    int signatureStep (reading::Clef clef, bool sharps, int index) noexcept
    {
        static constexpr int trebleSharps[] { 8, 5, 9, 6, 3, 7, 4 };
        static constexpr int tenorSharps[]  { 2, 6, 3, 7, 4, 8, 5 };
        static constexpr int trebleFlats[]  { 4, 7, 3, 6, 2, 5, 1 };
        if (clef == reading::Clef::tenor)
            return sharps ? tenorSharps[index] : trebleFlats[index] + 1;
        const int shift = clef == reading::Clef::bass ? -2 : clef == reading::Clef::alto ? -1 : 0;
        return (sharps ? trebleSharps[index] : trebleFlats[index]) + shift;
    }

    juce::String nameOf (const theory::SpelledNote& n) { return juce::String::fromUTF8 (n.pitch.name().c_str()); }
} // namespace

ReadingScoreView::ReadingScoreView()
{
    setInterceptsMouseClicks (false, false);
}

void ReadingScoreView::setScore (reading::Score s)
{
    score = std::move (s);
    looks.clear();
    current = -1;
    cursor.reset();
    updateLayout();
    repaint();
}

void ReadingScoreView::setLooks (std::vector<EventLook> l)
{
    looks = std::move (l);
    repaint();
}

void ReadingScoreView::setCurrentEvent (int index)
{
    if (std::exchange (current, index) != index)
        repaint();
}

void ReadingScoreView::setCursor (std::optional<double> tick)
{
    if (cursor != tick)
    {
        cursor = tick;
        repaint();
    }
}

void ReadingScoreView::resized() { updateLayout(); }

const ReadingScoreView::EventLook& ReadingScoreView::lookOf (int index) const
{
    static const EventLook plain { colours::text, {}, false, {}, {} };
    return juce::isPositiveAndBelow (index, static_cast<int> (looks.size())) ? looks[static_cast<std::size_t> (index)] : plain;
}

//==============================================================================
int ReadingScoreView::stepOf (const theory::SpelledNote& n, int staff) const
{
    return n.diatonicIndex() - reading::bottomLine (score.staves[static_cast<std::size_t> (staff)]);
}

float ReadingScoreView::headUnits (bool withMeter) const
{
    return 4.0f + static_cast<float> (std::abs (score.key.signature().fifths())) + (withMeter ? 2.6f : 0.0f);
}

float ReadingScoreView::eventUnits (const reading::Event& e) const
{
    float units = 2.3f + 1.25f * std::log2 (static_cast<float> (e.length) / 3.0f);
    const auto accidentals = std::count_if (e.printed.begin(), e.printed.end(), [] (const auto& p) { return p.has_value(); });
    return units + 1.2f * static_cast<float> (accidentals);
}

std::vector<std::pair<int, int>> ReadingScoreView::splitBars (int numSystems) const
{
    std::vector<std::pair<int, int>> out;
    const int barsEach = juce::jmax (1, (score.bars + numSystems - 1) / numSystems);
    for (int b = 0; b < score.bars; b += barsEach)
        out.emplace_back (b, juce::jmin (score.bars, b + barsEach));
    return out;
}

void ReadingScoreView::updateLayout()
{
    systems.clear();
    eventX.assign (score.events.size(), 0.0f);
    if (score.events.empty() || score.staves.empty() || getWidth() < 50 || getHeight() < 30)
        return;

    // Height of a system: each staff with the room its notes need.
    const auto numStaves = score.staves.size();
    lowestStep.assign (numStaves, 0);
    highestStep.assign (numStaves, 8);
    for (const auto& e : score.events)
        for (const auto& n : e.notes)
        {
            const auto s = static_cast<std::size_t> (e.staff);
            lowestStep[s] = juce::jmin (lowestStep[s], stepOf (n, e.staff));
            highestStep[s] = juce::jmax (highestStep[s], stepOf (n, e.staff));
        }
    // Stems, beams and triplet numbers reach further than the heads.
    lowestInk = lowestStep;
    highestInk = highestStep;
    for (int i = 0; i < static_cast<int> (score.events.size()); ++i)
    {
        const auto& e = score.events[static_cast<std::size_t> (i)];
        if (e.isRest() || e.length >= 48)
            continue;
        const auto s = static_cast<std::size_t> (e.staff);
        if (stemUp (i))
            highestInk[s] = juce::jmax (highestInk[s], stepOf (e.notes.back(), e.staff) + (e.triplet ? 10 : 7));
        else
            lowestInk[s] = juce::jmin (lowestInk[s], stepOf (e.notes.front(), e.staff) - (e.triplet ? 10 : 7));
    }

    staffOffsets.clear();
    float y = 0.0f;
    for (std::size_t s = 0; s < numStaves; ++s)
    {
        const float above = juce::jmax (2.0f, 0.5f * static_cast<float> (highestInk[s] - 8) + 0.8f);
        const float below = juce::jmax (1.0f, 0.5f * static_cast<float> (-lowestInk[s]) + 0.6f);
        if (s == 0)
            unitsAbove = above;
        else
            y += above;
        staffOffsets.push_back (y);
        y += 4.0f + below + kNamesUnits;
    }
    systemUnits = unitsAbove + y;

    // The number of systems that gives the largest staff.
    const auto unitsOf = [&] (std::pair<int, int> bars)
    {
        float units = headUnits (bars.first == 0) + 1.5f;
        for (const auto& e : score.events)
            if (const int bar = e.start / score.meter.barTicks(); bar >= bars.first && bar < bars.second)
                units += eventUnits (e);
        return units + 1.2f * static_cast<float> (bars.second - bars.first);
    };
    std::vector<std::pair<int, int>> split;
    sp = 0.0f;
    for (const int count : { 1, 2, 4 })
    {
        const auto candidate = splitBars (count);
        float widest = 0.0f;
        for (const auto& bars : candidate)
            widest = juce::jmax (widest, unitsOf (bars));
        const float space = juce::jmin (static_cast<float> (getWidth()) / widest,
                                        static_cast<float> (getHeight()) / (systemUnits * static_cast<float> (candidate.size())),
                                        kLargestSpace);
        if (space > sp * 1.08f) // one more system has to be worth it
        {
            sp = space;
            split = candidate;
        }
    }

    const float spare = static_cast<float> (getHeight()) - sp * systemUnits * static_cast<float> (split.size());
    const float gap = juce::jmax (0.0f, spare / static_cast<float> (split.size() + 1));
    float top = gap;
    int eventIndex = 0;
    for (const auto& bars : split)
    {
        System sys;
        sys.firstBar = bars.first;
        sys.endBar = bars.second;
        sys.top = top + unitsAbove * sp;
        sys.left = 0.5f * sp;
        sys.notesLeft = sys.left + headUnits (bars.first == 0) * sp;
        sys.right = static_cast<float> (getWidth()) - 0.5f * sp;

        const float natural = (unitsOf (bars) - headUnits (bars.first == 0) - 1.5f) * sp;
        // Wide windows: stretch the spacing, up to a point.
        const float stretch = juce::jlimit (0.5f, 1.9f, (sys.right - sys.notesLeft) / natural);
        float x = sys.notesLeft;
        sys.firstEvent = eventIndex;
        for (int bar = bars.first; bar < bars.second; ++bar)
        {
            x += 0.6f * sp * stretch;
            for (; eventIndex < static_cast<int> (score.events.size()); ++eventIndex)
            {
                const auto& e = score.events[static_cast<std::size_t> (eventIndex)];
                if (e.start / score.meter.barTicks() != bar)
                    break;
                const auto accidentals = std::count_if (e.printed.begin(), e.printed.end(), [] (const auto& p) { return p.has_value(); });
                eventX[static_cast<std::size_t> (eventIndex)] = x + 1.2f * sp * static_cast<float> (accidentals);
                x += eventUnits (e) * sp * stretch;
            }
            x += 0.6f * sp * stretch;
            sys.barLines.push_back (x);
        }
        sys.right = x;
        sys.endEvent = eventIndex;
        systems.push_back (std::move (sys));
        top += systemUnits * sp + gap;
    }
}

float ReadingScoreView::yOf (const System& s, int staff, int step) const
{
    return s.top + (staffOffsets[static_cast<std::size_t> (staff)] + 4.0f - 0.5f * static_cast<float> (step)) * sp;
}

float ReadingScoreView::xOfTick (const System& s, double tick) const
{
    const float half = 0.5f * smufl::advanceOf (smufl::noteheadBlack) * sp;
    float x0 = s.notesLeft, x1 = s.right;
    double t0 = s.firstBar * score.meter.barTicks(), t1 = s.endBar * score.meter.barTicks();
    for (int i = s.firstEvent; i < s.endEvent; ++i)
    {
        const auto& e = score.events[static_cast<std::size_t> (i)];
        const float x = eventX[static_cast<std::size_t> (i)] + half;
        if (e.start <= tick)
        {
            x0 = x;
            t0 = e.start;
        }
        else
        {
            x1 = x;
            t1 = e.start;
            break;
        }
    }
    const double ratio = t1 > t0 ? juce::jlimit (0.0, 1.0, (tick - t0) / (t1 - t0)) : 0.0;
    return x0 + static_cast<float> (ratio) * (x1 - x0);
}

//==============================================================================
void ReadingScoreView::paint (juce::Graphics& g)
{
    if (systems.empty())
        return;

    for (const auto& s : systems)
    {
        // Halo behind the event to play.
        if (current >= s.firstEvent && current < s.endEvent)
        {
            const auto& e = score.events[static_cast<std::size_t> (current)];
            const float x = eventX[static_cast<std::size_t> (current)];
            int low = 0, high = 8;
            for (const auto& n : e.notes)
            {
                low = juce::jmin (low, stepOf (n, e.staff));
                high = juce::jmax (high, stepOf (n, e.staff));
            }
            const float top = yOf (s, e.staff, high) - 1.2f * sp, bottom = yOf (s, e.staff, low) + 1.2f * sp;
            g.setColour (colours::accent.withAlpha (0.14f));
            g.fillRoundedRectangle (x - 0.7f * sp, top, 2.6f * sp, bottom - top, 0.6f * sp);
        }

        drawSystemHead (g, s, s.firstBar == 0);
        drawOtherHandRests (g, s);
        for (int i = s.firstEvent; i < s.endEvent; ++i)
        {
            drawEvent (g, s, i);
            const int beam = score.events[static_cast<std::size_t> (i)].beam;
            if (beam >= 0 && (i == s.firstEvent || score.events[static_cast<std::size_t> (i - 1)].beam != beam))
            {
                int last = i;
                while (last + 1 < s.endEvent && score.events[static_cast<std::size_t> (last + 1)].beam == beam)
                    ++last;
                drawBeam (g, s, i, last);
            }
        }

        const int barTicks = score.meter.barTicks();
        if (cursor && *cursor >= s.firstBar * barTicks && *cursor < s.endBar * barTicks)
        {
            const float x = xOfTick (s, *cursor);
            const int lastStaff = static_cast<int> (score.staves.size()) - 1;
            g.setColour (colours::secondary.withAlpha (0.85f));
            const float top = yOf (s, 0, 8) - 1.2f * sp;
            g.fillRect (x - 1.0f, top, 2.0f, yOf (s, lastStaff, 0) + 1.2f * sp - top);
        }
    }
}

void ReadingScoreView::drawSystemHead (juce::Graphics& g, const System& s, bool withMeter) const
{
    auto& font = SmuflFont::instance();
    const float thickness = juce::jmax (1.0f, 0.12f * sp);
    const int numStaves = static_cast<int> (score.staves.size());
    const bool oneLine = score.anyPitch();

    for (int staff = 0; staff < numStaves; ++staff)
    {
        g.setColour (kLine);
        for (int line = 0; line < 5; ++line)
            if (! oneLine || line == 2)
                g.fillRect (s.left, yOf (s, staff, 2 * line) - 0.5f * thickness, s.right - s.left, thickness);

        const auto clef = score.staves[static_cast<std::size_t> (staff)];
        g.setColour (kSign);
        float x = s.left + 0.6f * sp;
        if (oneLine)
            font.draw (g, smufl::percussionClef, x + 0.5f * sp, yOf (s, staff, 4), sp);
        else if (clef == reading::Clef::bass)
            font.draw (g, smufl::fClef, x, yOf (s, staff, 6), sp);
        else if (clef == reading::Clef::alto || clef == reading::Clef::tenor)
            font.draw (g, smufl::cClef, x, yOf (s, staff, clef == reading::Clef::alto ? 4 : 6), sp);
        else
            font.draw (g, smufl::gClef, x, yOf (s, staff, 2), sp);

        x = s.left + 3.7f * sp;
        const int fifths = score.key.signature().fifths();
        for (int i = 0; i < juce::jmin (7, std::abs (fifths)); ++i)
        {
            font.draw (g, fifths > 0 ? smufl::accidentalSharp : smufl::accidentalFlat, x,
                       yOf (s, staff, signatureStep (clef, fifths > 0, i)), sp);
            x += sp;
        }
        if (withMeter)
        {
            x += 0.4f * sp;
            font.draw (g, static_cast<juce::juce_wchar> (smufl::timeSig0 + score.meter.numerator), x, yOf (s, staff, 6), sp);
            font.draw (g, static_cast<juce::juce_wchar> (smufl::timeSig0 + score.meter.denominator), x, yOf (s, staff, 2), sp);
        }
    }

    // Bar lines cross the staves of the piano.
    const float top = yOf (s, 0, oneLine ? 6 : 8), bottom = yOf (s, numStaves - 1, oneLine ? 2 : 0);
    g.setColour (kLine);
    if (numStaves > 1)
        g.fillRect (s.left, top, thickness, bottom - top);
    for (std::size_t b = 0; b < s.barLines.size(); ++b)
    {
        const float x = s.barLines[b];
        if (s.firstBar + static_cast<int> (b) + 1 == score.bars)
        {
            g.fillRect (x - 0.9f * sp, top, thickness, bottom - top);
            g.fillRect (x - 0.45f * sp, top, 0.45f * sp, bottom - top);
        }
        else
            g.fillRect (x - thickness, top, thickness, bottom - top);
    }
}

void ReadingScoreView::drawLedgerLines (juce::Graphics& g, const System& s, int staff, int step, float x, float headWidth) const
{
    const float thickness = juce::jmax (1.0f, 0.15f * sp);
    g.setColour (kLine);
    for (int line = -2; line >= step; line -= 2)
        g.fillRect (x - 0.4f * sp, yOf (s, staff, line) - 0.5f * thickness, headWidth + 0.8f * sp, thickness);
    for (int line = 10; line <= step; line += 2)
        g.fillRect (x - 0.4f * sp, yOf (s, staff, line) - 0.5f * thickness, headWidth + 0.8f * sp, thickness);
}

bool ReadingScoreView::stemUp (int index) const
{
    if (score.anyPitch())
        return true;
    // The note farthest from the middle line decides, for a chord or a whole beam.
    const auto& e = score.events[static_cast<std::size_t> (index)];
    int first = index, last = index;
    if (e.beam >= 0)
    {
        while (first > 0 && score.events[static_cast<std::size_t> (first - 1)].beam == e.beam)
            --first;
        while (last + 1 < static_cast<int> (score.events.size()) && score.events[static_cast<std::size_t> (last + 1)].beam == e.beam)
            ++last;
    }
    int farthest = 0; // from the middle line
    for (int i = first; i <= last; ++i)
        for (const auto& n : score.events[static_cast<std::size_t> (i)].notes)
            if (const int distance = stepOf (n, e.staff) - 4; std::abs (distance) > std::abs (farthest))
                farthest = distance;
    return farthest < 0;
}

void ReadingScoreView::drawEvent (juce::Graphics& g, const System& s, int index) const
{
    auto& font = SmuflFont::instance();
    const auto& e = score.events[static_cast<std::size_t> (index)];
    const auto& look = lookOf (index);
    const float x = eventX[static_cast<std::size_t> (index)];

    if (e.isRest())
    {
        const auto glyph = restFor (e.length);
        g.setColour (kSign);
        // The whole rest hangs from the fourth line, the others sit on the middle one.
        font.draw (g, glyph, x, yOf (s, e.staff, glyph == smufl::restWhole ? 6 : 4), sp);
        return;
    }

    const auto head = headFor (e.length);
    const float headWidth = smufl::advanceOf (head) * sp;
    const float stemWidth = juce::jmax (1.0f, 0.12f * sp);
    const bool up = stemUp (index);
    const auto colourOf = [&] (std::size_t i) { return i < look.noteColours.size() ? look.noteColours[i] : look.colour; };

    // Heads a second apart sit on both sides of the stem.
    std::vector<float> headX (e.notes.size(), x);
    bool shifted = false;
    for (std::size_t i = 1; i < e.notes.size(); ++i)
    {
        shifted = ! shifted && e.notes[i].diatonicIndex() - e.notes[i - 1].diatonicIndex() == 1;
        if (shifted)
            headX[i] = x + headWidth - stemWidth;
    }

    float accidentalX = x - 0.25f * sp;
    int low = 100, high = -100;
    for (std::size_t i = 0; i < e.notes.size(); ++i)
    {
        const int step = stepOf (e.notes[i], e.staff);
        low = juce::jmin (low, step);
        high = juce::jmax (high, step);
        const float y = yOf (s, e.staff, step);
        drawLedgerLines (g, s, e.staff, step, headX[i], headWidth);
        g.setColour (colourOf (i));
        font.draw (g, head, headX[i], y, sp);
        if (i < e.printed.size() && e.printed[i])
        {
            // One column each: accidentals never overlap.
            const auto glyph = smufl::accidentalFor (*e.printed[i]);
            accidentalX -= smufl::advanceOf (glyph) * sp;
            font.draw (g, glyph, accidentalX, y, sp);
            accidentalX -= 0.15f * sp;
        }
        if (isDotted (e.length))
            font.draw (g, smufl::augmentationDot, x + headWidth + 0.4f * sp, yOf (s, e.staff, step % 2 == 0 ? step + 1 : step), sp);
    }

    g.setColour (look.colour);
    if (e.length < 48 && e.beam < 0)
    {
        const int hooks = numFlags (e.length);
        const float middle = yOf (s, e.staff, 4);
        if (up)
        {
            const float stemX = x + headWidth - stemWidth;
            const float top = juce::jmin (yOf (s, e.staff, high) - 3.5f * sp, middle);
            g.fillRect (stemX, top, stemWidth, yOf (s, e.staff, low) - 0.17f * sp - top);
            if (hooks > 0)
                font.draw (g, hooks > 1 ? smufl::flag16thUp : smufl::flag8thUp, stemX, top, sp);
        }
        else
        {
            // With a second, the lower head is left of the stem.
            const float stemX = std::any_of (headX.begin(), headX.end(), [&] (float h) { return h > x; }) ? x + headWidth - stemWidth : x;
            const float bottom = juce::jmax (yOf (s, e.staff, low) + 3.5f * sp, middle);
            const float top = yOf (s, e.staff, high) + 0.17f * sp;
            g.fillRect (stemX, top, stemWidth, bottom - top);
            if (hooks > 0)
                font.draw (g, hooks > 1 ? smufl::flag16thDown : smufl::flag8thDown, stemX, bottom, sp);
        }
    }

    if (look.wrongKey)
        drawWrongKey (g, s, index);

    // Names (or a remark) under the staff.
    juce::String text = look.remark;
    if (look.showNames && ! score.anyPitch())
    {
        juce::StringArray names;
        for (const auto& n : e.notes)
            names.add (nameOf (n));
        text = names.joinIntoString (" ") + (text.isNotEmpty() ? " " + text : juce::String());
    }
    if (text.isNotEmpty())
    {
        const float y = yOf (s, e.staff, lowestInk[static_cast<std::size_t> (e.staff)]) + 0.6f * sp;
        const float width = (e.notes.size() > 1 ? 9.0f : 4.2f) * sp;
        g.setColour (look.colour);
        g.setFont (juce::FontOptions (juce::jlimit (9.0f, 15.0f, 1.35f * sp)));
        g.drawFittedText (text, juce::Rectangle<float> (x + 0.5f * headWidth - 0.5f * width, y, width, 1.8f * sp).toNearestInt(),
                          juce::Justification::centred, 1, 0.6f);
    }
}

void ReadingScoreView::drawOtherHandRests (juce::Graphics& g, const System& s) const
{
    const int numStaves = static_cast<int> (score.staves.size());
    if (numStaves < 2)
        return;
    auto& font = SmuflFont::instance();
    g.setColour (kSign.withAlpha (0.7f));
    const int barTicks = score.meter.barTicks();
    for (int bar = s.firstBar; bar < s.endBar; ++bar)
        for (int staff = 0; staff < numStaves; ++staff)
        {
            const auto inBar = [&] (const reading::Event& e) { return e.start / barTicks == bar; };
            const bool silent = std::none_of (score.events.begin(), score.events.end(),
                                              [&] (const auto& e) { return inBar (e) && e.staff == staff; });
            if (silent)
            {
                // A silent bar has a whole rest in its middle, whatever the time signature.
                const auto b = static_cast<std::size_t> (bar - s.firstBar);
                const float left = b == 0 ? s.notesLeft : s.barLines[b - 1];
                font.draw (g, smufl::restWhole, 0.5f * (left + s.barLines[b] - smufl::advanceOf (smufl::restWhole) * sp), yOf (s, staff, 6), sp);
                continue;
            }
            for (int i = s.firstEvent; i < s.endEvent; ++i)
                if (const auto& e = score.events[static_cast<std::size_t> (i)]; inBar (e) && e.staff != staff)
                    font.draw (g, restFor (e.length), eventX[static_cast<std::size_t> (i)], yOf (s, staff, 4), sp);
        }
}

void ReadingScoreView::drawBeam (juce::Graphics& g, const System& s, int first, int last) const
{
    const auto at = [this] (int i) -> const reading::Event& { return score.events[static_cast<std::size_t> (i)]; };
    const int staff = at (first).staff;
    const bool up = stemUp (first);
    const float headWidth = smufl::advanceOf (smufl::noteheadBlack) * sp;
    const float stemWidth = juce::jmax (1.0f, 0.12f * sp);
    const float thickness = 0.5f * sp;
    const auto stemX = [&] (int i) { return eventX[static_cast<std::size_t> (i)] + (up ? headWidth - stemWidth : 0.0f); };

    // A flat beam, far enough from every head.
    float y = yOf (s, staff, 4);
    for (int i = first; i <= last; ++i)
    {
        const float head = yOf (s, staff, stepOf (at (i).notes.front(), staff));
        y = up ? juce::jmin (y, head - 3.2f * sp) : juce::jmax (y, head + 3.2f * sp);
    }

    for (int i = first; i <= last; ++i)
    {
        const float head = yOf (s, staff, stepOf (at (i).notes.front(), staff)) + (up ? -0.17f : 0.17f) * sp;
        g.setColour (lookOf (i).colour);
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (stemX (i), juce::jmin (y, head), stemX (i) + stemWidth, juce::jmax (y, head)));
    }

    g.setColour (kSign);
    const auto bar = [&] (float x0, float x1, int level)
    {
        const float offset = static_cast<float> (level) * 0.75f * sp;
        g.fillRect (x0, up ? y + offset : y - offset - thickness, x1 - x0, thickness);
    };
    bar (stemX (first), stemX (last) + stemWidth, 0);
    for (int i = first; i <= last; ++i)
    {
        if (numFlags (at (i).length) < 2)
            continue;
        if (i < last && numFlags (at (i + 1).length) >= 2)
            bar (stemX (i), stemX (i + 1) + stemWidth, 1);
        else if (i == first)
            bar (stemX (i), stemX (i) + 1.1f * sp, 1);
        else if (numFlags (at (i - 1).length) < 2)
            bar (stemX (i) + stemWidth - 1.1f * sp, stemX (i) + stemWidth, 1);
    }

    if (at (first).triplet)
    {
        const float middle = 0.5f * (stemX (first) + stemX (last) + stemWidth);
        SmuflFont::instance().draw (g, smufl::tuplet3, middle - 0.5f * smufl::advanceOf (smufl::tuplet3) * sp,
                                    up ? y - 0.4f * sp : y + 1.9f * sp, sp);
    }
}

void ReadingScoreView::drawWrongKey (juce::Graphics& g, const System& s, int index) const
{
    const auto& e = score.events[static_cast<std::size_t> (index)];
    const int key = *lookOf (index).wrongKey;
    const auto note = theory::SpelledNote::fromMidi (key, score.key.spellDegree (theory::PitchClass::fromMidi (key)));
    const int step = stepOf (note, e.staff);
    const auto staff = static_cast<std::size_t> (e.staff);
    // Far away keys would run over the other staves: only say that they are above or below.
    const int shown = juce::jlimit (juce::jmin (-2, lowestStep[staff]), juce::jmax (10, highestStep[staff]), step);

    const float x = eventX[static_cast<std::size_t> (index)] + 1.75f * sp;
    const float y = yOf (s, e.staff, shown);
    if (shown != step)
    {
        juce::Path arrow;
        const float d = step > shown ? -1.0f : 1.0f;
        arrow.addTriangle (x, y - 0.4f * d * sp, x + sp, y - 0.4f * d * sp, x + 0.5f * sp, y + 0.6f * d * sp);
        g.setColour (kWrong);
        g.fillPath (arrow);
        return;
    }
    drawLedgerLines (g, s, e.staff, step, x, sp);
    g.setColour (kWrong);
    auto& font = SmuflFont::instance();
    font.draw (g, smufl::noteheadBlack, x, y, 0.85f * sp);
    if (note.pitch.alter != score.key.signature().alterationOf (note.pitch.letter))
        font.draw (g, smufl::accidentalFor (note.pitch.alter), x + 1.15f * sp, y, 0.75f * sp);
}

} // namespace mbox
