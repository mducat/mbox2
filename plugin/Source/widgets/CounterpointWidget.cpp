#include "CounterpointWidget.h"

#include "composition/SmuflGlyphs.h"

#include <cmath>
#include <map>

namespace mbox
{

using namespace theory;
using composition::SmuflFont;
namespace smufl = composition::smufl;

namespace
{
    juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }
    juce::String u8 (const std::string& text) { return juce::String::fromUTF8 (text.c_str()); }

    const juce::Colour errorColour   { 0xffef5350 };
    const juce::Colour warningColour { 0xffffb74d };
    const juce::Colour hintColour    { 0xff81c784 };
    const juce::Colour cantusColour  { 0xffe6e6e6 };
    const juce::Colour lineColour    { 0xff6b7280 };

    constexpr int kPanelWidth = 330;
    constexpr int kCustomCantusId = 100;

    int totalTicks (const CounterpointExercise& ex) { return static_cast<int> (ex.cantus.size()) * kCpTicksPerBar; }

    /** Values a note of `ticks` is written with, cut at the bar lines: {start, length} pieces. */
    std::vector<std::pair<int, int>> pieces (int start, int length)
    {
        std::vector<std::pair<int, int>> v;
        int t = start;
        const int end = start + length;
        while (t < end)
        {
            const int barEnd = (t / kCpTicksPerBar + 1) * kCpTicksPerBar;
            int rest = std::min (end, barEnd) - t;
            while (rest > 0)
            {
                int value = 1;
                for (const int candidate : { 8, 6, 4, 3, 2, 1 })
                    if (candidate <= rest)
                    {
                        value = candidate;
                        break;
                    }
                v.push_back ({ t, value });
                t += value;
                rest -= value;
            }
        }
        return v;
    }

    bool involves (const CpIssue& issue, int note)
    {
        return std::find (issue.notes.begin(), issue.notes.end(), note) != issue.notes.end();
    }
} // namespace

// =============================================================================
// CounterpointScore
// =============================================================================

void CounterpointScore::setModel (Model m)
{
    model = std::move (m);
    repaint();
}

int CounterpointScore::preferredWidth (int minimum) const
{
    if (model.exercise == nullptr)
        return minimum;
    const float sp = juce::jlimit (7.0f, 13.0f, static_cast<float> (getHeight()) / 25.0f);
    static constexpr float minBar[] = { 0.0f, 6.0f, 8.5f, 12.0f, 8.5f, 17.0f };
    const float bar = minBar[static_cast<int> (model.exercise->species)] * sp;
    const int bars = static_cast<int> (model.exercise->cantus.size()) + (model.editCantus ? 1 : 0);
    return std::max (minimum, static_cast<int> (8.0f * sp + bar * static_cast<float> (bars) + 2.0f * sp));
}

CounterpointScore::Layout CounterpointScore::layout() const
{
    Layout l;
    l.sp = juce::jlimit (7.0f, 13.0f, static_cast<float> (getHeight()) / 25.0f);
    const auto& ex = *model.exercise;
    l.bars = static_cast<int> (ex.cantus.size()) + (model.editCantus ? 1 : 0);
    l.firstBarX = 8.0f * l.sp;
    l.barWidth = l.bars > 0 ? (static_cast<float> (getWidth()) - l.firstBarX - 2.0f * l.sp) / static_cast<float> (l.bars) : 0.0f;
    l.cpOnTop = ex.above;

    // Clefs from the range of each voice.
    double cfSum = 0.0;
    for (const auto& p : ex.cantus)
        cfSum += p.diatonic;
    const bool cfTreble = ex.cantus.empty() || cfSum / static_cast<double> (ex.cantus.size()) >= 26.0;
    const auto [lo, hi] = counterpointRange (ex);
    const bool cpTreble = ex.above ? hi > 31 : lo >= 25;

    const float sp = l.sp;
    const float available = static_cast<float> (getHeight());
    const float systemHeight = 4.0f * sp + 9.0f * sp + 4.0f * sp;
    const float top = juce::jmax (4.5f * sp, (available - systemHeight) * 0.5f);
    l.upper = { top, l.cpOnTop ? cpTreble : cfTreble };
    l.lower = { top + 13.0f * sp, l.cpOnTop ? cfTreble : cpTreble };
    l.figuresY = top + 4.0f * sp + 4.5f * sp;
    return l;
}

float CounterpointScore::yOf (const Staff& s, int diatonic, float sp) const
{
    const float bottom = s.top + 4.0f * sp;
    return bottom - static_cast<float> (diatonic - s.bottomDiatonic()) * sp * 0.5f;
}

int CounterpointScore::diatonicAt (const Staff& s, float y, float sp) const
{
    const float bottom = s.top + 4.0f * sp;
    return s.bottomDiatonic() + juce::roundToInt ((bottom - y) / (sp * 0.5f));
}

bool CounterpointScore::overStaff (const Staff& s, float y, float sp) const
{
    return y > s.top - 4.5f * sp && y < s.top + 8.5f * sp;
}

float CounterpointScore::xOfTick (const Layout& l, double tick) const
{
    const double bar = std::floor (tick / kCpTicksPerBar);
    const double pos = tick - bar * kCpTicksPerBar;
    const float inner = l.barWidth - 2.6f * l.sp;
    return l.firstBarX + static_cast<float> (bar) * l.barWidth + 1.7f * l.sp
         + static_cast<float> (pos / kCpTicksPerBar) * inner;
}

int CounterpointScore::xOfTick (int tick) const
{
    return model.exercise == nullptr ? 0 : juce::roundToInt (xOfTick (layout(), static_cast<double> (tick)));
}

int CounterpointScore::cpNoteAt (juce::Point<float> p) const
{
    if (model.line == nullptr || model.exercise == nullptr)
        return -1;
    const auto l = layout();
    const auto& staff = cpStaff (l);
    for (int i = 0; i < static_cast<int> (model.line->size()); ++i)
    {
        const auto& n = (*model.line)[(size_t) i];
        const juce::Point<float> c (xOfTick (l, n.start) + 0.6f * l.sp, yOf (staff, n.pitch.diatonic, l.sp));
        if (c.getDistanceFrom (p) < 0.95f * l.sp)
            return i;
    }
    return -1;
}

int CounterpointScore::cantusNoteAt (juce::Point<float> p) const
{
    if (model.exercise == nullptr)
        return -1;
    const auto l = layout();
    const auto& staff = cfStaff (l);
    for (int i = 0; i < static_cast<int> (model.exercise->cantus.size()); ++i)
    {
        const juce::Point<float> c (xOfTick (l, i * kCpTicksPerBar) + 0.8f * l.sp,
                                    yOf (staff, model.exercise->cantus[(size_t) i].diatonic, l.sp));
        if (c.getDistanceFrom (p) < 1.0f * l.sp)
            return i;
    }
    return -1;
}

void CounterpointScore::drawStaff (juce::Graphics& g, const Layout& l, const Staff& s) const
{
    const float sp = l.sp;
    const float x0 = 0.8f * sp;
    const float x1 = l.firstBarX + l.barWidth * static_cast<float> (l.bars);
    const float thickness = juce::jmax (1.0f, 0.12f * sp);
    g.setColour (lineColour);
    for (int i = 0; i < 5; ++i)
        g.fillRect (juce::Rectangle<float> (x0, s.top + static_cast<float> (i) * sp - thickness * 0.5f, x1 - x0, thickness));

    // Bar lines (the last one doubled, but for the empty bar of the cantus being written).
    const int closedBars = static_cast<int> (model.exercise->cantus.size());
    for (int b = 1; b <= closedBars; ++b)
    {
        const float x = l.firstBarX + l.barWidth * static_cast<float> (b);
        g.fillRect (juce::Rectangle<float> (x - thickness * 0.5f, s.top, thickness, 4.0f * sp));
        if (b == closedBars)
        {
            g.fillRect (juce::Rectangle<float> (x - 0.6f * sp, s.top, thickness, 4.0f * sp));
            g.fillRect (juce::Rectangle<float> (x - 0.15f * sp, s.top, 0.4f * sp, 4.0f * sp));
        }
    }

    auto& font = SmuflFont::instance();
    g.setColour (juce::Colour (0xffb0b6c0));
    const float bottom = s.top + 4.0f * sp;
    font.draw (g, s.treble ? smufl::gClef : smufl::fClef, 1.2f * sp, s.treble ? bottom - 1.0f * sp : bottom - 3.0f * sp, sp);
    // Alla breve: 2/2.
    for (const float y : { bottom - 3.0f * sp, bottom - 1.0f * sp })
        font.draw (g, static_cast<juce::juce_wchar> (smufl::timeSig0 + 2), 4.6f * sp, y, sp);
}

void CounterpointScore::drawNote (juce::Graphics& g, const Layout& l, const Staff& s, CpPitch p, float x, int ticks,
                                  juce::Colour ink, bool accidental, bool natural) const
{
    auto& font = SmuflFont::instance();
    const float sp = l.sp;
    const float y = yOf (s, p.diatonic, sp);
    const int step = p.diatonic - s.bottomDiatonic(); // 0 = bottom line, 8 = top line

    // Ledger lines.
    g.setColour (lineColour);
    const float thickness = juce::jmax (1.0f, 0.16f * sp);
    const float headWidth = (ticks >= 8 ? smufl::advanceOf (smufl::noteheadWhole) : smufl::advanceOf (smufl::noteheadBlack)) * sp;
    for (int st = -2; st >= step; st -= 2)
        g.fillRect (juce::Rectangle<float> (x - 0.4f * sp, yOf (s, s.bottomDiatonic() + st, sp) - thickness * 0.5f, headWidth + 0.8f * sp, thickness));
    for (int st = 10; st <= step; st += 2)
        g.fillRect (juce::Rectangle<float> (x - 0.4f * sp, yOf (s, s.bottomDiatonic() + st, sp) - thickness * 0.5f, headWidth + 0.8f * sp, thickness));

    g.setColour (ink);
    if (accidental || natural)
    {
        const auto glyph = natural ? smufl::accidentalNatural : smufl::accidentalFor (p.alter);
        font.draw (g, glyph, x - smufl::advanceOf (glyph) * sp - 0.25f * sp, y, sp);
    }

    const auto head = ticks >= 8 ? smufl::noteheadWhole : (ticks >= 4 ? smufl::noteheadHalf : smufl::noteheadBlack);
    font.draw (g, head, x, y, sp);

    if (ticks < 8)
    {
        const bool up = step < 4;
        const float stemThickness = juce::jmax (1.0f, 0.12f * sp);
        if (up)
        {
            const float sx = x + headWidth - stemThickness;
            const float top = juce::jmin (y - 3.5f * sp, yOf (s, s.bottomDiatonic() + 4, sp));
            g.fillRect (juce::Rectangle<float> (sx, top, stemThickness, y - 0.17f * sp - top));
            if (ticks == 1)
                font.draw (g, smufl::flag8thUp, sx, top, sp);
        }
        else
        {
            const float bottomY = juce::jmax (y + 3.5f * sp, yOf (s, s.bottomDiatonic() + 4, sp));
            g.fillRect (juce::Rectangle<float> (x, y + 0.17f * sp, stemThickness, bottomY - y - 0.17f * sp));
            if (ticks == 1)
                font.draw (g, smufl::flag8thDown, x, bottomY, sp);
        }
    }
    if (ticks == 6 || ticks == 3)
    {
        const int dotStep = step % 2 == 0 ? step + 1 : step;
        font.draw (g, smufl::augmentationDot, x + headWidth + 0.35f * sp, yOf (s, s.bottomDiatonic() + dotStep, sp), sp);
    }
}

void CounterpointScore::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);
    if (model.exercise == nullptr || model.line == nullptr)
        return;

    const auto l = layout();
    const float sp = l.sp;
    const auto& ex = *model.exercise;
    const auto& line = *model.line;
    const auto& cpS = cpStaff (l);
    const auto& cfS = cfStaff (l);
    const juce::Colour cpColour = colours::accent;

    drawStaff (g, l, l.upper);
    drawStaff (g, l, l.lower);
    g.setColour (lineColour);
    g.fillRect (juce::Rectangle<float> (0.8f * sp, l.upper.top, juce::jmax (1.0f, 0.12f * sp), l.lower.top + 4.0f * sp - l.upper.top));

    // Voice names.
    g.setFont (juce::FontOptions (juce::jmax (10.0f, 1.25f * sp)));
    g.setColour (cpColour.withAlpha (0.8f));
    g.drawText (u8 ("Contrepoint"), juce::Rectangle<float> (0.8f * sp, cpS.top - 3.6f * sp, 12.0f * sp, 1.6f * sp), juce::Justification::left);
    g.setColour (cantusColour.withAlpha (0.7f));
    g.drawText (u8 ("Cantus firmus"), juce::Rectangle<float> (0.8f * sp, cfS.top - 3.6f * sp, 12.0f * sp, 1.6f * sp), juce::Justification::left);

    // Notes involved in an issue.
    std::vector<juce::Colour> noteInk (line.size(), cpColour);
    std::vector<bool> cantusFlag (ex.cantus.size(), false);
    if (model.issues != nullptr)
    {
        for (const auto& issue : *model.issues)
        {
            const auto colour = issue.severity == CpSeverity::error ? errorColour : warningColour;
            for (const int n : issue.notes)
                if (n >= 0 && n < static_cast<int> (line.size()) && noteInk[(size_t) n] != errorColour)
                    noteInk[(size_t) n] = colour;
        }
    }

    // Cantus.
    for (int b = 0; b < static_cast<int> (ex.cantus.size()); ++b)
    {
        const bool selected = model.editCantus && b == model.selectedCantus;
        drawNote (g, l, cfS, ex.cantus[(size_t) b], xOfTick (l, b * kCpTicksPerBar), 8,
                  selected ? colours::accent : cantusColour, ex.cantus[(size_t) b].alter != 0, false);
    }

    // Opening rest.
    const int firstTick = line.empty() ? model.nextTick : line.front().start;
    if (firstTick > 0 && firstTick <= kCpTicksPerBar / 2)
    {
        auto& font = SmuflFont::instance();
        g.setColour (cpColour.withAlpha (0.85f));
        font.draw (g, firstTick == 4 ? smufl::restHalf : smufl::restQuarter, xOfTick (l, 0), cpS.top + 2.0f * sp, sp);
    }

    // Counterpoint, with its ties and accidentals (an accidental lasts until the bar line).
    std::map<int, int> accidentals; // diatonic -> alteration in force in the current bar
    int accidentalBar = -1;
    for (int i = 0; i < static_cast<int> (line.size()); ++i)
    {
        const auto& n = line[(size_t) i];
        const auto ink = i == model.selectedNote ? juce::Colours::white : noteInk[(size_t) i];
        const auto parts = pieces (n.start, n.length);
        for (std::size_t k = 0; k < parts.size(); ++k)
        {
            const auto [start, length] = parts[k];
            const int bar = start / kCpTicksPerBar;
            if (bar != accidentalBar)
            {
                accidentals.clear();
                accidentalBar = bar;
            }
            const auto it = accidentals.find (n.pitch.diatonic);
            const int inForce = it == accidentals.end() ? 0 : it->second;
            const bool showAccidental = n.pitch.alter != inForce && n.pitch.alter != 0;
            const bool showNatural = n.pitch.alter == 0 && inForce != 0;
            accidentals[n.pitch.diatonic] = n.pitch.alter;
            const float x = xOfTick (l, start);
            drawNote (g, l, cpS, n.pitch, x, length, ink, showAccidental, showNatural);

            if (k + 1 < parts.size())
            {
                // Tie to the next piece, on the side away from the stem.
                const float x2 = xOfTick (l, parts[k + 1].first);
                const float y = yOf (cpS, n.pitch.diatonic, sp);
                const bool below = n.pitch.diatonic - cpS.bottomDiatonic() >= 4;
                const float yy = below ? y + 0.7f * sp : y - 0.7f * sp;
                juce::Path tie;
                const float xa = x + 1.4f * sp, xb = x2 - 0.2f * sp;
                tie.startNewSubPath (xa, yy);
                tie.quadraticTo ((xa + xb) * 0.5f, yy + (below ? 1.0f : -1.0f) * 0.9f * sp, xb, yy);
                g.setColour (ink);
                g.strokePath (tie, juce::PathStrokeType (juce::jmax (1.2f, 0.16f * sp)));
            }
        }
    }

    // Figures: the interval at each attack, and over the bar line under a tied note.
    g.setFont (juce::FontOptions (juce::jmax (10.0f, 1.35f * sp), juce::Font::bold));
    auto figure = [&] (const CpPitch& p, int bar, double tick, bool tied)
    {
        const auto iv = intervalBetween (p, ex.cantus[(size_t) bar]);
        auto colour = iv.isConsonant() ? (iv.isPerfect() ? colours::textDim : colours::text) : warningColour;
        g.setColour (colour);
        auto text = u8 (iv.figure());
        if (tied)
            text = "(" + text + ")";
        g.drawText (text, juce::Rectangle<float> (xOfTick (l, tick) - 1.0f * sp, l.figuresY - 0.9f * sp, 3.0f * sp, 1.8f * sp),
                    juce::Justification::centred);
    };
    for (const auto& n : line)
    {
        const int bar = n.start / kCpTicksPerBar;
        if (bar >= static_cast<int> (ex.cantus.size()))
            continue;
        figure (n.pitch, bar, n.start, false);
        for (int b = bar + 1; b < static_cast<int> (ex.cantus.size()) && b * kCpTicksPerBar < n.end(); ++b)
            figure (n.pitch, b, b * kCpTicksPerBar, true);
    }

    // Rings around the notes of the selected issue.
    if (model.issues != nullptr && model.selectedIssue >= 0 && model.selectedIssue < static_cast<int> (model.issues->size()))
    {
        const auto& issue = (*model.issues)[(size_t) model.selectedIssue];
        const auto colour = issue.severity == CpSeverity::error ? errorColour : warningColour;
        g.setColour (colour);
        std::vector<juce::Point<float>> centres;
        for (const int n : issue.notes)
            if (n >= 0 && n < static_cast<int> (line.size()))
                centres.push_back ({ xOfTick (l, line[(size_t) n].start) + 0.6f * sp, yOf (cpS, line[(size_t) n].pitch.diatonic, sp) });
        for (std::size_t k = 0; k < centres.size(); ++k)
        {
            g.drawEllipse (juce::Rectangle<float> (1.9f * sp, 1.9f * sp).withCentre (centres[k]), juce::jmax (1.5f, 0.2f * sp));
            if (k > 0)
                g.drawLine (juce::Line<float> (centres[k - 1], centres[k]), juce::jmax (1.0f, 0.12f * sp));
        }
        if (issue.cantus && issue.bar < static_cast<int> (ex.cantus.size()))
        {
            const juce::Point<float> c (xOfTick (l, issue.bar * kCpTicksPerBar) + 0.85f * sp, yOf (cfS, ex.cantus[(size_t) issue.bar].diatonic, sp));
            g.drawEllipse (juce::Rectangle<float> (2.2f * sp, 1.9f * sp).withCentre (c), juce::jmax (1.5f, 0.2f * sp));
        }
        if (issue.notes.empty())
        {
            const float x = l.firstBarX + l.barWidth * static_cast<float> (issue.bar);
            g.drawRect (juce::Rectangle<float> (x + 0.2f * sp, l.upper.top - 1.0f * sp, l.barWidth - 0.4f * sp,
                                                l.lower.top + 5.0f * sp - l.upper.top), juce::jmax (1.5f, 0.2f * sp));
        }
    }

    // Hint: the pitches that make no fault, where the next note goes.
    if (! model.editCantus && model.nextLength > 0)
    {
        const float x = xOfTick (l, model.nextTick);
        g.setColour (hintColour.withAlpha (0.85f));
        for (const auto& p : model.hints)
        {
            const float y = yOf (cpS, p.diatonic, sp);
            g.fillEllipse (juce::Rectangle<float> (0.9f * sp, 0.9f * sp).withCentre ({ x + 0.6f * sp, y }));
            if (p.alter != 0)
            {
                g.setFont (juce::FontOptions (juce::jmax (9.0f, 1.1f * sp)));
                g.drawText (p.alter > 0 ? "#" : "b", juce::Rectangle<float> (x - 1.0f * sp, y - 0.7f * sp, 1.2f * sp, 1.4f * sp),
                            juce::Justification::centred);
            }
        }

        // Ghost of the note a click would write.
        if (hover && ! drag && overStaff (cpS, hover->y, sp) && cpNoteAt (*hover) < 0)
        {
            const int d = diatonicAt (cpS, hover->y, sp);
            drawNote (g, l, cpS, { d, 0 }, x, model.nextLength, cpColour.withAlpha (0.35f), false, false);
        }
    }
    if (model.editCantus && hover && ! drag && overStaff (cfS, hover->y, sp) && cantusNoteAt (*hover) < 0)
    {
        const int d = diatonicAt (cfS, hover->y, sp);
        drawNote (g, l, cfS, { d, 0 }, xOfTick (l, static_cast<double> (ex.cantus.size()) * kCpTicksPerBar), 8,
                  cantusColour.withAlpha (0.35f), false, false);
    }

    // Playback cursor.
    if (model.playTick >= 0.0)
    {
        const float x = xOfTick (l, model.playTick) + 0.6f * sp;
        g.setColour (colours::accent.withAlpha (0.5f));
        g.fillRect (juce::Rectangle<float> (x - 1.0f, l.upper.top - 1.5f * sp, 2.0f, l.lower.top + 5.5f * sp - l.upper.top));
    }
}

void CounterpointScore::mouseMove (const juce::MouseEvent& e)
{
    hover = e.position;
    repaint();
}

void CounterpointScore::mouseExit (const juce::MouseEvent&)
{
    hover.reset();
    repaint();
}

void CounterpointScore::mouseDown (const juce::MouseEvent& e)
{
    grabKeyboardFocus();
    if (model.exercise == nullptr)
        return;
    const auto l = layout();
    const float sp = l.sp;

    if (model.editCantus)
    {
        if (const int i = cantusNoteAt (e.position); i >= 0)
        {
            if (onCantusSelect) onCantusSelect (i);
            const int d = model.exercise->cantus[(size_t) i].diatonic;
            drag = Drag { true, i, d, e.position.y, d };
            return;
        }
        if (overStaff (cfStaff (l), e.position.y, sp)
            && e.position.x > xOfTick (l, static_cast<double> (model.exercise->cantus.size() - (model.exercise->cantus.empty() ? 0 : 1)) * kCpTicksPerBar) + 2.0f * sp)
        {
            if (onCantusAppend) onCantusAppend ({ diatonicAt (cfStaff (l), e.position.y, sp), 0 });
            return;
        }
        if (onCantusSelect) onCantusSelect (-1);
        return;
    }

    if (const int i = cpNoteAt (e.position); i >= 0)
    {
        if (onSelect) onSelect (i);
        const int d = (*model.line)[(size_t) i].pitch.diatonic;
        drag = Drag { false, i, d, e.position.y, d };
        return;
    }
    if (model.nextLength > 0 && overStaff (cpStaff (l), e.position.y, sp))
    {
        if (onAppend) onAppend ({ diatonicAt (cpStaff (l), e.position.y, sp), 0 });
        return;
    }
    if (onSelect) onSelect (-1);
}

void CounterpointScore::mouseDrag (const juce::MouseEvent& e)
{
    if (! drag || model.exercise == nullptr)
        return;
    const auto l = layout();
    const int d = drag->startDiatonic + juce::roundToInt ((drag->startY - e.position.y) / (l.sp * 0.5f));
    if (d == drag->diatonic)
        return;
    drag->diatonic = d;
    if (drag->cantus)
    {
        if (onCantusPitch) onCantusPitch (drag->index, { d, 0 }, false);
    }
    else if (onPitch)
        onPitch (drag->index, { d, 0 }, false);
}

void CounterpointScore::mouseUp (const juce::MouseEvent&)
{
    if (drag && drag->diatonic != drag->startDiatonic)
    {
        if (drag->cantus)
        {
            if (onCantusPitch) onCantusPitch (drag->index, { drag->diatonic, 0 }, true);
        }
        else if (onPitch)
            onPitch (drag->index, { drag->diatonic, 0 }, true);
    }
    drag.reset();
}

bool CounterpointScore::keyPressed (const juce::KeyPress& key)
{
    return onKey && onKey (key);
}

// =============================================================================
// CounterpointWidget
// =============================================================================

CounterpointWidget::CounterpointWidget (AppState& s) : Widget (s)
{
    int id = 1;
    for (const auto& cf : classicCantusFirmi())
        cantusBox.addItem (u8 (std::string (cf.name)), id++);
    cantusBox.addItem (u8 ("Personnalisé"), kCustomCantusId);
    cantusBox.setTooltip (u8 ("Le cantus firmus : ceux de Fux (Gradus ad Parnassum, 1725), un par mode, "
                              "ou le vôtre (« Modifier le cantus »)"));
    cantusBox.onChange = [this]
    {
        const int sel = cantusBox.getSelectedId();
        if (sel >= 1 && sel <= static_cast<int> (classicCantusFirmi().size()))
            loadCantus (sel - 1);
    };
    addAndMakeVisible (cantusBox);

    for (int sp = 1; sp <= 5; ++sp)
        speciesBox.addItem (u8 (speciesName (static_cast<Species> (sp))), sp);
    speciesBox.setTooltip (u8 ("1re : note contre note · 2e : deux notes contre une · 3e : quatre notes contre une · "
                               "4e : syncopes et retards · 5e : contrepoint fleuri"));
    speciesBox.onChange = [this] { setSpecies (static_cast<Species> (juce::jlimit (1, 5, speciesBox.getSelectedId()))); };
    addAndMakeVisible (speciesBox);

    positionBox.addItem (u8 ("Au-dessus du cantus"), 1);
    positionBox.addItem (u8 ("Au-dessous du cantus"), 2);
    positionBox.onChange = [this]
    {
        exercise.above = positionBox.getSelectedId() != 2;
        line.clear();
        solutionShown = false;
        lineChanged();
    };
    addAndMakeVisible (positionBox);

    valueBox.addItem (u8 ("Valeur : auto"), 1);
    valueBox.addItem (u8 ("Ronde"), 9);
    valueBox.addItem (u8 ("Blanche pointée"), 7);
    valueBox.addItem (u8 ("Blanche"), 5);
    valueBox.addItem (u8 ("Noire"), 3);
    valueBox.addItem (u8 ("Croche"), 2);
    valueBox.setSelectedId (1, juce::dontSendNotification);
    valueBox.setTooltip (u8 ("Durée de la prochaine note. Auto : la valeur de l'espèce (en 5e espèce, choisir librement)"));
    valueBox.onChange = [this] { refreshScore(); };
    addAndMakeVisible (valueBox);

    restToggle.setTooltip (u8 ("Commencer par un demi-soupir (la note entre sur le temps faible). "
                               "Habituel en 4e espèce ; se choisit avant la première note."));
    restToggle.onClick = [this] { lineChanged(); };
    addAndMakeVisible (restToggle);

    liveToggle.setTooltip (u8 ("Signale les fautes à mesure que les notes sont écrites"));
    liveToggle.onClick = [this] { lineChanged(); };
    addAndMakeVisible (liveToggle);

    hintToggle.setTooltip (u8 ("Montre en vert, à la place de la note suivante, les hauteurs possibles sans faute"));
    hintToggle.onClick = [this] { refreshScore(); };
    addAndMakeVisible (hintToggle);

    editCantusToggle.setTooltip (u8 ("Écrire son propre cantus : clic après la dernière note pour ajouter une ronde, "
                                     "glisser une note pour la changer, Retour arrière pour effacer la dernière. "
                                     "Le mode est celui de la dernière note."));
    editCantusToggle.onClick = [this]
    {
        selectedCantus = -1;
        if (editCantusToggle.getToggleState())
            cantusBox.setSelectedId (kCustomCantusId, juce::dontSendNotification);
        resized();
        lineChanged();
    };
    addAndMakeVisible (editCantusToggle);

    checkButton.setTooltip (u8 ("Corrige l'exercice : fautes (rouge), maladresses (orange) et note sur 20"));
    checkButton.onClick = [this]
    {
        recheck (true);
        checked = true;
        selectedIssue = issues.empty() ? -1 : 0;
        refreshScore();
    };
    addAndMakeVisible (checkButton);

    solutionButton.setTooltip (u8 ("Écrit un contrepoint correct ; cliquer encore pour une autre solution"));
    solutionButton.onClick = [this] { solution(); };
    addAndMakeVisible (solutionButton);

    undoButton.setTooltip (u8 ("Efface la dernière note (Retour arrière)"));
    undoButton.onClick = [this] { removeLast(); };
    addAndMakeVisible (undoButton);

    clearButton.setTooltip (u8 ("Efface tout le contrepoint (en modifiant le cantus : efface le cantus)"));
    clearButton.onClick = [this]
    {
        if (editCantusToggle.getToggleState())
            exercise.cantus.clear();
        line.clear();
        solutionShown = false;
        lineChanged();
        resized();
    };
    addAndMakeVisible (clearButton);

    playButton.setTooltip (u8 ("Joue les deux voix dans le tempérament courant"));
    playButton.onClick = [this] { playStart >= 0.0 ? stop() : play(); };
    addAndMakeVisible (playButton);

    addAndMakeVisible (sound);

    score.onAppend = [this] (CpPitch p) { append (p); };
    score.onSelect = [this] (int i)
    {
        selectedNote = i;
        if (i >= 0 && i < static_cast<int> (line.size()))
        {
            const auto& n = line[(size_t) i];
            const int bar = juce::jlimit (0, static_cast<int> (exercise.cantus.size()) - 1, n.start / kCpTicksPerBar);
            hear (n.pitch, &exercise.cantus[(size_t) bar]);
            // Select the first issue about this note.
            for (int k = 0; k < static_cast<int> (issues.size()); ++k)
                if (involves (issues[(size_t) k], i))
                {
                    selectedIssue = k;
                    break;
                }
        }
        refreshScore();
    };
    score.onPitch = [this] (int i, CpPitch p, bool done) { setNotePitch (i, p, done); };
    score.onCantusAppend = [this] (CpPitch p)
    {
        exercise.cantus.push_back (p);
        exercise.mode = modeOfFinal (p.letter());
        selectedCantus = static_cast<int> (exercise.cantus.size()) - 1;
        hear (p);
        resized();
        lineChanged();
    };
    score.onCantusSelect = [this] (int i)
    {
        selectedCantus = i;
        if (i >= 0)
            hear (exercise.cantus[(size_t) i]);
        refreshScore();
    };
    score.onCantusPitch = [this] (int i, CpPitch p, bool done)
    {
        if (i < 0 || i >= static_cast<int> (exercise.cantus.size()))
            return;
        exercise.cantus[(size_t) i] = p;
        exercise.mode = modeOfFinal (exercise.cantus.back().letter());
        if (! done)
            hear (p);
        lineChanged();
    };
    score.onKey = [this] (const juce::KeyPress& k) { return handleKey (k); };
    score.setWantsKeyboardFocus (true);

    viewport.setViewedComponent (&score, false);
    viewport.setScrollBarsShown (false, true);
    addAndMakeVisible (viewport);

    speciesBox.setSelectedId (1, juce::dontSendNotification);
    positionBox.setSelectedId (1, juce::dontSendNotification);
    cantusBox.setSelectedId (1, juce::dontSendNotification);
    loadCantus (0);
}

CounterpointWidget::~CounterpointWidget()
{
    stopTimer();
}

// -- Exercise -------------------------------------------------------------------

void CounterpointWidget::loadCantus (int index)
{
    const auto& cf = classicCantusFirmi()[(size_t) juce::jlimit (0, static_cast<int> (classicCantusFirmi().size()) - 1, index)];
    exercise.cantus = cf.notes;
    exercise.mode = cf.mode;
    editCantusToggle.setToggleState (false, juce::dontSendNotification);
    line.clear();
    solutionShown = false;
    variant = 0;
    resized();
    lineChanged();
}

void CounterpointWidget::setSpecies (Species sp)
{
    exercise.species = sp;
    restToggle.setToggleState (sp == Species::fourth, juce::dontSendNotification);
    line.clear();
    solutionShown = false;
    variant = 0;
    resized();
    lineChanged();
}

int CounterpointWidget::startTick() const
{
    return restToggle.getToggleState() && exercise.species != Species::first ? kCpTicksPerBar / 2 : 0;
}

int CounterpointWidget::nextLength() const
{
    const int tick = line.empty() ? startTick() : line.back().end();
    const int remaining = totalTicks (exercise) - tick;
    if (remaining <= 0 || exercise.cantus.size() < 2)
        return 0;
    const int chosen = valueBox.getSelectedId() - 1; // ticks; 0 = auto
    int length = chosen;
    if (chosen <= 0)
    {
        const auto lengths = counterpointLengthsAt (exercise, tick);
        length = lengths.empty() ? remaining : lengths.front();
    }
    return std::min (length, remaining);
}

void CounterpointWidget::recheck (bool complete)
{
    issues = checkCounterpoint (exercise, line, complete);
}

void CounterpointWidget::lineChanged (bool keepIssues)
{
    restToggle.setEnabled (line.empty() && exercise.species != Species::first);
    if (! keepIssues)
    {
        checked = false;
        selectedIssue = -1;
        if (liveToggle.getToggleState() && ! editCantusToggle.getToggleState())
            recheck (! line.empty() && line.back().end() >= totalTicks (exercise));
        else
            issues.clear();
    }
    if (selectedNote >= static_cast<int> (line.size()))
        selectedNote = -1;
    panelScroll = 0;
    refreshScore();
}

void CounterpointWidget::refreshScore()
{
    CounterpointScore::Model m;
    m.exercise = &exercise;
    m.line = &line;
    m.issues = &issues;
    m.selectedIssue = selectedIssue;
    m.selectedNote = selectedNote;
    m.selectedCantus = selectedCantus;
    m.editCantus = editCantusToggle.getToggleState();
    m.nextTick = line.empty() ? startTick() : line.back().end();
    m.nextLength = nextLength();
    if (hintToggle.getToggleState() && m.nextLength > 0 && ! m.editCantus)
        m.hints = possibleNextPitches (exercise, line, m.nextLength, startTick());
    if (playStart >= 0.0)
        m.playTick = (juce::Time::getMillisecondCounterHiRes() - playStart) / 1000.0 / secondsPerTick;
    score.setModel (std::move (m));

    const bool cantusMode = editCantusToggle.getToggleState();
    undoButton.setEnabled (cantusMode ? ! exercise.cantus.empty() : ! line.empty());
    checkButton.setEnabled (! cantusMode && ! line.empty());
    solutionButton.setEnabled (! cantusMode && exercise.cantus.size() >= 2);
    playButton.setButtonText (playStart >= 0.0 ? u8 ("Stop") : u8 ("Jouer"));
    repaint (panelArea);
}

void CounterpointWidget::append (CpPitch p)
{
    const int length = nextLength();
    if (length <= 0)
        return;
    const int tick = line.empty() ? startTick() : line.back().end();
    // In the hint, the leading tone is written sharp: take the hint's spelling when the letter matches.
    if (hintToggle.getToggleState())
    {
        const auto hints = possibleNextPitches (exercise, line, length, startTick());
        const bool natural = std::find (hints.begin(), hints.end(), p) != hints.end();
        if (! natural)
            for (const auto& h : hints)
                if (h.diatonic == p.diatonic)
                    p = h;
    }
    line.push_back ({ p, tick, length });
    selectedNote = static_cast<int> (line.size()) - 1;
    solutionShown = false;
    const int bar = juce::jlimit (0, static_cast<int> (exercise.cantus.size()) - 1, tick / kCpTicksPerBar);
    hear (p, &exercise.cantus[(size_t) bar]);
    lineChanged();

    // Keep the place of the next note in view.
    const int x = score.xOfTick (line.back().end());
    if (x > viewport.getViewPositionX() + viewport.getViewWidth() - 80)
        viewport.setViewPosition (juce::jmax (0, x - viewport.getViewWidth() / 3), 0);
}

void CounterpointWidget::removeLast()
{
    if (editCantusToggle.getToggleState())
    {
        if (exercise.cantus.empty())
            return;
        exercise.cantus.pop_back();
        if (! exercise.cantus.empty())
            exercise.mode = modeOfFinal (exercise.cantus.back().letter());
        const int total = totalTicks (exercise);
        while (! line.empty() && line.back().end() > total)
            line.pop_back();
        selectedCantus = -1;
        resized();
        lineChanged();
        return;
    }
    if (line.empty())
        return;
    line.pop_back();
    selectedNote = line.empty() ? -1 : static_cast<int> (line.size()) - 1;
    solutionShown = false;
    lineChanged();
}

void CounterpointWidget::setNotePitch (int index, CpPitch p, bool done)
{
    if (index < 0 || index >= static_cast<int> (line.size()))
        return;
    auto& n = line[(size_t) index];
    if (n.pitch.diatonic == p.diatonic)
        p.alter = n.pitch.alter;
    n.pitch = p;
    selectedNote = index;
    solutionShown = false;
    if (! done)
    {
        const int bar = juce::jlimit (0, static_cast<int> (exercise.cantus.size()) - 1, n.start / kCpTicksPerBar);
        hear (p, &exercise.cantus[(size_t) bar]);
    }
    lineChanged();
}

void CounterpointWidget::alter (int delta)
{
    if (editCantusToggle.getToggleState())
    {
        if (selectedCantus < 0 || selectedCantus >= static_cast<int> (exercise.cantus.size()))
            return;
        auto& p = exercise.cantus[(size_t) selectedCantus];
        p.alter = delta == 0 ? 0 : juce::jlimit (-1, 1, delta);
        hear (p);
        lineChanged();
        return;
    }
    if (selectedNote < 0 || selectedNote >= static_cast<int> (line.size()))
        return;
    auto& p = line[(size_t) selectedNote].pitch;
    p.alter = delta == 0 ? 0 : juce::jlimit (-1, 1, delta);
    const int bar = juce::jlimit (0, static_cast<int> (exercise.cantus.size()) - 1, line[(size_t) selectedNote].start / kCpTicksPerBar);
    hear (p, &exercise.cantus[(size_t) bar]);
    lineChanged();
}

bool CounterpointWidget::handleKey (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::backspaceKey || key == juce::KeyPress::deleteKey)
    {
        removeLast();
        return true;
    }
    const auto c = key.getTextCharacter();
    if (c == '#' || c == 's' || c == '+') { alter (1); return true; }
    if (c == 'b' || c == '-')             { alter (-1); return true; }
    if (c == 'n' || c == '=')             { alter (0); return true; }
    if (key == juce::KeyPress::upKey || key == juce::KeyPress::downKey)
    {
        const int delta = key == juce::KeyPress::upKey ? 1 : -1;
        if (editCantusToggle.getToggleState())
        {
            if (selectedCantus >= 0 && selectedCantus < static_cast<int> (exercise.cantus.size()))
            {
                auto p = exercise.cantus[(size_t) selectedCantus];
                score.onCantusPitch (selectedCantus, { p.diatonic + delta, 0 }, false);
            }
            return true;
        }
        if (selectedNote >= 0 && selectedNote < static_cast<int> (line.size()))
            setNotePitch (selectedNote, { line[(size_t) selectedNote].pitch.diatonic + delta, 0 }, false);
        return true;
    }
    if (key == juce::KeyPress::leftKey || key == juce::KeyPress::rightKey)
    {
        const int n = static_cast<int> (line.size());
        if (n > 0)
        {
            selectedNote = juce::jlimit (0, n - 1, (selectedNote < 0 ? n : selectedNote) + (key == juce::KeyPress::leftKey ? -1 : 1));
            score.onSelect (selectedNote);
        }
        return true;
    }
    if (key == juce::KeyPress::spaceKey)
    {
        playStart >= 0.0 ? stop() : play();
        return true;
    }
    return false;
}

void CounterpointWidget::solution()
{
    // Several clicks: other solutions.
    if (solutionShown)
        ++variant;
    auto written = writeCounterpoint (exercise, variant);
    if (written.empty())
    {
        issues.clear();
        checked = false;
        line.clear();
        solutionShown = false;
        lineChanged();
        issues.push_back ({ CpRule::incomplete, CpSeverity::error, 0, {}, false, u8 ("Pas de solution trouvée").toStdString(),
                            {}, u8 ("Ce cantus ne se laisse pas accompagner sans faute dans cette espèce "
                                    "(un saut de triton, une fin qui ne descend pas sur la finale...).").toStdString() });
        refreshScore();
        return;
    }
    line = std::move (written);
    restToggle.setToggleState (line.front().start > 0, juce::dontSendNotification);
    solutionShown = true;
    selectedNote = -1;
    issues = checkCounterpoint (exercise, line, true);
    checked = true;
    selectedIssue = -1;
    restToggle.setEnabled (false);
    panelScroll = 0;
    refreshScore();
}

// -- Sound ------------------------------------------------------------------------

void CounterpointWidget::hear (CpPitch p, const CpPitch* against)
{
    const int n = state.getDivisions();
    std::vector<int> notes { p.noteNumber (n) };
    if (against != nullptr)
        notes.push_back (against->noteNumber (n));
    playNotes (*this, state, notes, std::nullopt, 0.75f, 0.0, 0.9);
}

void CounterpointWidget::play()
{
    stop();
    const int n = state.getDivisions();
    const double bar = secondsPerTick * kCpTicksPerBar;
    for (int b = 0; b < static_cast<int> (exercise.cantus.size()); ++b)
        playNotes (*this, state, { exercise.cantus[(size_t) b].noteNumber (n) }, std::nullopt, 0.6f, b * bar, bar * 0.97);
    for (const auto& note : line)
        playNotes (*this, state, { note.pitch.noteNumber (n) }, std::nullopt, 0.8f, note.start * secondsPerTick,
                   note.length * secondsPerTick * 0.95);
    playStart = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (30);
    refreshScore();
}

void CounterpointWidget::stop()
{
    if (playStart >= 0.0)
        stopAllNotes (*this);
    playStart = -1.0;
    stopTimer();
    refreshScore();
}

void CounterpointWidget::timerCallback()
{
    const double elapsed = (juce::Time::getMillisecondCounterHiRes() - playStart) / 1000.0;
    if (elapsed > secondsPerTick * totalTicks (exercise) + 0.3)
    {
        playStart = -1.0;
        stopTimer();
    }
    refreshScore();
}

void CounterpointWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & (AppState::tuningChanged | AppState::notationChanged)) != 0)
    {
        if (checked || liveToggle.getToggleState())
            recheck (checked || (! line.empty() && line.back().end() >= totalTicks (exercise))); // texts hold note names
        refreshScore();
        repaint();
    }
}

// -- Layout and panel ------------------------------------------------------------------------

void CounterpointWidget::resized()
{
    auto area = getLocalBounds().reduced (8);

    auto row1 = area.removeFromTop (26);
    cantusBox.setBounds (row1.removeFromLeft (200));
    row1.removeFromLeft (6);
    speciesBox.setBounds (row1.removeFromLeft (110));
    row1.removeFromLeft (6);
    positionBox.setBounds (row1.removeFromLeft (170));
    row1.removeFromLeft (6);
    valueBox.setBounds (row1.removeFromLeft (130));
    row1.removeFromLeft (6);
    restToggle.setBounds (row1.removeFromLeft (140));
    sound.setBounds (row1.removeFromRight (100));
    area.removeFromTop (6);

    auto row2 = area.removeFromTop (26);
    for (auto* b : { &checkButton, &solutionButton, &undoButton, &clearButton, &playButton })
    {
        b->setBounds (row2.removeFromLeft (b == &undoButton ? 140 : (b == &clearButton ? 100 : 86)));
        row2.removeFromLeft (6);
    }
    row2.removeFromLeft (6);
    hintToggle.setBounds (row2.removeFromLeft (80));
    liveToggle.setBounds (row2.removeFromLeft (170));
    editCantusToggle.setBounds (row2.removeFromLeft (160));
    area.removeFromTop (8);

    panelArea = area.removeFromRight (kPanelWidth);
    area.removeFromRight (8);
    viewport.setBounds (area);
    const int scrollBar = viewport.getScrollBarThickness();
    score.setSize (100, juce::jmax (200, area.getHeight() - scrollBar));
    score.setSize (score.preferredWidth (area.getWidth()), score.getHeight());
    refreshScore();
}

juce::String CounterpointWidget::noteDetail() const
{
    if (selectedNote < 0 || selectedNote >= static_cast<int> (line.size()) || exercise.cantus.empty())
        return {};
    const auto& n = line[(size_t) selectedNote];
    const int bar = juce::jlimit (0, static_cast<int> (exercise.cantus.size()) - 1, n.start / kCpTicksPerBar);
    const auto& cf = exercise.cantus[(size_t) bar];
    const auto iv = intervalBetween (n.pitch, cf);
    const int divisions = state.getDivisions();
    const int steps = std::abs (n.pitch.noteNumber (divisions) - cf.noteNumber (divisions));
    const double cents = state.getTuning().intervalCents (steps);
    auto text = u8 (n.pitch.name()) + u8 (" sur ") + u8 (cf.name()) + u8 (" : ") + u8 (iv.name())
              + u8 (" · ") + juce::String (juce::roundToInt (cents)) + u8 (" cents (") + u8 (state.getTuning().name()) + ")";
    if (divisions != 12)
        text << u8 (", ") << juce::String (steps) << u8 (" pas");
    return text;
}

void CounterpointWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    paintPanel (g);
}

void CounterpointWidget::paintPanel (juce::Graphics& g) const
{
    auto& rows = const_cast<std::vector<juce::Rectangle<int>>&> (issueRows);
    rows.clear();

    g.setColour (colours::panel);
    g.fillRoundedRectangle (panelArea.toFloat(), 6.0f);
    auto area = panelArea.reduced (12, 10);
    g.saveState();
    g.reduceClipRegion (area);

    auto text = [&] (const juce::String& s, float size, juce::Colour c, bool bold = false, int gap = 4)
    {
        juce::Font font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
        juce::AttributedString as;
        as.append (s, font, c);
        as.setWordWrap (juce::AttributedString::byWord);
        juce::TextLayout tl;
        tl.createLayout (as, static_cast<float> (area.getWidth()));
        const int h = static_cast<int> (std::ceil (tl.getHeight()));
        tl.draw (g, area.removeFromTop (h).toFloat());
        area.removeFromTop (gap);
        return h;
    };

    const bool cantusMode = editCantusToggle.getToggleState();
    const int bars = static_cast<int> (exercise.cantus.size());
    text (u8 (speciesName (exercise.species)) + u8 (" · ") + u8 (std::string (counterpointModeName (exercise.mode)))
          + (exercise.above ? u8 (" · au-dessus") : u8 (" · au-dessous")), 16.0f, colours::text, true);
    text (u8 (speciesSummary (exercise.species)), 12.5f, colours::textDim, false, 10);

    if (cantusMode)
    {
        text (u8 ("Modification du cantus : ") + juce::String (bars) + u8 (" notes. Mode d'après la finale : ")
              + u8 (std::string (counterpointModeName (exercise.mode))) + u8 ("."), 13.0f, colours::text, false, 6);
        text (u8 ("Un cantus de 8 à 16 rondes, conjoint pour l'essentiel, qui finit sur la finale par degré "
                  "conjoint (2-1 de préférence)."), 12.0f, colours::textDim, false, 8);
    }
    else
    {
        const int end = line.empty() ? 0 : line.back().end();
        const int written = juce::jmin (bars, (end + kCpTicksPerBar - 1) / kCpTicksPerBar);
        text (u8 ("Mesures écrites : ") + juce::String (written) + " / " + juce::String (bars), 13.0f, colours::text);

        int errors = 0, warnings = 0;
        for (const auto& i : issues)
            (i.severity == CpSeverity::error ? errors : warnings)++;
        auto counts = juce::String (errors) + (errors > 1 ? u8 (" fautes, ") : u8 (" faute, "))
                    + juce::String (warnings) + (warnings > 1 ? u8 (" remarques") : u8 (" remarque"));
        if (checked)
        {
            const int mark = counterpointMark (issues);
            const auto colour = errors > 0 ? errorColour : (warnings > 0 ? warningColour : hintColour);
            text (u8 ("Note : ") + juce::String (mark) + u8 ("/20"), 20.0f, colour, true, 0);
            text (counts + (solutionShown ? u8 (" · solution proposée (variante ") + juce::String (variant + 1) + ")" : juce::String()),
                  12.5f, colours::textDim, false, 8);
        }
        else if (liveToggle.getToggleState())
            text (u8 ("Correction en direct : ") + counts, 13.0f, errors > 0 ? errorColour : colours::textDim, false, 8);
        else
            text (u8 ("Écrivez le contrepoint sur la portée, puis « Vérifier ». « Indice » montre les notes possibles."),
                  12.5f, colours::textDim, false, 8);

        if (const auto detail = noteDetail(); detail.isNotEmpty())
            text (detail, 12.5f, colours::accent, false, 8);
    }

    // Issues (scrollable).
    area = area.withY (area.getY() - panelScroll).withHeight (area.getHeight() + panelScroll);
    if (checked && issues.empty())
        text (u8 ("Aucune faute ni maladresse : bravo !"), 14.0f, hintColour, true);
    for (int k = 0; k < static_cast<int> (issues.size()); ++k)
    {
        const auto& issue = issues[(size_t) k];
        const auto colour = issue.severity == CpSeverity::error ? errorColour : warningColour;
        const int top = area.getY();
        const bool selected = k == selectedIssue;
        auto dotArea = area;
        area.removeFromLeft (16);
        text (u8 (issue.title), 13.5f, colour, true, 1);
        if (! issue.detail.empty())
            text (u8 (issue.detail), 12.0f, colours::text, false, 2);
        if (selected && ! issue.explanation.empty())
            text (u8 (issue.explanation), 12.0f, colours::textDim, false, 2);
        area.setLeft (dotArea.getX());
        g.setColour (colour);
        g.fillEllipse (static_cast<float> (dotArea.getX()), static_cast<float> (top + 5), 8.0f, 8.0f);
        const juce::Rectangle<int> row (dotArea.getX() - 4, top - 2, dotArea.getWidth() + 8, area.getY() - top + 2);
        if (selected)
        {
            g.setColour (colour.withAlpha (0.12f));
            g.fillRoundedRectangle (row.toFloat(), 4.0f);
        }
        rows.push_back (row);
        area.removeFromTop (6);
    }

    // Help at the bottom.
    g.restoreState();
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    const auto help = cantusMode
        ? u8 ("Clic après la dernière note : ajouter · glisser ou ↑↓ : hauteur · # b n : altération · Retour arrière : effacer")
        : u8 ("Clic sur la portée : note suivante · glisser ou ↑↓ : hauteur · # b n : altération · Retour arrière : effacer · Espace : jouer");
    g.drawFittedText (help, panelArea.reduced (12, 6).removeFromBottom (30), juce::Justification::bottomLeft, 2);
}

void CounterpointWidget::mouseDown (const juce::MouseEvent& e)
{
    if (! panelArea.contains (e.getPosition()))
        return;
    for (int k = 0; k < static_cast<int> (issueRows.size()); ++k)
        if (issueRows[(size_t) k].contains (e.getPosition()))
        {
            selectedIssue = selectedIssue == k ? -1 : k;
            if (selectedIssue >= 0)
            {
                // Bring the bar into view.
                const auto& issue = issues[(size_t) selectedIssue];
                const int x = score.xOfTick (issue.bar * kCpTicksPerBar);
                if (x < viewport.getViewPositionX() || x > viewport.getViewPositionX() + viewport.getViewWidth() - 60)
                    viewport.setViewPosition (juce::jmax (0, x - viewport.getViewWidth() / 3), 0);
            }
            refreshScore();
            return;
        }
}

void CounterpointWidget::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! panelArea.contains (e.getPosition()))
        return;
    panelScroll = juce::jmax (0, panelScroll - juce::roundToInt (wheel.deltaY * 120.0f));
    repaint (panelArea);
}

} // namespace mbox
