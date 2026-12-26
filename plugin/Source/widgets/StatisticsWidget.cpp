#include "StatisticsWidget.h"
#include "WidgetRegistry.h"

#include "TonalMapComponent.h"
#include "TonalMapWidget.h"

#include <cmath>
#include <numeric>

namespace mbox
{

namespace
{
    using theory::RootMotion;

    const juce::Colour inKeyColour  { 0xff4fc3f7 };
    const juce::Colour outKeyColour { 0xffffb74d };
    const juce::Colour strongColour { 0xff4fc3f7 };
    const juce::Colour superColour  { 0xff81c784 };
    const juce::Colour weakColour   { 0xffffb74d };
    const juce::Colour otherColour  { 0xff8a8f99 };
    const juce::Colour cardColour   { 0xff1d2027 };

    enum SourceId { sourceAll = 1, sourceChords, sourceMelody, sourceBass };
    enum LineId { lineMelody = 1, lineBass };

    juce::String u (const char* s) { return juce::String::fromUTF8 (s); }

    juce::String percent (double part, double total)
    {
        return total > 0.0 ? juce::String (juce::roundToInt (100.0 * part / total)) + " %" : juce::String ("0 %");
    }

    const char* kIntervalShort[] = { "uni", "2m", "2M", "3m", "3M", "4", "4+", "5", "6m", "6M", "7m", "7M", "8" };
    const char* kIntervalLong[] = { "unisson", "seconde mineure", "seconde majeure", "tierce mineure", "tierce majeure",
                                    "quarte", "triton", "quinte", "sixte mineure", "sixte majeure",
                                    "septi\xc3\xa8me mineure", "septi\xc3\xa8me majeure", "octave" };

    /** Name of an interval of `steps` steps (absolute) of an N-step octave, closest 12-TET name. */
    juce::String intervalName (int steps, int divisions, bool shortName)
    {
        const int octaves = steps / divisions;
        const int rest = steps % divisions;
        const double cents = 1200.0 * rest / divisions;
        const int semis = juce::roundToInt (cents / 100.0);
        juce::String name = loc ((shortName ? kIntervalShort : kIntervalLong)[juce::jlimit (0, 12, semis)]);
        if (octaves > 0 && semis == 0 && rest == 0)
            name = octaves == 1 ? (shortName ? juce::String ("8") : loc ("octave")) : juce::String (octaves) + (shortName ? loc (" 8ves") : loc (" octaves", octaves));
        else if (octaves > 0)
            name = shortName ? name + "+8" : name + loc (" + octave");
        if (! shortName && divisions != 12 && std::abs (cents - semis * 100.0) > 1.0)
            name = u ("\xe2\x89\x88 ") + name + " (" + juce::String (juce::roundToInt (cents)) + " c)";
        return name;
    }

    /** "montant(e)" / "descendant(e)": unisson and triton are masculine. */
    juce::String direction (int steps, int divisions)
    {
        const int semis = juce::roundToInt (12.0 * (std::abs (steps) % divisions) / divisions);
        const bool masculine = (semis == 0 && std::abs (steps) < divisions) || semis == 6;
        return juce::String::fromUTF8 (steps > 0 ? (masculine ? tr (" montant") : tr (" montante")) : (masculine ? tr (" descendant") : tr (" descendante")));
    }

    /** Pitch class label short enough for a bar: the name, without a cents offset when it is small. */
    juce::String barLabel (const std::string& name)
    {
        const auto s = u (name.c_str());
        const int sign = juce::jmax (s.lastIndexOfChar ('+'), s.lastIndexOfChar ('-'));
        if (sign <= 0)
            return s;
        const int cents = std::abs (s.substring (sign).getIntValue());
        return cents <= 20 ? s.substring (0, sign) : juce::String();
    }

    const char* kOriginNames[] = { "diatoniques", "secondaires", "emprunts", "chromatiques", "6/4 de cadence" };
    const char* kInversionNames[] = { "fondamental", "1er renv.", "2e renv.", "3e renv." };
    const char* kFunctionShort[] = { "T", "SD", "D" };

    juce::Colour motionColour (RootMotion m)
    {
        switch (theory::rootMotionStrength (m))
        {
            case 0:  return strongColour;
            case 1:  return superColour;
            case 2:  return weakColour;
            default: return otherColour;
        }
    }

    juce::String beatsText (double beats)
    {
        if (std::abs (beats - std::round (beats)) < 1e-6)
            return juce::String (juce::roundToInt (beats));
        return juce::String (beats, 1);
    }

    juce::String successionText (const theory::Succession& s)
    {
        juce::String t;
        for (const auto& n : s.numerals)
            t += (t.isEmpty() ? juce::String() : u (" \xe2\x86\x92 ")) + u (n.c_str());
        return t;
    }
} // namespace

StatisticsWidget::StatisticsWidget (AppState& s) : Widget (s)
{
    title.setText (loc ("Statistiques du morceau"), juce::dontSendNotification);
    title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (title);

    summary.setFont (juce::FontOptions (12.0f));
    summary.setColour (juce::Label::textColourId, colours::textDim);
    addAndMakeVisible (summary);

    pitchSource.addItem (loc ("Hauteurs : tout"), sourceAll);
    pitchSource.addItem (loc ("Hauteurs : accords"), sourceChords);
    pitchSource.addItem (loc ("Hauteurs : mélodie"), sourceMelody);
    pitchSource.addItem (loc ("Hauteurs : basse"), sourceBass);
    pitchSource.setSelectedId (sourceAll, juce::dontSendNotification);
    pitchSource.setTooltip (loc ("Quelles notes compter dans l'histogramme des hauteurs (pondérées par leur durée)"));
    pitchSource.onChange = [this] { repaint(); };
    addAndMakeVisible (pitchSource);

    lineVoice.addItem (loc ("Intervalles : mélodie"), lineMelody);
    lineVoice.addItem (loc ("Intervalles : basse"), lineBass);
    lineVoice.setSelectedId (lineMelody, juce::dontSendNotification);
    lineVoice.setTooltip (loc ("Ligne dont on compte les intervalles mélodiques. Sans ligne écrite à la main : la voix supérieure (ou la plus grave) des "
                                  "accords"));
    lineVoice.onChange = [this] { repaint(); };
    addAndMakeVisible (lineVoice);

    fifthsOrder.setColour (juce::ToggleButton::textColourId, colours::text);
    fifthsOrder.setTooltip (loc ("Classer les hauteurs le long du cercle des quintes (les notes d'une gamme diatonique se suivent)"));
    fifthsOrder.onClick = [this] { repaint(); };
    addAndMakeVisible (fifthsOrder);

    recompute();
}

void StatisticsWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & (AppState::progressionChanged | AppState::tuningChanged | AppState::keyChanged
                    | AppState::linesChanged | AppState::notationChanged)) != 0)
        recompute();
}

void StatisticsWidget::recompute()
{
    const auto& progression = state.getProgression();
    const int n = state.getDivisions();

    theory::PieceInput in;
    in.divisions = n;
    in.home = TonalMapWidget::keyFromScale (state.getKey());

    std::vector<double> starts { 0.0 };
    for (const auto& pc : progression)
    {
        in.chords.push_back ({ pc.chord, pc.notes, pc.beats() });
        starts.push_back (starts.back() + pc.beats());
    }

    const auto readLine = [&] (const GeneratedLineSettings& settings, WrittenVoice voice)
    {
        std::vector<theory::StatsNote> notes;
        if (! settings.enabled || ! settings.written)
            return notes;
        for (const auto& w : state.getWrittenLine (voice))
            if (w.chordIndex >= 0 && w.chordIndex < static_cast<int> (progression.size()))
                notes.push_back ({ w.note, starts[static_cast<std::size_t> (w.chordIndex)] + w.start / double (WrittenNote::kTicksPerBeat),
                                   w.length / double (WrittenNote::kTicksPerBeat) });
        return notes;
    };
    in.melody = readLine (state.getCounterLine(), WrittenVoice::melody);
    in.bass = readLine (state.getBassLine(), WrittenVoice::bass);

    stats = theory::computePieceStatistics (in);
    hasPiece = ! progression.empty();

    const int fifth = theory::edo::fifth (n);
    fifthsOrder.setEnabled (std::gcd (fifth, n) == 1);

    if (hasPiece)
    {
        const int bars = juce::roundToInt (std::ceil (stats.totalBeats / 4.0));
        juce::String text = juce::String (progression.size()) + (i18n::isPlural (progression.size()) ? loc (" accords · ", progression.size()) : loc (" accord · "))
                          + juce::String (bars) + (i18n::isPlural (bars) ? loc (" mesures · ", bars) : loc (" mesure · "))
                          + keyDisplayName (in.home)
                          + loc (" · mélodie : ") + (stats.melodyFromChords ? loc ("voix supérieure des accords") : loc ("écrite"))
                          + loc (" · basse : ") + (stats.bassFromChords ? loc ("basse des accords") : loc ("écrite"));
        if (n != 12)
            text += u (" · ") + juce::String (n) + "-TET";
        summary.setText (text, juce::dontSendNotification);
    }
    else
        summary.setText ({}, juce::dontSendNotification);

    repaint();
}

std::vector<juce::String> StatisticsWidget::habits() const
{
    std::vector<juce::String> out;
    const int n = stats.divisions;

    // Melody: conjunct or disjunct.
    const auto& mi = stats.melodyIntervals;
    if (mi.total >= 3)
    {
        const double moving = mi.steps + mi.leaps;
        juce::String t = (stats.melodyFromChords ? loc ("Voix supérieure : ") : loc ("Mélodie : "));
        t += percent (mi.steps, mi.total) + loc (" de mouvements conjoints, ") + percent (mi.leaps, mi.total) + loc (" de sauts");
        if (mi.repeated > 0)
            t += ", " + percent (mi.repeated, mi.total) + loc (" de notes répétées");
        if (mi.largest != 0)
            t += loc (" ; plus grand saut : ") + intervalName (std::abs (mi.largest), n, false) + direction (mi.largest, n);
        if (moving > 0 && mi.leaps > mi.steps)
            t += loc (". Ligne plutôt disjointe.");
        else if (moving > 0 && mi.steps >= 3 * juce::jmax (1, mi.leaps))
            t += loc (". Ligne très conjointe.");
        else
            t += ".";
        out.push_back (t);
    }

    // Favourite succession.
    if (! stats.pairs.empty() && stats.pairs.front().count >= 2)
    {
        const auto& p = stats.pairs.front();
        juce::String t = loc ("Enchaînement favori : ") + successionText (p) + " (" + juce::String (p.count) + loc (" fois)", p.count);
        if (! stats.triples.empty() && stats.triples.front().count >= 2)
            t += loc (", formule favorite : ") + successionText (stats.triples.front()) + " (" + juce::String (stats.triples.front().count) + loc (" fois)", stats.triples.front().count);
        out.push_back (t + ".");
    }

    // Root motions.
    if (stats.motionCount >= 2)
    {
        std::size_t best = 0;
        std::array<int, 4> byClass {};
        for (std::size_t i = 0; i < stats.rootMotions.size(); ++i)
        {
            if (stats.rootMotions[i] > stats.rootMotions[best])
                best = i;
            byClass[static_cast<std::size_t> (theory::rootMotionStrength (static_cast<RootMotion> (i)))] += stats.rootMotions[i];
        }
        const double total = stats.motionCount;
        out.push_back (loc ("Les fondamentales vont surtout par ") + u (theory::rootMotionName (static_cast<RootMotion> (best)))
                       + " (" + percent (stats.rootMotions[best], total) + loc (") ; mouvements forts ") + percent (byClass[0], total)
                       + loc (", superforts ") + percent (byClass[1], total) + loc (", faibles ") + percent (byClass[2], total) + ".");
    }

    // Pitches: the most present note, chromaticism.
    const auto all = stats.allPitches();
    const double total = std::accumulate (all.begin(), all.end(), 0.0);
    if (total > 0.0)
    {
        const auto& key = state.getKey();
        const auto top = static_cast<int> (std::max_element (all.begin(), all.end()) - all.begin());
        double outside = 0.0;
        for (int pc = 0; pc < n; ++pc)
            if (! key.contains (theory::PitchClass (pc, n)))
                outside += all[static_cast<std::size_t> (pc)];
        const bool flats = TonalMapWidget::keyFromScale (key).prefersFlats();
        out.push_back (loc ("Note la plus présente : ") + u (theory::PitchClass (top, n).name (flats).c_str())
                       + " (" + percent (all[static_cast<std::size_t> (top)], total) + loc (" du temps) ; ")
                       + percent (outside, total) + loc (" du temps hors de la gamme")
                       + (outside / total > 0.2 ? loc (", écriture chromatique.") : u (".")));
    }
    return out;
}

// -- Layout & painting ------------------------------------------------------------------

void StatisticsWidget::resized()
{
    auto area = getLocalBounds().reduced (10);
    auto header = area.removeFromTop (26);
    title.setBounds (header.removeFromLeft (200));
    fifthsOrder.setBounds (header.removeFromRight (140));
    header.removeFromRight (6);
    lineVoice.setBounds (header.removeFromRight (170));
    header.removeFromRight (6);
    pitchSource.setBounds (header.removeFromRight (170));

    summary.setBounds (area.removeFromTop (20));
    area.removeFromTop (4);
    habitsArea = area.removeFromTop (78);
    area.removeFromTop (8);
    gridArea = area;
}

juce::Rectangle<float> StatisticsWidget::card (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& heading,
                                               const juce::String& subtitle)
{
    g.setColour (cardColour);
    g.fillRoundedRectangle (r, 6.0f);
    auto inner = r.reduced (10.0f, 8.0f);
    auto head = inner.removeFromTop (18.0f);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (heading, head, juce::Justification::centredLeft);
    if (subtitle.isNotEmpty())
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (subtitle, head.withTrimmedLeft (juce::GlyphArrangement::getStringWidth (juce::FontOptions (13.0f, juce::Font::bold), heading) + 10.0f),
                    juce::Justification::centredLeft);
    }
    inner.removeFromTop (4.0f);
    return inner;
}

void StatisticsWidget::addRegion (juce::Rectangle<float> area, juce::String tooltip, std::vector<int> chords)
{
    regions.push_back ({ area, std::move (tooltip), std::move (chords) });
}

int StatisticsWidget::regionAt (juce::Point<float> p) const
{
    for (std::size_t i = 0; i < regions.size(); ++i)
        if (regions[i].area.contains (p))
            return static_cast<int> (i);
    return -1;
}

void StatisticsWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    regions.clear();

    if (! hasPiece)
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (14.0f));
        g.drawFittedText (loc ("Écrivez une progression dans l'onglet Composition (ou importez un morceau) :\nses statistiques apparaîtront ici (hauteurs, "
                                  "intervalles, enchaînements d'accords)."),
                          getLocalBounds().reduced (40), juce::Justification::centred, 3);
        return;
    }

    // Habits.
    {
        auto r = habitsArea.toFloat();
        g.setColour (cardColour);
        g.fillRoundedRectangle (r, 6.0f);
        r = r.reduced (10.0f, 6.0f);
        g.setFont (juce::FontOptions (12.5f));
        const auto lines = habits();
        const float lineHeight = lines.empty() ? 16.0f : juce::jmin (17.0f, r.getHeight() / static_cast<float> (lines.size()));
        for (const auto& line : lines)
        {
            auto row = r.removeFromTop (lineHeight);
            g.setColour (colours::secondary);
            g.fillEllipse (row.getX(), row.getCentreY() - 2.5f, 5.0f, 5.0f);
            g.setColour (colours::text);
            g.drawText (line, row.withTrimmedLeft (12.0f), juce::Justification::centredLeft, true);
        }
    }

    auto grid = gridArea.toFloat();
    const float gap = 8.0f;
    auto top = grid.removeFromTop ((grid.getHeight() - gap) / 2.0f);
    grid.removeFromTop (gap);
    auto bottom = grid;
    const float half = (top.getWidth() - gap) / 2.0f;

    paintPitches (g, top.removeFromLeft (half));
    top.removeFromLeft (gap);
    paintIntervals (g, top);
    paintRootMotions (g, bottom.removeFromLeft (half));
    bottom.removeFromLeft (gap);
    paintSuccessions (g, bottom);

    if (hovered >= 0 && hovered < static_cast<int> (regions.size()))
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.fillRoundedRectangle (regions[static_cast<std::size_t> (hovered)].area, 3.0f);
    }
}

void StatisticsWidget::paintPitches (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int n = stats.divisions;
    const int source = pitchSource.getSelectedId();
    const auto values = source == sourceChords ? stats.chordPitches
                      : source == sourceMelody ? stats.melodyPitches
                      : source == sourceBass   ? stats.bassPitches
                                               : stats.allPitches();
    const double total = std::accumulate (values.begin(), values.end(), 0.0);
    juce::String sub = loc ("temps où chaque note sonne");
    if (source == sourceMelody && stats.melodyFromChords)
        sub = loc ("voix supérieure des accords");
    else if (source == sourceBass && stats.bassFromChords)
        sub = loc ("basse des accords");
    auto inner = card (g, r, loc ("Hauteurs"), sub);

    const auto& key = state.getKey();
    const int tonic = key.tonic().convertedTo (n).value();
    const bool flats = TonalMapWidget::keyFromScale (key).prefersFlats();
    const int fifth = theory::edo::fifth (n);
    const bool byFifths = fifthsOrder.getToggleState() && fifthsOrder.isEnabled();

    // Order of the bars: from the tonic, chromatically or by fifths (from the fourth degree: F C G D... in C).
    std::vector<int> order;
    for (int i = 0; i < n; ++i)
        order.push_back (byFifths ? ((tonic + (i - 1) * fifth) % n + n) % n : (tonic + i) % n);

    const double maxValue = values.empty() ? 0.0 : *std::max_element (values.begin(), values.end());
    auto labels = inner.removeFromBottom (16.0f);
    const float barWidth = inner.getWidth() / static_cast<float> (n);
    const auto labelFont = juce::FontOptions (n > 24 ? 9.5f : 11.0f);

    g.setColour (colours::dim);
    g.drawHorizontalLine (juce::roundToInt (inner.getBottom()), inner.getX(), inner.getRight());

    juce::String previousLabel;
    for (int i = 0; i < n; ++i)
    {
        const int pc = order[static_cast<std::size_t> (i)];
        const double v = values[static_cast<std::size_t> (pc)];
        const bool inKey = key.contains (theory::PitchClass (pc, n));
        const float x = inner.getX() + i * barWidth;
        const float h = maxValue > 0.0 ? static_cast<float> (v / maxValue) * (inner.getHeight() - 14.0f) : 0.0f;
        auto bar = juce::Rectangle<float> (x + barWidth * 0.15f, inner.getBottom() - h, barWidth * 0.7f, h);
        g.setColour ((inKey ? inKeyColour : outKeyColour).withAlpha (0.85f));
        g.fillRoundedRectangle (bar, 2.0f);

        if (total > 0.0 && v > 0.0 && barWidth > 24.0f)
        {
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (10.0f));
            g.drawText (percent (v, total), juce::Rectangle<float> (x, bar.getY() - 13.0f, barWidth, 12.0f), juce::Justification::centred);
        }

        const auto name = theory::PitchClass (pc, n).name (flats);
        auto label = barLabel (name);
        if (label == previousLabel)
            label = {}; // two steps of a fine tuning near the same 12-TET note: name the first one
        else
            previousLabel = label;
        if (label.isNotEmpty() && juce::GlyphArrangement::getStringWidth (labelFont, label) < barWidth + 2.0f)
        {
            g.setColour (pc == tonic ? colours::text : colours::textDim);
            g.setFont (pc == tonic ? labelFont.withStyle ("Bold") : labelFont);
            g.drawText (label, juce::Rectangle<float> (x - 2.0f, labels.getY(), barWidth + 4.0f, labels.getHeight()), juce::Justification::centred);
        }

        juce::String tip = u (name.c_str()) + (inKey ? loc (" (dans la gamme)") : loc (" (hors gamme)")) + loc (" : ")
                         + beatsText (v) + loc (" temps, ", beatsText (v)) + percent (v, total);
        addRegion ({ x, inner.getY(), barWidth, inner.getHeight() + labels.getHeight() }, tip);
    }
}

void StatisticsWidget::paintIntervals (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int n = stats.divisions;
    const bool bass = lineVoice.getSelectedId() == lineBass;
    const auto& is = bass ? stats.bassIntervals : stats.melodyIntervals;
    const bool fromChords = bass ? stats.bassFromChords : stats.melodyFromChords;
    juce::String sub = bass ? (fromChords ? loc ("basse des accords") : loc ("basse écrite"))
                            : (fromChords ? loc ("voix supérieure des accords") : loc ("mélodie écrite"));
    auto inner = card (g, r, loc ("Intervalles mélodiques"), sub);

    if (is.total == 0)
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (loc ("Pas assez de notes."), inner, juce::Justification::centred);
        return;
    }

    // Summary line at the bottom.
    auto info = inner.removeFromBottom (32.0f);
    const int low = bass ? stats.lowestBass : stats.lowestMelody, high = bass ? stats.highestBass : stats.highestMelody;
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (colours::text);
    g.drawText (loc ("Conjoints ") + percent (is.steps, is.total) + loc (" · sauts ") + percent (is.leaps, is.total)
                    + loc (" · répétées ") + percent (is.repeated, is.total)
                    + u (" · \xe2\x86\x91 ") + percent (is.up, is.total) + u (" \xe2\x86\x93 ") + percent (is.down, is.total),
                info.removeFromTop (16.0f), juce::Justification::centredLeft);
    g.setColour (colours::textDim);
    g.drawText (loc ("Taille moyenne ") + intervalName (juce::roundToInt (is.meanSize), n, false)
                    + loc (" · ambitus ") + intervalName (high - low, n, false)
                    + " (" + u (state.getTuning().noteName (low).c_str()) + u (" – ") + u (state.getTuning().noteName (high).c_str()) + ")",
                info, juce::Justification::centredLeft);

    // Bars from -range to +range (beyond an octave: grouped on the outer bars).
    int range = 0;
    for (const auto& [d, c] : is.counts)
        range = juce::jmax (range, std::abs (d));
    range = juce::jlimit (juce::jmin (n, theory::edo::fromSemitones (5, n)), n, range);
    const int bars = 2 * range + 1;
    std::vector<int> counts (static_cast<std::size_t> (bars), 0);
    for (const auto& [d, c] : is.counts)
        counts[static_cast<std::size_t> (juce::jlimit (-range, range, d) + range)] += c;
    const int maxCount = *std::max_element (counts.begin(), counts.end());

    auto labels = inner.removeFromBottom (16.0f);
    const float barWidth = inner.getWidth() / static_cast<float> (bars);
    const auto labelFont = juce::FontOptions (10.0f);
    const int wholeTone = theory::edo::fromSemitones (2, n);

    g.setColour (colours::dim);
    g.drawHorizontalLine (juce::roundToInt (inner.getBottom()), inner.getX(), inner.getRight());
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (10.5f));
    g.drawText (loc ("↓ descendants"), inner.withHeight (14.0f), juce::Justification::topLeft);
    g.drawText (loc ("montants ↑"), inner.withHeight (14.0f), juce::Justification::topRight);

    for (int i = 0; i < bars; ++i)
    {
        const int d = i - range;
        const int c = counts[static_cast<std::size_t> (i)];
        const float x = inner.getX() + i * barWidth;
        const float h = maxCount > 0 ? static_cast<float> (c) / maxCount * (inner.getHeight() - 28.0f) : 0.0f;
        const auto colour = d == 0 ? otherColour : std::abs (d) <= wholeTone ? superColour : weakColour;
        if (c > 0)
        {
            g.setColour (colour.withAlpha (0.85f));
            g.fillRoundedRectangle ({ x + barWidth * 0.15f, inner.getBottom() - h, barWidth * 0.7f, h }, 2.0f);
        }

        const auto label = intervalName (std::abs (d), n, true);
        const bool fits = juce::GlyphArrangement::getStringWidth (labelFont, label) < barWidth + 2.0f;
        if (fits && (n == 12 || (std::abs (d) % juce::jmax (1, wholeTone)) == 0 || n <= 19))
        {
            g.setColour (colours::textDim);
            g.setFont (labelFont);
            g.drawText (label, juce::Rectangle<float> (x - 2.0f, labels.getY(), barWidth + 4.0f, labels.getHeight()), juce::Justification::centred);
        }

        juce::String tip;
        if (d == 0)
            tip = loc ("Notes répétées");
        else
            tip = intervalName (std::abs (d), n, false) + direction (d, n)
                + (std::abs (d) == range && range == n ? loc (" (ou plus)") : juce::String())
                + (n != 12 ? " (" + juce::String (std::abs (d)) + loc (" pas)", std::abs (d)) : juce::String());
        tip += loc (" : ") + juce::String (c) + loc (" fois, ", c) + percent (c, is.total);
        addRegion ({ x, inner.getY(), barWidth, inner.getHeight() + labels.getHeight() }, tip);
    }
}

void StatisticsWidget::paintRootMotions (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto inner = card (g, r, loc ("Mouvements de fondamentale"), loc ("classes de Schoenberg"));
    if (stats.motionCount == 0)
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (loc ("Il faut au moins deux accords."), inner, juce::Justification::centred);
        return;
    }

    // Function transitions (right): a 3 x 3 grid.
    auto matrix = inner.removeFromRight (juce::jmin (150.0f, inner.getWidth() * 0.38f));
    inner.removeFromRight (12.0f);

    // Root motions (left): one row per motion.
    auto legend = inner.removeFromBottom (16.0f);
    const int rows = static_cast<int> (RootMotion::count);
    const float rowHeight = inner.getHeight() / rows;
    const int maxCount = *std::max_element (stats.rootMotions.begin(), stats.rootMotions.end());
    const float labelWidth = 132.0f;
    for (int i = 0; i < rows; ++i)
    {
        const auto m = static_cast<RootMotion> (i);
        const int c = stats.rootMotions[static_cast<std::size_t> (i)];
        auto row = juce::Rectangle<float> (inner.getX(), inner.getY() + i * rowHeight, inner.getWidth(), rowHeight);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.5f));
        g.drawText (u (theory::rootMotionName (m)), row.withWidth (labelWidth), juce::Justification::centredLeft);
        auto barArea = row.withTrimmedLeft (labelWidth).withTrimmedRight (42.0f).reduced (0.0f, rowHeight * 0.18f);
        const float w = maxCount > 0 ? barArea.getWidth() * c / maxCount : 0.0f;
        g.setColour (colours::dim.withAlpha (0.5f));
        g.fillRoundedRectangle (barArea, 2.0f);
        g.setColour (motionColour (m).withAlpha (0.9f));
        g.fillRoundedRectangle (barArea.withWidth (w), 2.0f);
        g.setColour (colours::text);
        g.drawText (percent (c, stats.motionCount), row.removeFromRight (40.0f), juce::Justification::centredRight);
        static const char* classNames[] = { "forte@@progression", "superforte", "faible@@progression", "neutre@@progression" };
        addRegion (row.withX (inner.getX()).withWidth (inner.getWidth()),
                   u (theory::rootMotionName (m)) + u (" (") + loc (classNames[theory::rootMotionStrength (m)]) + u (") : ")
                       + juce::String (c) + loc (" fois sur ", c) + juce::String (stats.motionCount));
    }

    // Legend.
    g.setFont (juce::FontOptions (10.5f));
    float lx = legend.getX();
    for (const auto& [colour, name] : { std::pair { strongColour, loc ("forts") }, std::pair { superColour, loc ("superforts") },
                                        std::pair { weakColour, loc ("faibles") }, std::pair { otherColour, loc ("autres") } })
    {
        g.setColour (colour);
        g.fillRoundedRectangle (lx, legend.getCentreY() - 4.0f, 8.0f, 8.0f, 2.0f);
        g.setColour (colours::textDim);
        const auto t = name;
        const float tw = juce::GlyphArrangement::getStringWidth (juce::FontOptions (10.5f), t);
        g.drawText (t, juce::Rectangle<float> (lx + 11.0f, legend.getY(), tw + 4.0f, legend.getHeight()), juce::Justification::centredLeft);
        lx += tw + 24.0f;
    }

    // Matrix.
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (loc ("Fonctions (de → vers)"), matrix.removeFromTop (16.0f), juce::Justification::centred);
    const float cell = juce::jmin ((matrix.getWidth() - 22.0f) / 3.0f, (matrix.getHeight() - 20.0f) / 3.0f);
    auto grid = juce::Rectangle<float> (0.0f, 0.0f, 22.0f + 3.0f * cell, 18.0f + 3.0f * cell).withCentre (matrix.getCentre());
    int maxMove = 0;
    for (const auto& row : stats.functionMoves)
        for (int c : row)
            maxMove = juce::jmax (maxMove, c);
    const theory::HarmonicFunction fns[] = { theory::HarmonicFunction::Tonic, theory::HarmonicFunction::Subdominant, theory::HarmonicFunction::Dominant };
    for (int j = 0; j < 3; ++j)
    {
        g.setColour (functionColour (fns[j]));
        g.drawText (kFunctionShort[j], juce::Rectangle<float> (grid.getX() + 22.0f + j * cell, grid.getY(), cell, 18.0f), juce::Justification::centred);
        g.drawText (kFunctionShort[j], juce::Rectangle<float> (grid.getX(), grid.getY() + 18.0f + j * cell, 22.0f, cell), juce::Justification::centred);
    }
    for (int from = 0; from < 3; ++from)
    {
        int rowTotal = 0;
        for (int c : stats.functionMoves[static_cast<std::size_t> (from)])
            rowTotal += c;
        for (int to = 0; to < 3; ++to)
        {
            const int c = stats.functionMoves[static_cast<std::size_t> (from)][static_cast<std::size_t> (to)];
            auto box = juce::Rectangle<float> (grid.getX() + 22.0f + to * cell, grid.getY() + 18.0f + from * cell, cell, cell).reduced (2.0f);
            const float alpha = maxMove > 0 ? 0.12f + 0.78f * c / maxMove : 0.12f;
            g.setColour (functionColour (fns[to]).withAlpha (c > 0 ? alpha : 0.06f));
            g.fillRoundedRectangle (box, 3.0f);
            g.setColour (c > 0 ? colours::text : colours::textDim);
            g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
            g.drawText (juce::String (c), box, juce::Justification::centred);
            addRegion (box, u (kFunctionShort[from]) + u (" \xe2\x86\x92 ") + u (kFunctionShort[to]) + loc (" : ") + juce::String (c)
                                + loc (" fois (", c) + percent (c, rowTotal) + loc (" des accords ") + u (kFunctionShort[from]) + ")");
        }
    }
}

void StatisticsWidget::paintSuccessions (juce::Graphics& g, juce::Rectangle<float> r)
{
    auto inner = card (g, r, loc ("Enchaînements fréquents"), loc ("chiffrage dans la tonalité locale · clic : voir dans la composition"));

    // Vocabulary (bottom).
    std::vector<juce::String> vocab;
    {
        juce::String q;
        int shown = 0;
        for (const auto& [symbol, count] : stats.qualities)
        {
            if (shown++ == 5)
                break;
            q += (q.isEmpty() ? juce::String() : juce::String (", ")) + (symbol.empty() ? u ("M") : u (symbol.c_str())) + u (" \xc3\x97") + juce::String (count);
        }
        vocab.push_back (loc ("Qualités : ") + q);

        const int chords = static_cast<int> (stats.analysis.chords.size());
        juce::String o;
        for (std::size_t i = 0; i < stats.origins.size(); ++i)
            if (stats.origins[i] > 0)
                o += (o.isEmpty() ? juce::String() : juce::String (", ")) + loc (kOriginNames[i]) + " " + percent (stats.origins[i], chords);
        juce::String inv;
        for (std::size_t i = 0; i < stats.inversions.size(); ++i)
            if (stats.inversions[i] > 0)
                inv += (inv.isEmpty() ? juce::String() : juce::String (", ")) + loc (kInversionNames[i]) + " " + percent (stats.inversions[i], chords);
        vocab.push_back (loc ("Origine : ") + o + u (" · ") + inv);

        juce::String rhythm;
        for (const auto& [beats, count] : stats.chordDurations)
            rhythm += (rhythm.isEmpty() ? juce::String() : juce::String (", ")) + beatsText (beats) + (loc (beats > 1.0 ? " temps ×" : " temps ×")) + juce::String (count);
        std::map<theory::CadenceKind, int> cadences;
        for (const auto& c : stats.analysis.cadences)
            ++cadences[c.kind];
        juce::String cad;
        for (const auto& [kind, count] : cadences)
            cad += (cad.isEmpty() ? juce::String() : juce::String (", ")) + u (theory::cadenceName (kind)) + u (" \xc3\x97") + juce::String (count);
        const int modulations = juce::jmax (0, static_cast<int> (stats.analysis.regions.size()) - 1);
        vocab.push_back (loc ("Rythme harmonique : ") + rhythm + loc (" · cadences : ") + (cad.isEmpty() ? loc ("aucune") : cad)
                         + u (" · ") + (modulations == 0 ? loc ("aucune modulation")
                                                  : juce::String (modulations) + (i18n::isPlural (modulations) ? loc (" modulations", modulations) : loc (" modulation"))));
    }
    auto vocabArea = inner.removeFromBottom (16.0f * static_cast<float> (vocab.size()));
    g.setFont (juce::FontOptions (11.5f));
    for (const auto& line : vocab)
    {
        g.setColour (colours::textDim);
        g.drawText (line, vocabArea.removeFromTop (16.0f), juce::Justification::centredLeft, true);
    }
    inner.removeFromBottom (6.0f);

    // Successions: the pairs on the left, the formulas of three chords on the right.
    auto left = inner.removeFromLeft (inner.getWidth() * 0.5f - 6.0f);
    inner.removeFromLeft (12.0f);
    auto right = inner;

    const auto list = [&] (juce::Rectangle<float> area, const std::vector<theory::Succession>& items, const juce::String& heading)
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (heading, area.removeFromTop (16.0f), juce::Justification::centredLeft);
        const float rowHeight = 19.0f;
        const int maxRows = juce::jmax (0, static_cast<int> (area.getHeight() / rowHeight));
        const int maxCount = items.empty() ? 1 : items.front().count;
        int shown = 0;
        for (const auto& s : items)
        {
            if (shown == maxRows || (shown >= 3 && s.count < 2))
                break;
            auto row = area.removeFromTop (rowHeight);
            const float w = (row.getWidth() - 30.0f) * s.count / juce::jmax (1, maxCount);
            g.setColour (strongColour.withAlpha (0.18f));
            g.fillRoundedRectangle (row.withWidth (w).reduced (0.0f, 2.0f), 3.0f);
            g.setColour (colours::text);
            g.setFont (juce::FontOptions (12.5f, shown == 0 ? juce::Font::bold : juce::Font::plain));
            g.drawText (successionText (s), row.withTrimmedLeft (6.0f).withTrimmedRight (30.0f), juce::Justification::centredLeft, true);
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawText (u ("\xc3\x97") + juce::String (s.count), row.removeFromRight (28.0f), juce::Justification::centredRight);
            addRegion (row.withX (area.getX()).withWidth (area.getWidth()),
                       successionText (s) + loc (" : ") + juce::String (s.count) + loc (s.count > 1 ? " fois" : " fois@@1")
                           + loc (" (mesures ") + [&] {
                                 juce::String at;
                                 const auto starts = state.chordStartTicks();
                                 const int bar = juce::jmax (1, state.getTimeSignature().barTicks());
                                 for (int i : s.at)
                                     at += (at.isEmpty() ? juce::String() : juce::String (", "))
                                         + juce::String (1 + starts[static_cast<std::size_t> (i)] / bar);
                                 return at;
                             }() + loc (") — clic : sélectionner dans la composition"),
                       s.at);
            ++shown;
        }
        if (shown == 0)
        {
            g.setColour (colours::textDim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawText (u ("—"), area.removeFromTop (rowHeight), juce::Justification::centredLeft);
        }
    };
    list (left, stats.pairs, loc ("Deux accords"));
    list (right, stats.triples, loc ("Trois accords"));
}

// -- Mouse ---------------------------------------------------------------------------------

void StatisticsWidget::mouseMove (const juce::MouseEvent& e)
{
    const int region = regionAt (e.position);
    if (region == hovered)
        return;
    hovered = region;
    const bool clickable = region >= 0 && ! regions[static_cast<std::size_t> (region)].chords.empty();
    setMouseCursor (clickable ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (region >= 0 ? regions[static_cast<std::size_t> (region)].tooltip : juce::String());
    repaint();
}

void StatisticsWidget::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    setTooltip ({});
    repaint();
}

void StatisticsWidget::mouseDown (const juce::MouseEvent& e)
{
    const int region = regionAt (e.position);
    if (region < 0)
        return;
    const auto& chords = regions[static_cast<std::size_t> (region)].chords;
    if (chords.empty())
        return;

    // Next occurrence after the selected chord (the first one otherwise).
    const int selected = state.getSelectedChordIndex();
    int target = chords.front();
    for (int c : chords)
        if (c > selected)
        {
            target = c;
            break;
        }
    state.setSelectedChordIndex (target);

    if (auto* tabs = findParentComponentOfClass<juce::TabbedComponent>())
        tabs->setCurrentTabIndex (findWidget ("composition"));
}

} // namespace mbox
