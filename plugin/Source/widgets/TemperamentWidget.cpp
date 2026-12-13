#include "TemperamentWidget.h"

#include "../PluginProcessor.h"

#include <algorithm>
#include <cmath>

namespace mbox
{

namespace ji = theory::ji;

namespace
{
    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::FontOptions font (float size, bool bold = false)
    {
        return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain);
    }

    constexpr int kTopBarHeight = 34;
    constexpr int kStatusHeight = 18;
    constexpr int kChartHeight = 136;
    constexpr int kDriftHeight = 74;
    constexpr int kChartMin = 5;
    constexpr int kChartMax = 72;
    constexpr int kFooterRows = 4;

    const juce::Colour kGood { 0xff81c784 };
    const juce::Colour kFair { 0xffdce775 };
    const juce::Colour kPoor { 0xffffb74d };
    const juce::Colour kBad { 0xffe57373 };
    const juce::Colour kSeptimal { 0xffce93d8 };
    const juce::Colour kUndecimal { 0xff80cbc4 };

    /** Green (just) -> yellow -> orange -> red (30 cents and more). */
    juce::Colour errorColour (double absCents)
    {
        const auto e = static_cast<float> (absCents);
        if (e <= 3.0f)
            return kGood;
        if (e <= 10.0f)
            return kGood.interpolatedWith (kFair, (e - 3.0f) / 7.0f);
        if (e <= 18.0f)
            return kFair.interpolatedWith (kPoor, (e - 10.0f) / 8.0f);
        return kPoor.interpolatedWith (kBad, juce::jmin (1.0f, (e - 18.0f) / 14.0f));
    }

    juce::String signedCents (double c, int decimals = 1)
    {
        if (std::abs (c) < 0.05)
            return "0";
        const auto magnitude = decimals <= 0 ? juce::String (juce::roundToInt (std::abs (c))) : juce::String (std::abs (c), decimals);
        if (magnitude == "0")
            return "0";
        return (c > 0 ? "+" : juce::String::fromUTF8 ("\xe2\x88\x92")) + magnitude;
    }

    juce::String cents (double c, int decimals = 1) { return juce::String (c, decimals) + " c"; }

    juce::String tuningLabel (const theory::Tuning& t)
    {
        if (t.isEqual() && std::abs (t.periodCents() - 1200.0) < 1e-6)
            return juce::String (t.divisions()) + "-TET";
        return utf8 (t.name());
    }

    void playFrequencies (const juce::Component& from, std::vector<double> hz, double delay, double length)
    {
        auto* processor = findProcessor (from);
        const auto instrument = SoundSelector::chosenInstrument (from);
        if (processor == nullptr || ! instrument || hz.empty())
            return;
        std::sort (hz.begin(), hz.end());
        processor->getSpectrumEngine().getInstruments().playChord (hz, *instrument, 0.75f, delay, length);
    }

    /** Lattice directions in units of the fifth step (y down). */
    juce::Point<float> axisVector (std::size_t axis)
    {
        switch (axis)
        {
            case 0: return { 1.0f, 0.0f };          // 3: fifths across
            case 1: return { 0.5f, -0.866f };       // 5: major thirds up (triangular Tonnetz)
            case 2: return { -0.42f, -0.42f };      // 7
            case 3: return { 0.25f, -0.45f };       // 11
            default: return { -0.6f, 0.2f };        // 13
        }
    }

    ji::LatticePoint unitPoint (std::size_t axis, int sign = 1)
    {
        ji::LatticePoint p;
        p.e[axis] = sign;
        return p;
    }

    /** Neighbours drawn as an edge: one step on an axis, or a minor third (3 - 5). */
    bool simpleStep (const ji::LatticePoint& d)
    {
        int sum = 0;
        for (const int e : d.e)
            sum += std::abs (e);
        if (sum == 1)
            return true;
        return sum == 2 && d.e[0] == -d.e[1] && d.e[0] != 0;
    }

    /** Convex hull (Andrew's monotone chain). */
    std::vector<juce::Point<float>> convexHull (std::vector<juce::Point<float>> pts)
    {
        std::sort (pts.begin(), pts.end(), [] (auto a, auto b) { return a.x < b.x || (! (b.x < a.x) && a.y < b.y); });
        pts.erase (std::unique (pts.begin(), pts.end()), pts.end());
        if (pts.size() < 3)
            return pts;
        auto cross = [] (auto o, auto a, auto b) { return (a.x - o.x) * (b.y - o.y) - (a.y - o.y) * (b.x - o.x); };
        std::vector<juce::Point<float>> hull (2 * pts.size());
        std::size_t k = 0;
        for (std::size_t i = 0; i < pts.size(); ++i)
        {
            while (k >= 2 && cross (hull[k - 2], hull[k - 1], pts[i]) <= 0.0f)
                --k;
            hull[k++] = pts[i];
        }
        for (std::size_t i = pts.size() - 1, t = k + 1; i > 0; --i)
        {
            while (k >= t && cross (hull[k - 2], hull[k - 1], pts[i - 1]) <= 0.0f)
                --k;
            hull[k++] = pts[i - 1];
        }
        hull.resize (k - 1);
        return hull;
    }

    juce::String chordLabel (const ProgressionChord& c)
    {
        return utf8 (c.symbol.empty() ? c.chord.symbol() : c.symbol);
    }

    int rootNoteOf (const theory::Tuning& t, const std::vector<int>& notes, theory::PitchClass root)
    {
        if (notes.empty())
            return -1;
        const int lowest = *std::min_element (notes.begin(), notes.end());
        for (int note = lowest; note < lowest + t.divisions(); ++note)
            if (t.pitchClassOf (note) == root)
                return std::find (notes.begin(), notes.end(), note) != notes.end() ? note : note - t.divisions();
        return lowest;
    }
} // namespace

std::vector<ji::LatticePoint> TemperamentWidget::PlacedChord::points() const
{
    std::vector<ji::LatticePoint> out;
    for (const auto& n : chord.notes)
    {
        const auto p = root + n.point;
        if (std::find (out.begin(), out.end(), p) == out.end())
            out.push_back (p);
    }
    return out;
}

//==============================================================================
TemperamentWidget::TemperamentWidget (AppState& s) : Widget (s)
{
    for (auto* b : { &compareButton, &latticeButton })
    {
        b->setClickingTogglesState (false);
        b->setColour (juce::TextButton::buttonOnColourId, colours::accent.withAlpha (0.45f));
        addAndMakeVisible (*b);
    }
    compareButton.setTooltip (juce::String::fromUTF8 ("Erreur de chaque tempérament sur les intervalles justes"));
    latticeButton.setTooltip (juce::String::fromUTF8 ("Les accords en rapports de fréquences, sur le treillis des intervalles justes"));
    compareButton.onClick = [this] { setMode (false); };
    latticeButton.onClick = [this] { setMode (true); };

    limitBox.addItem (juce::String::fromUTF8 ("Limite 3 (pythagoricien)"), 3);
    limitBox.addItem ("Limite 5", 5);
    limitBox.addItem ("Limite 7", 7);
    limitBox.addItem ("Limite 11", 11);
    limitBox.addItem ("Limite 13", 13);
    limitBox.setSelectedId (7, juce::dontSendNotification);
    limitBox.setTooltip (juce::String::fromUTF8 ("Plus grand nombre premier des rapports justes : 5 = tierces justes (5/4), "
                                                 "7 = septième harmonique (7/4), 11 = intervalles neutres (11/9)..."));
    limitBox.onChange = [this]
    {
        scrollRow = 0;
        selectedRow = -1;
        rebuildComparison();
        rebuildLattice();
        repaint();
    };
    addAndMakeVisible (limitBox);

    sourceBox.addItem (juce::String::fromUTF8 ("Accord sélectionné"), sourceSelectedChord);
    sourceBox.addItem (juce::String::fromUTF8 ("Notes jouées / cliquées"), sourceActive);
    sourceBox.addItem (juce::String::fromUTF8 ("Progression (dérive)"), sourceProgression);
    sourceBox.addItem (juce::String::fromUTF8 ("Gamme de la tonalité"), sourceKey);
    sourceBox.setSelectedId (sourceSelectedChord, juce::dontSendNotification);
    sourceBox.setTooltip (juce::String::fromUTF8 ("Ce qui est placé sur le treillis"));
    sourceBox.onChange = [this]
    {
        rebuildLattice();
        resized();
        repaint();
    };
    addChildComponent (sourceBox);

    justButton.setTooltip (juce::String::fromUTF8 ("Joue l'accord (ou la progression, avec sa dérive) en intonation juste"));
    temperedButton.setTooltip (juce::String::fromUTF8 ("Joue la même chose dans le tempérament courant"));
    bothButton.setTooltip (juce::String::fromUTF8 ("Juste, puis tempéré, pour entendre la différence"));
    justButton.onClick = [this] { playJust (true); };
    temperedButton.onClick = [this] { playJust (false); };
    bothButton.onClick = [this]
    {
        playJust (true);
        const bool progression = sourceBox.getSelectedId() == sourceProgression;
        juce::Timer::callAfterDelay (progression ? static_cast<int> (placed.size()) * 1150 + 600 : 1700,
                                     [safe = juce::Component::SafePointer<TemperamentWidget> (this)]
                                     {
                                         if (safe != nullptr)
                                             safe->playJust (false);
                                     });
    };
    for (auto* b : { &justButton, &temperedButton, &bothButton })
        addChildComponent (*b);

    useButton.setTooltip (juce::String::fromUTF8 ("Passe tout l'éditeur dans ce tempérament"));
    useButton.onClick = [this]
    {
        if (selectedColumn >= 0 && selectedColumn < static_cast<int> (columns.size()))
            state.setTuning (columns[static_cast<std::size_t> (selectedColumn)]);
    };
    addAndMakeVisible (useButton);
    addAndMakeVisible (soundBox);

    rebuildComparison();
    rebuildLattice();
    setMode (false);
}

void TemperamentWidget::setMode (bool lattice)
{
    compareButton.setToggleState (! lattice, juce::dontSendNotification);
    latticeButton.setToggleState (lattice, juce::dontSendNotification);
    sourceBox.setVisible (lattice);
    for (auto* b : { &justButton, &temperedButton, &bothButton })
        b->setVisible (lattice);
    useButton.setVisible (! lattice);
    hoverPoint.reset();
    hoverRow = hoverColumn = -1;
    hoverDivisions = 0;
    statusText.clear();
    resized();
    repaint();
}

int TemperamentWidget::primeLimit() const
{
    return juce::jmax (3, limitBox.getSelectedId());
}

void TemperamentWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::tuningChanged) != 0)
        rebuildComparison();
    if ((changes & (AppState::tuningChanged | AppState::keyChanged | AppState::progressionChanged | AppState::selectionChanged
                    | AppState::activeNotesChanged | AppState::notationChanged))
        != 0)
        rebuildLattice();
    resized();
    repaint();
}

//==============================================================================
// Comparer
//==============================================================================
void TemperamentWidget::rebuildComparison()
{
    const int limit = primeLimit();
    const auto& current = state.getTuning();

    columns.clear();
    columns.push_back (current);
    auto addEqual = [this] (int n)
    {
        const auto t = theory::Tuning::equal (n);
        for (const auto& c : columns)
            if (c == t)
                return;
        columns.push_back (t);
    };
    if (extraDivisions > 0)
        addEqual (extraDivisions);
    for (const int n : { 12, 17, 19, 22, 24, 31, 41, 53, 72 })
        addEqual (n);

    reports.clear();
    for (const auto& t : columns)
        reports.push_back (ji::compareTemperament (t, limit));

    chartErrors.clear();
    for (int n = kChartMin; n <= kChartMax; ++n)
        chartErrors.push_back (ji::compareTemperament (theory::Tuning::equal (n), limit).meanRelativeError);
    notable = ji::notableDivisions (limit, kChartMin, kChartMax);

    selectedColumn = juce::jlimit (0, static_cast<int> (columns.size()) - 1, selectedColumn);
    if (! reports.empty())
        selectedRow = juce::jmin (selectedRow, static_cast<int> (reports.front().intervals.size()) - 1);
}

int TemperamentWidget::rowHeight() const
{
    return 17;
}

int TemperamentWidget::visibleRows() const
{
    const int body = tableArea.getHeight() - rowHeight() * (kFooterRows + 1) - 6;
    return juce::jmax (1, body / rowHeight());
}

juce::Rectangle<int> TemperamentWidget::cellBounds (int row, int column) const
{
    const int labelW = juce::jlimit (150, 290, static_cast<int> (tableArea.getWidth() * 0.42f));
    const int cols = static_cast<int> (columns.size());
    const int colW = juce::jmax (44, (tableArea.getWidth() - labelW) / juce::jmax (1, cols));
    const int x = column < 0 ? tableArea.getX() : tableArea.getX() + labelW + column * colW;
    const int w = column < 0 ? labelW : colW;
    int y = tableArea.getY();
    if (row >= 0)
        y += rowHeight() * (1 + row - scrollRow);
    return { x, y, w, rowHeight() };
}

int TemperamentWidget::columnAt (int x) const
{
    for (int c = 0; c < static_cast<int> (columns.size()); ++c)
    {
        const auto b = cellBounds (-1, c);
        if (b.getRight() > tableArea.getRight())
            break;
        if (x >= b.getX() && x < b.getRight())
            return c;
    }
    return -1;
}

int TemperamentWidget::rowAt (int y) const
{
    if (reports.empty())
        return -2;
    const int rel = y - tableArea.getY();
    if (rel < 0)
        return -2;
    if (rel < rowHeight())
        return -1; // header
    const int row = scrollRow + rel / rowHeight() - 1;
    if (row - scrollRow >= visibleRows() || row >= static_cast<int> (reports.front().intervals.size()))
        return -2;
    return row;
}

int TemperamentWidget::chartDivisionAt (juce::Point<int> p) const
{
    auto plot = chartArea.reduced (40, 0).withTrimmedTop (22).withTrimmedBottom (18);
    if (! chartArea.contains (p) || p.x < plot.getX() || p.x >= plot.getRight())
        return 0;
    const int count = kChartMax - kChartMin + 1;
    const int i = static_cast<int> ((p.x - plot.getX()) * count / juce::jmax (1, plot.getWidth()));
    return kChartMin + juce::jlimit (0, count - 1, i);
}

void TemperamentWidget::playInterval (const ji::Approximation& a, const theory::Tuning& t)
{
    const double low = t.frequencyOf (t.middleC());
    playFrequencies (*this, { low, low * a.interval.ratio.value() }, 0.0, 1.3);
    playFrequencies (*this, { low, low * std::pow (2.0, a.temperedCents / 1200.0) }, 1.5, 1.3);
}

void TemperamentWidget::paintTable (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (tableArea.toFloat().expanded (4.0f, 2.0f), 6.0f);
    if (reports.empty())
        return;

    const auto& rows = reports.front().intervals;
    const int labelW = cellBounds (-1, -1).getWidth();
    const int rh = rowHeight();

    // Header.
    g.setFont (font (12.0f, true));
    g.setColour (colours::textDim);
    {
        auto h = cellBounds (-1, -1).reduced (4, 0);
        g.drawText ("Intervalle juste", h.removeFromLeft (h.getWidth() - 96), juce::Justification::centredLeft);
        g.drawText ("Rapport", h.removeFromLeft (52), juce::Justification::centredRight);
        g.drawText ("Cents", h, juce::Justification::centredRight);
    }
    for (int c = 0; c < static_cast<int> (columns.size()); ++c)
    {
        const auto b = cellBounds (-1, c);
        if (b.getRight() > tableArea.getRight())
            break;
        if (c == selectedColumn)
        {
            g.setColour (colours::accent.withAlpha (0.18f));
            g.fillRect (b.getX(), tableArea.getY(), b.getWidth(), tableArea.getHeight());
        }
        const bool current = c == 0;
        g.setColour (current ? colours::secondary : (c == selectedColumn ? colours::accent : colours::text));
        g.drawFittedText (current ? tuningLabel (columns[0]) + "*" : tuningLabel (columns[static_cast<std::size_t> (c)]),
                          b.reduced (2, 0), juce::Justification::centred, 1, 0.7f);
    }
    g.setColour (colours::dim);
    g.drawHorizontalLine (tableArea.getY() + rh, static_cast<float> (tableArea.getX()), static_cast<float> (tableArea.getRight()));

    // Body.
    const int shown = juce::jmin (visibleRows(), static_cast<int> (rows.size()) - scrollRow);
    for (int i = 0; i < shown; ++i)
    {
        const int r = scrollRow + i;
        const auto& interval = rows[static_cast<std::size_t> (r)];
        auto label = cellBounds (r, -1);
        if (r == selectedRow || r == hoverRow)
        {
            g.setColour (colours::text.withAlpha (r == selectedRow ? 0.10f : 0.05f));
            g.fillRect (label.withRight (tableArea.getRight()));
        }
        auto text = label.reduced (4, 0);
        const int limit = interval.interval.ratio.primeLimit();
        g.setColour (limit >= 11 ? kUndecimal : limit == 7 ? kSeptimal : colours::text);
        g.setFont (font (12.5f));
        g.drawFittedText (utf8 (interval.interval.name), text.removeFromLeft (text.getWidth() - 96), juce::Justification::centredLeft, 1, 0.75f);
        g.setColour (colours::textDim);
        g.drawText (utf8 (interval.interval.ratio.toString()), text.removeFromLeft (52), juce::Justification::centredRight);
        g.drawText (juce::String (interval.justCents, 1), text, juce::Justification::centredRight);

        for (int c = 0; c < static_cast<int> (columns.size()); ++c)
        {
            const auto b = cellBounds (r, c);
            if (b.getRight() > tableArea.getRight())
                break;
            const auto& a = reports[static_cast<std::size_t> (c)].intervals[static_cast<std::size_t> (r)];
            const auto colour = errorColour (std::abs (a.errorCents));
            g.setColour (colour.withAlpha (0.16f + 0.5f * static_cast<float> (juce::jmin (1.0, a.relativeError * 2.0))));
            g.fillRect (b.reduced (2, 1));
            if (r == selectedRow && c == selectedColumn)
            {
                g.setColour (colours::text);
                g.drawRect (b.reduced (1, 0), 1);
            }
            g.setColour (colours::text);
            g.setFont (font (12.0f));
            g.drawText (signedCents (a.errorCents), b, juce::Justification::centred);
        }
    }

    // Scroll hint.
    if (static_cast<int> (rows.size()) > visibleRows())
    {
        g.setColour (colours::textDim);
        g.setFont (font (11.0f));
        const auto last = cellBounds (scrollRow + visibleRows(), -1);
        g.drawText (juce::String::fromUTF8 ("molette : ") + juce::String (scrollRow + 1) + "-" + juce::String (scrollRow + shown) + " / "
                        + juce::String (rows.size()),
                    last.withHeight (12).translated (4, -2), juce::Justification::centredLeft);
    }

    // Footer: summary rows.
    const int footerY = tableArea.getBottom() - rh * kFooterRows;
    g.setColour (colours::dim);
    g.drawHorizontalLine (footerY - 2, static_cast<float> (tableArea.getX()), static_cast<float> (tableArea.getRight()));
    const char* titles[kFooterRows] = { "Écart moyen", "Écart max", "Cohérence (limite impaire)", "Commas tempérés" };
    for (int f = 0; f < kFooterRows; ++f)
    {
        const juce::Rectangle<int> label (tableArea.getX(), footerY + f * rh, labelW, rh);
        g.setColour (colours::textDim);
        g.setFont (font (12.0f, true));
        g.drawText (juce::String::fromUTF8 (titles[f]), label.reduced (4, 0), juce::Justification::centredLeft);
        for (int c = 0; c < static_cast<int> (columns.size()); ++c)
        {
            const auto colB = cellBounds (-1, c);
            if (colB.getRight() > tableArea.getRight())
                break;
            const juce::Rectangle<int> b (colB.getX(), label.getY(), colB.getWidth(), rh);
            const auto& rep = reports[static_cast<std::size_t> (c)];
            juce::String text;
            juce::Colour colour = colours::text;
            switch (f)
            {
                case 0: text = juce::String (rep.meanError, 1); colour = errorColour (rep.meanError); break;
                case 1: text = juce::String (rep.maxError, 1); colour = errorColour (rep.maxError); break;
                case 2: text = rep.consistency > 0 ? juce::String (rep.consistency) : juce::String ("-"); break;
                default: text = rep.equal ? juce::String (rep.temperedCommas.size()) : juce::String ("-"); break;
            }
            g.setColour (colour);
            g.setFont (font (12.0f));
            g.drawText (text, b, juce::Justification::centred);
        }
    }
}

void TemperamentWidget::paintDetails (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (detailArea.toFloat(), 6.0f);
    if (reports.empty() || selectedColumn < 0 || selectedColumn >= static_cast<int> (reports.size()))
        return;
    const auto& rep = reports[static_cast<std::size_t> (selectedColumn)];
    auto area = detailArea.reduced (10, 8);
    area.removeFromBottom (30); // "Utiliser" button

    auto line = [&] (const juce::String& text, juce::Colour colour, float size = 13.0f, bool bold = false, int lines = 1)
    {
        if (area.getHeight() < 14)
            return;
        g.setColour (colour);
        g.setFont (font (size, bold));
        const int h = static_cast<int> (size + 4.0f) * lines;
        g.drawFittedText (text, area.removeFromTop (h), juce::Justification::topLeft, lines, 0.85f);
    };

    line (tuningLabel (columns[static_cast<std::size_t> (selectedColumn)])
              + (selectedColumn == 0 ? juce::String::fromUTF8 (" (tempérament courant)") : juce::String()),
          selectedColumn == 0 ? colours::secondary : colours::accent, 16.0f, true);
    line (juce::String::fromUTF8 ("Pas : ") + juce::String (rep.stepCents, 2) + " c" + (rep.equal ? "" : " en moyenne")
              + juce::String::fromUTF8 ("   ·   limite ") + juce::String (rep.primeLimit),
          colours::textDim);
    line (juce::String::fromUTF8 ("Écart moyen ") + cents (rep.meanError) + juce::String::fromUTF8 ("  (")
              + juce::String (juce::roundToInt (rep.meanRelativeError * 100.0)) + juce::String::fromUTF8 (" % d'un pas), max ")
              + cents (rep.maxError),
          colours::text);
    if (const auto* best = rep.best())
        line (juce::String::fromUTF8 ("Meilleur : ") + utf8 (best->interval.name) + " " + utf8 (best->interval.ratio.toString()) + " ("
                  + signedCents (best->errorCents) + " c)",
              kGood, 12.5f);
    if (const auto* worst = rep.worst())
        line (juce::String::fromUTF8 ("Pire : ") + utf8 (worst->interval.name) + " " + utf8 (worst->interval.ratio.toString()) + " ("
                  + signedCents (worst->errorCents) + " c)",
              errorColour (std::abs (worst->errorCents)), 12.5f);

    if (selectedRow >= 0 && selectedRow < static_cast<int> (rep.intervals.size()))
    {
        area.removeFromTop (4);
        const auto& a = rep.intervals[static_cast<std::size_t> (selectedRow)];
        line (utf8 (a.interval.name) + " " + utf8 (a.interval.ratio.toString()) + " = " + cents (a.justCents) + juce::String::fromUTF8 (" ; ici ")
                  + juce::String (a.steps) + juce::String::fromUTF8 (" pas = ") + cents (a.temperedCents) + " (" + signedCents (a.errorCents)
                  + " c, " + juce::String (juce::roundToInt (a.relativeError * 100.0)) + juce::String::fromUTF8 (" % d'un pas)"),
              colours::text, 12.5f, false, 2);
    }

    area.removeFromTop (6);
    if (rep.equal && rep.consistency > 0)
    {
        line (juce::String::fromUTF8 ("Cohérent jusqu'à la limite impaire ") + juce::String (rep.consistency)
                  + juce::String::fromUTF8 (" : les meilleures approximations s'additionnent (5/4 × 6/5 = 3/2 tombe juste)"),
              colours::textDim, 12.0f, false, 2);
        area.removeFromTop (4);
        line (rep.temperedCommas.empty() ? juce::String::fromUTF8 ("Aucun comma connu de cette limite n'est tempéré")
                                         : juce::String::fromUTF8 ("Commas tempérés (ils valent 0 pas) :"),
              colours::text, 13.0f, true);
        for (std::size_t i = 0; i < rep.temperedCommas.size(); ++i)
        {
            const auto& c = rep.temperedCommas[i];
            const int need = c.meaning.empty() ? 17 : 32;
            if (area.getHeight() < need + 16 && i + 1 < rep.temperedCommas.size())
            {
                juce::StringArray rest;
                for (std::size_t j = i; j < rep.temperedCommas.size(); ++j)
                    rest.add (utf8 (rep.temperedCommas[j].ratio.toString()));
                line (juce::String::fromUTF8 ("et ") + rest.joinIntoString (", "), colours::accent, 12.0f, false, 2);
                break;
            }
            line (utf8 (c.name) + "  " + utf8 (c.ratio.toString()) + "  (" + cents (c.cents()) + ")", colours::accent, 12.5f);
            if (! c.meaning.empty())
                line ("   " + utf8 (c.meaning), colours::textDim, 11.0f);
        }
    }
    else if (! rep.equal)
    {
        line (juce::String::fromUTF8 ("Tempérament inégal : écarts mesurés depuis le degré 0 (do). Les autres degrés peuvent "
                                      "donner d'autres écarts."),
              colours::textDim, 12.0f, false, 3);
    }
}

void TemperamentWidget::paintChart (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (chartArea.toFloat(), 6.0f);
    auto plot = chartArea.reduced (40, 0).withTrimmedTop (22).withTrimmedBottom (18);

    g.setColour (colours::textDim);
    g.setFont (font (12.0f, true));
    g.drawText (juce::String::fromUTF8 ("Écart moyen de chaque N-TET (en % d'un pas) : les plus bas approchent le mieux la limite ")
                    + juce::String (primeLimit()),
                chartArea.reduced (10, 4).removeFromTop (16), juce::Justification::centredLeft);

    constexpr double kMaxPercent = 0.4;
    auto yOf = [&] (double rel) { return plot.getBottom() - static_cast<float> (juce::jmin (rel, kMaxPercent) / kMaxPercent) * plot.getHeight(); };

    // Grid: 10 %, 20 %, 30 %, and the 25 % of a division taken at random.
    g.setFont (font (10.5f));
    for (const double v : { 0.1, 0.2, 0.3 })
    {
        const float y = yOf (v);
        g.setColour (colours::dim.withAlpha (0.6f));
        g.drawHorizontalLine (juce::roundToInt (y), static_cast<float> (plot.getX()), static_cast<float> (plot.getRight()));
        g.setColour (colours::textDim);
        g.drawText (juce::String (juce::roundToInt (v * 100)) + " %", juce::Rectangle<float> (static_cast<float> (chartArea.getX()), y - 7.0f, 36.0f, 14.0f),
                    juce::Justification::centredRight);
    }
    {
        const float y = yOf (0.25);
        const float dashes[] = { 5.0f, 4.0f };
        g.setColour (colours::textDim.withAlpha (0.8f));
        g.drawDashedLine ({ static_cast<float> (plot.getX()), y, static_cast<float> (plot.getRight()), y }, dashes, 2, 1.0f);
        g.drawText (juce::String::fromUTF8 ("- - -  N pris au hasard ≈ 25 %"), chartArea.reduced (10, 4).removeFromTop (16).toFloat(),
                    juce::Justification::centredRight);
    }

    const int count = static_cast<int> (chartErrors.size());
    const float slot = static_cast<float> (plot.getWidth()) / static_cast<float> (juce::jmax (1, count));
    const int currentN = state.getTuning().isEqual() ? state.getDivisions() : 0;
    const int selectedN = selectedColumn >= 0 && selectedColumn < static_cast<int> (columns.size()) && columns[static_cast<std::size_t> (selectedColumn)].isEqual()
                            ? columns[static_cast<std::size_t> (selectedColumn)].divisions()
                            : 0;
    for (int i = 0; i < count; ++i)
    {
        const int n = kChartMin + i;
        const double rel = chartErrors[static_cast<std::size_t> (i)];
        const bool isNotable = std::find (notable.begin(), notable.end(), n) != notable.end();
        const float x = plot.getX() + slot * static_cast<float> (i);
        const float top = yOf (rel);
        juce::Colour c = isNotable ? colours::accent : colours::dim.brighter (0.25f);
        if (n == hoverDivisions)
            c = c.brighter (0.4f);
        g.setColour (c);
        g.fillRect (juce::Rectangle<float> (x + slot * 0.15f, top, juce::jmax (1.0f, slot * 0.7f), plot.getBottom() - top));
        if (n == currentN || n == selectedN)
        {
            g.setColour (n == currentN ? colours::secondary : colours::text);
            g.drawRect (juce::Rectangle<float> (x + slot * 0.05f, top - 2.0f, slot * 0.9f, plot.getBottom() - top + 2.0f), 1.2f);
        }
        if (isNotable || n == currentN || n % 10 == 0)
        {
            g.setColour (isNotable ? colours::text : colours::textDim);
            g.setFont (font (10.5f, isNotable));
            g.drawText (juce::String (n), juce::Rectangle<float> (x - 8.0f, static_cast<float> (plot.getBottom()) + 2.0f, slot + 16.0f, 14.0f),
                        juce::Justification::centred);
        }
    }
}

//==============================================================================
// Treillis
//==============================================================================
int TemperamentWidget::tonicFifths() const
{
    const auto tonic = state.getKey().tonic();
    const int semis = ((juce::roundToInt (tonic.value() * 12.0 / tonic.divisions()) % 12) + 12) % 12;
    int fifths = (semis * 7) % 12;
    if (fifths > 6)
        fifths -= 12;
    return fifths;
}

int TemperamentWidget::tonicNote() const
{
    return state.getTuning().noteOf (state.getKey().tonic(), 4);
}

int TemperamentWidget::nearestNote (const ji::LatticePoint& p) const
{
    return tonicNote() + state.getTuning().stepsFromCents (p.ratio().cents());
}

juce::String TemperamentWidget::spelled (const ji::LatticePoint& p) const
{
    return utf8 (ji::spell (p, tonicFifths()));
}

juce::Point<float> TemperamentWidget::project (const ji::LatticePoint& p) const
{
    juce::Point<float> v;
    for (std::size_t a = 0; a < 5; ++a)
        v += axisVector (a) * static_cast<float> (p.e[a]);
    return latticeOrigin + v * unit;
}

const TemperamentWidget::PlacedChord* TemperamentWidget::focusChord() const
{
    if (focusIndex >= 0 && focusIndex < static_cast<int> (placed.size()))
        return &placed[static_cast<std::size_t> (focusIndex)];
    return nullptr;
}

void TemperamentWidget::rebuildLattice()
{
    placed.clear();
    focusIndex = -1;
    driftSummary.clear();
    const auto& tuning = state.getTuning();
    const int limit = primeLimit();
    const double tonicCents = tuning.centsFromMiddleC (tonicNote());

    auto rootFromTonic = [&] (int rootNote)
    {
        double c = std::fmod (tuning.centsFromMiddleC (rootNote) - tonicCents, 1200.0);
        if (c < 0.0)
            c += 1200.0;
        const auto options = ji::candidatesFor (c, limit, 60.0, 1);
        return options.empty() ? ji::LatticePoint {} : options.front();
    };

    auto placeOne = [&] (const std::vector<int>& notes, int rootNote, juce::String label)
    {
        if (notes.empty())
            return;
        PlacedChord pc;
        pc.chord = ji::interpretChord (tuning, notes, limit, rootNote);
        pc.root = rootFromTonic (pc.chord.rootNote);
        pc.label = label.toStdString();
        placed.push_back (std::move (pc));
        focusIndex = 0;
    };

    const auto& progression = state.getProgression();
    switch (sourceBox.getSelectedId())
    {
        case sourceActive:
        {
            const auto notes = state.getActiveNotes();
            int root = -1;
            juce::String label = juce::String::fromUTF8 ("Notes jouées");
            const auto recognised = state.getRecognisedChords();
            if (! recognised.empty())
            {
                root = rootNoteOf (tuning, notes, recognised.front().root());
                label = utf8 (recognised.front().symbol());
            }
            placeOne (notes, root, label);
            break;
        }
        case sourceKey:
        {
            std::vector<int> notes;
            for (const auto pc : state.getKey().pitchClasses().toVector())
            {
                int note = tuning.noteOf (pc, 4);
                if (note < tonicNote())
                    note += tuning.divisions();
                notes.push_back (note);
            }
            placeOne (notes, tonicNote(), juce::String::fromUTF8 ("Gamme"));
            break;
        }
        case sourceProgression:
        {
            std::vector<std::vector<int>> chords;
            std::vector<int> roots;
            std::vector<int> indices;
            for (int i = 0; i < static_cast<int> (progression.size()); ++i)
            {
                const auto& c = progression[static_cast<std::size_t> (i)];
                if (c.notes.empty())
                    continue;
                chords.push_back (c.notes);
                roots.push_back (rootNoteOf (tuning, c.notes, c.chord.root()));
                indices.push_back (i);
            }
            const auto drift = ji::progressionDrift (tuning, chords, roots, limit);
            if (drift.empty())
                break;
            const auto start = rootFromTonic (drift.front().chord.rootNote);
            for (std::size_t i = 0; i < drift.size(); ++i)
            {
                PlacedChord pc;
                pc.chord = drift[i].chord;
                pc.root = start + drift[i].root;
                pc.driftCents = drift[i].driftCents;
                pc.progressionIndex = indices[i];
                pc.label = chordLabel (progression[static_cast<std::size_t> (indices[i])]).toStdString();
                placed.push_back (std::move (pc));
                if (indices[i] == state.getSelectedChordIndex())
                    focusIndex = static_cast<int> (i);
            }
            if (focusIndex < 0)
                focusIndex = 0;

            // What the progression pumps.
            const auto& first = drift.front();
            const auto& last = drift.back();
            const double total = last.driftCents;
            if (std::abs (total) < 0.05)
                driftSummary = juce::String::fromUTF8 ("Pas de dérive : chaque accord retrouve ses notes justes.");
            else
            {
                driftSummary = juce::String::fromUTF8 ("Dérive à la fin : ") + signedCents (total) + " c";
                if (tuning.pitchClassOf (last.chord.rootNote) == tuning.pitchClassOf (first.chord.rootNote))
                {
                    const auto diff = last.root - first.root;
                    const auto ratio = diff.ratio();
                    const auto inverse = ji::Ratio::make (ratio.den, ratio.num).octaveReduced();
                    juce::String name;
                    for (const auto& c : ji::commas (13))
                        if (c.ratio.octaveReduced() == ratio || c.ratio.octaveReduced() == inverse || c.ratio == ji::Ratio::make (ratio.den * 2, ratio.num))
                            name = utf8 (c.name) + " " + utf8 (c.ratio.toString());
                    driftSummary = juce::String::fromUTF8 ("Retour sur ") + spelled (start + last.root) + " : "
                                 + juce::String (std::abs (total), 1) + (total < 0 ? juce::String::fromUTF8 (" c plus bas") : juce::String (" c plus haut"))
                                 + juce::String::fromUTF8 (" que le départ") + (name.isNotEmpty() ? " (" + name + ")" : juce::String());
                }
            }
            break;
        }
        default:
        {
            if (const auto* c = state.getSelectedChord())
                placeOne (c->notes, rootNoteOf (tuning, c->notes, c->chord.root()), chordLabel (*c));
            break;
        }
    }
    layoutLattice();
}

void TemperamentWidget::layoutLattice()
{
    nodes.clear();
    if (latticeArea.isEmpty())
        return;

    // Bounding box (lattice units) of what is placed, the tonic included.
    juce::Rectangle<float> box (-2.5f, -1.0f, 5.0f, 2.0f);
    auto unitPos = [] (const ji::LatticePoint& p)
    {
        juce::Point<float> v;
        for (std::size_t a = 0; a < 5; ++a)
            v += axisVector (a) * static_cast<float> (p.e[a]);
        return v;
    };
    for (const auto& pc : placed)
        for (const auto& p : pc.points())
            box = box.getUnion (juce::Rectangle<float> (unitPos (p), unitPos (p)).expanded (0.001f));
    box = box.expanded (1.1f, 0.85f);

    const auto area = latticeArea.toFloat().reduced (8.0f, 6.0f).withTrimmedBottom (16.0f); // legend under it
    unit = juce::jlimit (34.0f, 120.0f, juce::jmin (area.getWidth() / box.getWidth(), area.getHeight() / box.getHeight()));
    // Widen the box to fill the area at that unit, at most one more row of thirds.
    box = box.withSizeKeepingCentre (area.getWidth() / unit, juce::jmin (area.getHeight() / unit, box.getHeight() + 1.0f));
    latticeOrigin = area.getCentre() - box.getCentre() * unit;

    const float r = juce::jlimit (11.0f, 24.0f, unit * 0.24f);
    const auto visible = juce::Rectangle<float> (area.getX(), latticeOrigin.y + box.getY() * unit, area.getWidth(), box.getHeight() * unit)
                             .getIntersection (area)
                             .withTrimmedTop (r - 4.0f)
                             .withTrimmedBottom (r + 8.0f)
                             .reduced (r * 0.5f, 0.0f);
    auto addNode = [this, visible] (const ji::LatticePoint& p, bool ghost, bool always = false)
    {
        for (const auto& n : nodes)
            if (n.point == p)
                return;
        const auto c = project (p);
        if (! always && ! visible.contains (c))
            return;
        nodes.push_back ({ p, c, ghost });
    };

    // The 5-limit plane (3-limit: one row).
    const int limit = primeLimit();
    const int rowMin = limit >= 5 ? static_cast<int> (std::floor (-box.getBottom() / 0.866f)) : 0;
    const int rowMax = limit >= 5 ? static_cast<int> (std::ceil (-box.getY() / 0.866f)) : 0;
    for (int e5 = rowMin; e5 <= rowMax; ++e5)
    {
        const int from = static_cast<int> (std::floor (box.getX() - 0.5f * e5));
        const int to = static_cast<int> (std::ceil (box.getRight() - 0.5f * e5));
        for (int e3 = from; e3 <= to; ++e3)
        {
            ji::LatticePoint p;
            p.e[0] = e3;
            p.e[1] = e5;
            addNode (p, false);
        }
    }
    for (const auto& pc : placed)
        for (const auto& p : pc.points())
            addNode (p, false, true);

    // 7 / 11 / 13 neighbours of the focused chord.
    if (const auto* f = focusChord())
        for (const auto& p : f->points())
            for (std::size_t axis = 2; axis < 5; ++axis)
                if (ji::kLatticePrimes[axis] <= limit)
                    for (const int sign : { 1, -1 })
                        addNode (p + unitPoint (axis, sign), true);
}

const TemperamentWidget::Node* TemperamentWidget::nodeAt (juce::Point<float> pos) const
{
    const float r = juce::jlimit (11.0f, 24.0f, unit * 0.24f);
    const Node* best = nullptr;
    float bestD = r + 3.0f;
    for (const auto& n : nodes)
    {
        const float d = n.centre.getDistanceFrom (pos);
        if (d < bestD)
        {
            bestD = d;
            best = &n;
        }
    }
    return best;
}

void TemperamentWidget::paintLattice (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (latticeArea.toFloat(), 6.0f);
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (latticeArea);

    const float r = juce::jlimit (11.0f, 24.0f, unit * 0.24f);
    const int limit = primeLimit();
    auto contains = [] (const std::vector<ji::LatticePoint>& v, const ji::LatticePoint& p) { return std::find (v.begin(), v.end(), p) != v.end(); };

    // Grid edges of the 5-limit plane.
    g.setColour (colours::dim.withAlpha (0.7f));
    for (const auto& n : nodes)
    {
        if (n.ghost || n.point.e[2] != 0 || n.point.e[3] != 0 || n.point.e[4] != 0)
            continue;
        auto fifth = n.point;
        fifth.e[0] += 1;
        auto third = n.point;
        third.e[1] += 1;
        auto minorThird = n.point;
        minorThird.e[0] += 1;
        minorThird.e[1] -= 1;
        for (const auto& q : { fifth, third, minorThird })
            for (const auto& m : nodes)
                if (m.point == q)
                    g.drawLine ({ n.centre, m.centre }, 1.0f);
    }

    // Chords: hull, edges, root path.
    const auto* focus = focusChord();
    for (int pass = 0; pass < 2; ++pass)
        for (std::size_t i = 0; i < placed.size(); ++i)
        {
            const auto& pc = placed[i];
            const bool isFocus = &pc == focus;
            if ((pass == 1) != isFocus)
                continue;
            const auto pts = pc.points();
            std::vector<juce::Point<float>> screen;
            for (const auto& p : pts)
                screen.push_back (project (p));
            const auto hull = convexHull (screen);
            const auto colour = isFocus ? colours::accent : colours::textDim;
            if (hull.size() >= 3)
            {
                juce::Path path;
                path.startNewSubPath (hull.front());
                for (std::size_t h = 1; h < hull.size(); ++h)
                    path.lineTo (hull[h]);
                path.closeSubPath();
                g.setColour (colour.withAlpha (isFocus ? 0.20f : 0.07f));
                g.fillPath (path);
            }
            for (std::size_t a = 0; a < pts.size(); ++a)
                for (std::size_t b = a + 1; b < pts.size(); ++b)
                    if (simpleStep (pts[a] - pts[b]))
                    {
                        const auto d = pts[a] - pts[b];
                        const bool septimal = d.e[2] != 0, higher = d.e[3] != 0 || d.e[4] != 0;
                        g.setColour ((septimal ? kSeptimal : higher ? kUndecimal : colour).withAlpha (isFocus ? 0.95f : 0.35f));
                        g.drawLine ({ screen[a], screen[b] }, isFocus ? 3.0f : 1.6f);
                    }
        }

    if (placed.size() > 1)
    {
        for (std::size_t i = 1; i < placed.size(); ++i)
        {
            const auto a = project (placed[i - 1].root), b = project (placed[i].root);
            if (a == b)
                continue;
            juce::Path arrow;
            arrow.addArrow ({ a, b }, 1.6f, 9.0f, 9.0f);
            g.setColour (colours::secondary.withAlpha (0.75f));
            g.fillPath (arrow);
        }
    }

    // Nodes.
    for (const auto& n : nodes)
    {
        const bool inFocus = focus != nullptr && contains (focus->points(), n.point);
        bool inOther = false;
        for (const auto& pc : placed)
            if (&pc != focus && contains (pc.points(), n.point))
                inOther = true;
        const bool isRoot = focus != nullptr && n.point == focus->root;
        const bool hovered = hoverPoint && *hoverPoint == n.point;
        const int pl = n.point.primeLimit();
        const auto ring = pl >= 11 ? kUndecimal : pl == 7 ? kSeptimal : colours::dim.brighter (0.4f);
        auto b = juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (n.centre);
        if (n.ghost && ! inFocus)
            b = b.reduced (r * 0.2f);

        g.setColour (inFocus ? colours::accent : inOther ? colours::accent.withAlpha (0.25f) : colours::background.withAlpha (n.ghost ? 0.7f : 1.0f));
        g.fillEllipse (b);
        g.setColour (hovered ? colours::text : inFocus ? colours::accent.brighter (0.4f) : ring.withAlpha (n.ghost ? 0.6f : 1.0f));
        g.drawEllipse (b, isRoot ? 3.0f : hovered ? 2.0f : 1.2f);
        if (n.point == ji::LatticePoint {} && ! inFocus)
        {
            g.setColour (colours::secondary);
            g.drawEllipse (b.expanded (3.0f), 1.2f);
        }

        g.setColour (inFocus ? colours::background : (n.ghost ? colours::textDim : colours::text));
        g.setFont (font (juce::jlimit (10.0f, 15.0f, r * 0.62f), inFocus));
        g.drawFittedText (spelled (n.point), b.toNearestInt().reduced (1), juce::Justification::centred, 1, 0.6f);

        if (unit >= 46.0f || inFocus)
        {
            g.setColour (inFocus ? colours::text : colours::textDim.withAlpha (n.ghost ? 0.6f : 0.9f));
            g.setFont (font (10.0f));
            g.drawText (utf8 (n.point.ratio().toString()), juce::Rectangle<float> (n.centre.x - 30.0f, b.getBottom(), 60.0f, 12.0f),
                        juce::Justification::centred);
        }
        if (inFocus)
        {
            // Gap between the tempered note and its just pitch in the chord (as in the panel).
            double err = 0.0;
            for (const auto& jn : focus->chord.notes)
                if (focus->root + jn.point == n.point)
                    err = jn.errorCents;
            g.setColour (errorColour (std::abs (err)));
            g.setFont (font (10.5f, true));
            g.drawText (signedCents (err, 0), juce::Rectangle<float> (b.getRight() - 6.0f, b.getY() - 10.0f, 34.0f, 12.0f),
                        juce::Justification::centredLeft);
        }
    }

    // Legend.
    g.setFont (font (11.0f));
    auto legend = latticeArea.reduced (10, 6).removeFromBottom (14);
    g.setColour (colours::textDim);
    juce::String text = juce::String::fromUTF8 ("→ quintes (3/2)   ↗ tierces majeures (5/4)   ↘ tierces mineures (6/5)");
    if (limit >= 7)
        text << juce::String::fromUTF8 ("   ↖ 7/4");
    if (limit >= 11)
        text << juce::String::fromUTF8 ("   ↗ 11/8 (court)");
    text << juce::String::fromUTF8 ("   ·   ⁻ ⁺ = comma syntonique, ⁷ = 64/63");
    g.drawFittedText (text, legend, juce::Justification::centredLeft, 1, 0.7f);

    if (placed.empty())
    {
        g.setColour (colours::textDim);
        g.setFont (font (14.0f));
        const auto msg = sourceBox.getSelectedId() == sourceActive ? juce::String::fromUTF8 ("Jouez des notes ou cliquez sur le treillis")
                       : sourceBox.getSelectedId() == sourceProgression ? juce::String::fromUTF8 ("La progression est vide")
                                                                          : juce::String::fromUTF8 ("Sélectionnez un accord de la progression");
        g.drawText (msg, latticeArea.withHeight (30).translated (0, 8), juce::Justification::centred);
    }
}

void TemperamentWidget::paintChordPanel (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (chordPanelArea.toFloat(), 6.0f);
    auto area = chordPanelArea.reduced (10, 8);
    const auto* f = focusChord();

    auto line = [&] (const juce::String& text, juce::Colour colour, float size = 13.0f, bool bold = false, int lines = 1)
    {
        if (area.getHeight() < 14)
            return;
        g.setColour (colour);
        g.setFont (font (size, bold));
        g.drawFittedText (text, area.removeFromTop (static_cast<int> (size + 4.0f) * lines), juce::Justification::topLeft, lines, 0.85f);
    };

    if (f == nullptr)
    {
        line (juce::String::fromUTF8 ("Intonation juste"), colours::accent, 16.0f, true);
        line (juce::String::fromUTF8 ("Chaque nœud est une hauteur juste depuis la tonique : un pas à droite multiplie par 3/2, "
                                      "un pas en haut par 5/4. Un accord parfait majeur est un triangle pointe en haut, "
                                      "un mineur pointe en bas."),
              colours::textDim, 12.5f, false, 6);
        return;
    }

    const auto& tuning = state.getTuning();
    const auto& chord = f->chord;
    line (utf8 (f->label), colours::accent, 17.0f, true);
    line (juce::String::fromUTF8 ("Lecture juste, limite ") + juce::String (chord.primeLimit) + " (sur " + juce::String (primeLimit()) + ")",
          colours::textDim, 12.0f);
    area.removeFromTop (2);
    if (chord.otonal)
    {
        line (utf8 (chord.ratios), colours::text, 18.0f, true);
        line (juce::String::fromUTF8 ("harmoniques d'une même fondamentale (otonal)"), colours::textDim, 12.0f);
    }
    else
    {
        line (utf8 (chord.utonalRatios), colours::text, 16.0f, true);
        line (juce::String::fromUTF8 ("sous-harmoniques (utonal), soit ") + utf8 (chord.ratios), colours::textDim, 12.0f, false, 2);
    }

    // Virtual fundamental of the harmonic reading.
    if (! chord.harmonics.empty() && chord.harmonics.front() > 0)
    {
        const double low = tuning.frequencyOf (chord.rootNote) * chord.notes.front().ratio.value();
        const double f0 = low / static_cast<double> (chord.harmonics.front());
        if (f0 > 8.0)
        {
            const int nearest = tuning.nearestNote (f0);
            line (juce::String::fromUTF8 ("Fondamentale commune : ") + juce::String (f0, 1) + " Hz (" + utf8 (tuning.noteName (nearest)) + ")",
                  colours::textDim, 12.0f);
        }
    }
    area.removeFromTop (6);

    // Notes.
    const int colW = (area.getWidth() - 64) / 4;
    auto header = area.removeFromTop (17);
    g.setColour (colours::textDim);
    g.setFont (font (11.5f, true));
    g.drawText ("Note", header.removeFromLeft (64), juce::Justification::centredLeft);
    for (const char* h : { "Rapport", "Juste", "Tempéré", "Écart" })
        g.drawText (juce::String::fromUTF8 (h), header.removeFromLeft (colW), juce::Justification::centredRight);
    for (auto it = chord.notes.rbegin(); it != chord.notes.rend() && area.getHeight() >= 17; ++it)
    {
        const auto& n = *it;
        auto row = area.removeFromTop (17);
        g.setFont (font (12.5f, n.point == ji::LatticePoint {}));
        g.setColour (colours::text);
        g.drawText (spelled (f->root + n.point), row.removeFromLeft (64), juce::Justification::centredLeft);
        g.setColour (colours::text);
        g.drawText (utf8 (n.ratio.toString()), row.removeFromLeft (colW), juce::Justification::centredRight);
        g.setColour (colours::textDim);
        g.drawText (juce::String (n.justCents, 1), row.removeFromLeft (colW), juce::Justification::centredRight);
        g.drawText (juce::String (n.temperedCents, 1), row.removeFromLeft (colW), juce::Justification::centredRight);
        g.setColour (errorColour (std::abs (n.errorCents)));
        g.drawText (signedCents (n.errorCents), row.removeFromLeft (colW), juce::Justification::centredRight);
    }
    area.removeFromTop (6);
    line (juce::String::fromUTF8 ("Écart max : ") + cents (chord.maxError) + juce::String::fromUTF8 (" en ") + tuningLabel (tuning),
          errorColour (chord.maxError), 12.5f);

    if (driftSummary.isNotEmpty())
    {
        area.removeFromTop (6);
        line (driftSummary, colours::secondary, 12.5f, true, 3);
        line (juce::String::fromUTF8 ("Chaque accord garde les notes communes avec le précédent : en intonation juste, la tonique "
                                      "ne revient pas au même endroit. Un tempérament qui tempère ce comma (12, 19, 31-TET pour "
                                      "81/80) referme la boucle."),
              colours::textDim, 11.5f, false, 5);
    }
}

void TemperamentWidget::paintDriftStrip (juce::Graphics& g)
{
    driftBoxes.clear();
    if (driftArea.isEmpty())
        return;
    g.setColour (colours::panel);
    g.fillRoundedRectangle (driftArea.toFloat(), 6.0f);
    if (placed.empty())
        return;
    auto area = driftArea.reduced (8, 6);
    const int w = juce::jlimit (54, 110, area.getWidth() / juce::jmax (1, static_cast<int> (placed.size())));
    for (std::size_t i = 0; i < placed.size(); ++i)
    {
        const auto& pc = placed[i];
        auto b = area.removeFromLeft (w).reduced (3, 0);
        driftBoxes.push_back (b);
        const bool isFocus = static_cast<int> (i) == focusIndex;
        g.setColour (isFocus ? colours::accent.withAlpha (0.25f) : colours::background);
        g.fillRoundedRectangle (b.toFloat(), 5.0f);
        g.setColour (isFocus ? colours::accent : colours::dim);
        g.drawRoundedRectangle (b.toFloat(), 5.0f, 1.0f);
        g.setColour (colours::text);
        g.setFont (font (13.0f, true));
        g.drawFittedText (utf8 (pc.label), b.removeFromTop (22).reduced (3, 0), juce::Justification::centred, 1, 0.7f);
        g.setColour (colours::textDim);
        g.setFont (font (11.0f));
        g.drawFittedText (spelled (pc.root) + "  " + utf8 (pc.root.ratio().toString()), b.removeFromTop (16).reduced (2, 0), juce::Justification::centred, 1, 0.7f);
        g.setColour (std::abs (pc.driftCents) < 0.05 ? colours::textDim : colours::secondary);
        g.setFont (font (12.0f, true));
        g.drawText (signedCents (pc.driftCents) + " c", b, juce::Justification::centred);
    }
}

void TemperamentWidget::playJust (bool justIntonation)
{
    const auto& tuning = state.getTuning();
    if (sourceBox.getSelectedId() == sourceProgression && placed.size() > 1)
    {
        const double start = tuning.frequencyOf (placed.front().chord.rootNote);
        double firstRootCents = 0.0;
        for (std::size_t i = 0; i < placed.size(); ++i)
        {
            const auto& pc = placed[i];
            std::vector<double> hz;
            if (justIntonation)
            {
                // Root of this chord from the first root along the drift.
                const double tempered = tuning.centsFromMiddleC (pc.chord.rootNote) - tuning.centsFromMiddleC (placed.front().chord.rootNote);
                const double rootHz = start * std::pow (2.0, (tempered + pc.driftCents - firstRootCents) / 1200.0);
                for (const auto& n : pc.chord.notes)
                    hz.push_back (rootHz * n.ratio.value());
            }
            else
                for (const auto& n : pc.chord.notes)
                    hz.push_back (tuning.frequencyOf (n.note));
            playFrequencies (*this, hz, static_cast<double> (i) * 1.15, 1.1);
        }
        return;
    }
    if (const auto* f = focusChord())
    {
        std::vector<double> hz;
        const double rootHz = tuning.frequencyOf (f->chord.rootNote);
        for (const auto& n : f->chord.notes)
            hz.push_back (justIntonation ? rootHz * n.ratio.value() : tuning.frequencyOf (n.note));
        playFrequencies (*this, hz, 0.0, 1.5);
    }
}

//==============================================================================
void TemperamentWidget::resized()
{
    auto area = getLocalBounds().reduced (10, 6);
    auto top = area.removeFromTop (kTopBarHeight).reduced (0, 3);

    compareButton.setBounds (top.removeFromLeft (92));
    latticeButton.setBounds (top.removeFromLeft (112));
    top.removeFromLeft (10);
    limitBox.setBounds (top.removeFromLeft (180));
    top.removeFromLeft (8);
    soundBox.setBounds (top.removeFromRight (130));
    top.removeFromRight (8);
    if (latticeMode())
    {
        sourceBox.setBounds (top.removeFromLeft (190));
        top.removeFromLeft (8);
        for (auto* b : { &justButton, &temperedButton, &bothButton })
        {
            const int w = juce::GlyphArrangement::getStringWidthInt (juce::Font (font (14.0f)), b->getButtonText()) + 20;
            b->setBounds (top.removeFromLeft (juce::jmin (w, juce::jmax (0, top.getWidth()))));
            top.removeFromLeft (4);
        }
    }

    area.removeFromTop (6);
    area.removeFromBottom (kStatusHeight);
    if (! latticeMode())
    {
        chartArea = area.removeFromBottom (kChartHeight);
        area.removeFromBottom (8);
        detailArea = area.removeFromRight (juce::jlimit (260, 360, area.getWidth() / 3));
        area.removeFromRight (10);
        tableArea = area.reduced (4, 2);
        useButton.setBounds (detailArea.reduced (10, 8).removeFromBottom (26).removeFromLeft (200));
        useButton.setButtonText (selectedColumn > 0 ? juce::String::fromUTF8 ("Utiliser ") + tuningLabel (columns[static_cast<std::size_t> (selectedColumn)])
                                                    : juce::String::fromUTF8 ("Tempérament courant"));
        useButton.setEnabled (selectedColumn > 0);
        const int total = reports.empty() ? 0 : static_cast<int> (reports.front().intervals.size());
        scrollRow = juce::jlimit (0, juce::jmax (0, total - visibleRows()), scrollRow);
    }
    else
    {
        driftArea = sourceBox.getSelectedId() == sourceProgression ? area.removeFromBottom (kDriftHeight) : juce::Rectangle<int>();
        if (! driftArea.isEmpty())
            area.removeFromBottom (8);
        chordPanelArea = area.removeFromRight (juce::jlimit (250, 330, area.getWidth() / 3));
        area.removeFromRight (10);
        const bool sizeChanged = latticeArea != area;
        latticeArea = area;
        if (sizeChanged || nodes.empty())
            layoutLattice();
    }
}

void TemperamentWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    if (latticeMode())
    {
        paintLattice (g);
        paintChordPanel (g);
        paintDriftStrip (g);
    }
    else
    {
        paintTable (g);
        paintDetails (g);
        paintChart (g);
    }

    auto status = getLocalBounds().reduced (12, 4).removeFromBottom (kStatusHeight);
    g.setColour (colours::textDim);
    g.setFont (font (12.0f));
    g.drawFittedText (statusText.isNotEmpty() ? statusText
                      : latticeMode()        ? juce::String::fromUTF8 ("Clic sur un nœud : ajoute / retire la note (notes jouées)")
                                             : juce::String::fromUTF8 ("Clic sur une case : intervalle juste puis tempéré ; clic sur un en-tête : détails ; "
                                                                       "graphique : clic = ajouter, double-clic = utiliser"),
                      status, juce::Justification::centredLeft, 1, 0.8f);
}

//==============================================================================
void TemperamentWidget::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    if (latticeMode())
    {
        for (std::size_t i = 0; i < driftBoxes.size(); ++i)
            if (driftBoxes[i].contains (pos) && i < placed.size())
            {
                state.setSelectedChordIndex (placed[i].progressionIndex);
                return;
            }
        if (const auto* n = nodeAt (e.position))
        {
            const int note = nearestNote (n->point);
            if (sourceBox.getSelectedId() != sourceActive)
            {
                sourceBox.setSelectedId (sourceActive, juce::dontSendNotification);
                state.setManualNotes ({ note });
            }
            else
                state.toggleManualNote (note);
            const double hz = state.getTuning().frequencyOf (tonicNote()) * n->point.ratio().value();
            playFrequencies (*this, { hz }, 0.0, 0.8);
            rebuildLattice();
            resized();
            repaint();
        }
        return;
    }

    if (tableArea.contains (pos))
    {
        const int col = columnAt (pos.x);
        const int row = rowAt (pos.y);
        if (col >= 0)
            selectedColumn = col;
        if (row >= 0)
        {
            selectedRow = row;
            if (col >= 0)
                playInterval (reports[static_cast<std::size_t> (col)].intervals[static_cast<std::size_t> (row)], columns[static_cast<std::size_t> (col)]);
        }
        resized();
        repaint();
        return;
    }

    if (const int n = chartDivisionAt (pos); n > 0)
    {
        const auto t = theory::Tuning::equal (n);
        auto it = std::find (columns.begin(), columns.end(), t);
        if (it == columns.end())
        {
            extraDivisions = n;
            rebuildComparison();
            it = std::find (columns.begin(), columns.end(), t);
        }
        selectedColumn = static_cast<int> (it - columns.begin());
        resized();
        repaint();
    }
}

void TemperamentWidget::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (! latticeMode())
        if (const int n = chartDivisionAt (e.getPosition()); n > 0)
            state.setTuning (theory::Tuning::equal (n).withConcertA (state.getTuning().concertA()));
}

void TemperamentWidget::mouseMove (const juce::MouseEvent& e)
{
    const auto pos = e.getPosition();
    juce::String text;
    if (latticeMode())
    {
        const auto* n = nodeAt (e.position);
        std::optional<ji::LatticePoint> p;
        if (n != nullptr)
        {
            p = n->point;
            const auto& tuning = state.getTuning();
            const auto ratio = n->point.ratio();
            const double just = ratio.cents();
            const int steps = tuning.stepsFromCents (just);
            const double tempered = tuning.intervalCents (steps);
            const auto name = ji::intervalName (ratio);
            text = spelled (n->point) + "  " + utf8 (ratio.toString()) + (name.empty() ? juce::String() : " (" + utf8 (name) + ")") + "  = "
                 + cents (just) + juce::String::fromUTF8 (" au-dessus de la tonique ; ") + tuningLabel (tuning) + " : " + juce::String (steps)
                 + juce::String::fromUTF8 (" pas = ") + cents (tempered) + " (" + signedCents (tempered - just) + " c)";
        }
        if (p != hoverPoint)
        {
            hoverPoint = p;
            repaint (latticeArea);
        }
    }
    else
    {
        int row = -1, col = -1, div = 0;
        if (tableArea.contains (pos))
        {
            col = columnAt (pos.x);
            row = rowAt (pos.y);
            if (row >= 0 && col >= 0)
            {
                const auto& a = reports[static_cast<std::size_t> (col)].intervals[static_cast<std::size_t> (row)];
                text = utf8 (a.interval.name) + " " + utf8 (a.interval.ratio.toString()) + " (" + cents (a.justCents) + ") en "
                     + tuningLabel (columns[static_cast<std::size_t> (col)]) + " : " + juce::String (a.steps) + juce::String::fromUTF8 (" pas = ")
                     + cents (a.temperedCents) + juce::String::fromUTF8 (", écart ") + signedCents (a.errorCents) + " c";
            }
        }
        else if ((div = chartDivisionAt (pos)) > 0)
        {
            const double rel = chartErrors[static_cast<std::size_t> (div - kChartMin)];
            text = juce::String (div) + juce::String::fromUTF8 ("-TET : écart moyen ") + juce::String (rel * 1200.0 / div, 1)
                 + juce::String::fromUTF8 (" c (") + juce::String (juce::roundToInt (rel * 100.0)) + juce::String::fromUTF8 (" % d'un pas de ")
                 + juce::String (1200.0 / div, 1) + " c)";
        }
        if (row != hoverRow || col != hoverColumn || div != hoverDivisions)
        {
            hoverRow = row;
            hoverColumn = col;
            hoverDivisions = div;
            repaint();
        }
    }
    if (text != statusText)
    {
        statusText = text;
        repaint();
    }
}

void TemperamentWidget::mouseExit (const juce::MouseEvent&)
{
    hoverPoint.reset();
    hoverRow = hoverColumn = -1;
    hoverDivisions = 0;
    statusText.clear();
    repaint();
}

void TemperamentWidget::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (latticeMode() || ! tableArea.contains (e.getPosition()) || reports.empty())
        return;
    const int total = static_cast<int> (reports.front().intervals.size());
    const int step = wheel.deltaY < 0 ? 2 : -2;
    scrollRow = juce::jlimit (0, juce::jmax (0, total - visibleRows()), scrollRow + step);
    repaint();
}

} // namespace mbox
