#include "SetTheoryWidget.h"

#include "SoundSupport.h"

#include <algorithm>
#include <cmath>

namespace mbox
{

namespace sets = theory::sets;

namespace
{
    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::FontOptions font (float size, bool bold = false)
    {
        return juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain);
    }

    const juce::Colour kAxisColour { 0xffce93d8 };
    const juce::Colour kFourierColour { 0xff81c784 };

    constexpr int kTopBarHeight = 34;
    constexpr int kProgressionHeight = 86;

    juce::String cardinalName (int k)
    {
        switch (k)
        {
            case 1: return "notes seules";
            case 2: return "dyades";
            case 3: return "trichordes";
            case 4: return juce::String::fromUTF8 ("tétracordes");
            case 5: return "pentacordes";
            case 6: return "hexacordes";
            case 7: return "heptacordes";
            case 8: return "octacordes";
            case 9: return "nonacordes";
            default: return "classes de " + juce::String (k) + " notes";
        }
    }

    juce::String operationList (const std::vector<int>& values, const char* suffix)
    {
        juce::StringArray parts;
        for (const int v : values)
            parts.add ("T" + juce::String (v) + suffix);
        return parts.joinIntoString (", ");
    }

    /** "<001110>" -> bars, with the interval classes under them. */
    void drawBars (juce::Graphics& g, juce::Rectangle<float> area, const std::vector<double>& values, double maxValue,
                   juce::Colour colour, const juce::String& title, const std::vector<juce::String>& valueLabels,
                   std::vector<juce::String> axisLabels)
    {
        g.setColour (colours::textDim);
        g.setFont (font (13.0f, true));
        g.drawText (title, area.removeFromTop (18.0f), juce::Justification::centredLeft);

        auto axis = area.removeFromBottom (16.0f);
        area.removeFromTop (14.0f); // room for the value labels
        const int count = static_cast<int> (values.size());
        if (count == 0)
            return;
        const float slot = area.getWidth() / static_cast<float> (count);
        const float barW = juce::jmax (2.0f, slot * 0.62f);
        const bool showAxisEvery = slot >= 14.0f;

        for (int i = 0; i < count; ++i)
        {
            const auto v = values[static_cast<std::size_t> (i)];
            const float x = area.getX() + slot * static_cast<float> (i) + (slot - barW) * 0.5f;
            const float h = maxValue > 0.0 ? static_cast<float> (v / maxValue) * area.getHeight() : 0.0f;
            g.setColour (colours::dim.withAlpha (0.6f));
            g.fillRect (juce::Rectangle<float> (x, area.getY(), barW, area.getHeight()));
            g.setColour (colour);
            g.fillRect (juce::Rectangle<float> (x, area.getBottom() - h, barW, h));

            g.setFont (font (11.0f));
            if (i < static_cast<int> (valueLabels.size()) && slot >= 12.0f)
            {
                g.setColour (colours::text);
                g.drawText (valueLabels[static_cast<std::size_t> (i)],
                            juce::Rectangle<float> (x - 8.0f, area.getBottom() - h - 14.0f, barW + 16.0f, 13.0f),
                            juce::Justification::centred);
            }
            if (i < static_cast<int> (axisLabels.size()) && (showAxisEvery || i % 3 == 0))
            {
                g.setColour (colours::textDim);
                g.drawText (axisLabels[static_cast<std::size_t> (i)],
                            juce::Rectangle<float> (x - 10.0f, axis.getY(), barW + 20.0f, axis.getHeight()),
                            juce::Justification::centred);
            }
        }
    }
} // namespace

//==============================================================================
SetTheoryWidget::SetTheoryWidget (AppState& s) : Widget (s)
{
    sourceBox.addItem (juce::String::fromUTF8 ("Notes jouées / cliquées"), sourceActive);
    sourceBox.addItem (juce::String::fromUTF8 ("Accord sélectionné"), sourceSelectedChord);
    sourceBox.addItem (juce::String::fromUTF8 ("Gamme de la tonalité"), sourceKey);
    sourceBox.setSelectedId (sourceActive, juce::dontSendNotification);
    sourceBox.onChange = [this] { refresh(); };
    sourceBox.setTooltip (juce::String::fromUTF8 ("Ensemble analysé"));
    addAndMakeVisible (sourceBox);

    primeButton.setTooltip (juce::String::fromUTF8 ("Remplace les notes par la forme première de la classe, à partir de do"));
    primeButton.onClick = [this]
    {
        if (! set.empty())
            showSet (sets::primeFormSet (set));
    };

    complementButton.setTooltip (juce::String::fromUTF8 ("Remplace les notes par toutes les autres notes de l'octave"));
    complementButton.onClick = [this]
    {
        if (! set.empty())
            showSet (sets::complement (set));
    };

    zButton.setTooltip (juce::String::fromUTF8 ("Même vecteur d'intervalles, autre classe (relation Z de Forte) : "
                                                "chaque clic passe au partenaire suivant"));
    zButton.onClick = [this]
    {
        if (zPartners.empty() || description.normalForm.empty())
            return;
        const auto& partner = zPartners[static_cast<std::size_t> (zCycle++ % static_cast<int> (zPartners.size()))];
        showSet (sets::transpose (partner, description.normalForm.front()));
    };

    invertButton.setTooltip (juce::String::fromUTF8 ("Renversement qui garde la première et la dernière note de la "
                                                     "forme normale (do mi sol -> do mib sol)"));
    invertButton.onClick = [this]
    {
        if (description.normalForm.empty())
            return;
        showSet (sets::invert (set, description.normalForm.front() + description.normalForm.back()));
    };

    playButton.onClick = [this]
    {
        std::vector<int> notes;
        for (const auto pc : set.toVector())
            notes.push_back (state.getTuning().noteOf (pc, 4));
        if (! notes.empty())
            playNotes (*this, state, notes);
    };

    clearButton.onClick = [this]
    {
        sourceBox.setSelectedId (sourceActive, juce::dontSendNotification);
        state.clearManualNotes();
        refresh();
    };

    forteEditor.setTextToShowWhenEmpty (juce::String::fromUTF8 ("4-Z15 ou 0 4 7"), colours::textDim);
    forteEditor.setTooltip (juce::String::fromUTF8 ("Numéro de Forte (12-TET) ou liste de pas (0 = do), puis Entrée"));
    forteEditor.onReturnKey = [this]
    {
        const auto text = forteEditor.getText().trim();
        const int n = state.getDivisions();
        if (n == 12 && text.containsChar ('-'))
        {
            if (const auto parsed = sets::fromForteName (text.toStdString()))
                showSet (*parsed);
            return;
        }
        std::vector<int> steps;
        for (const auto& token : juce::StringArray::fromTokens (text.replace (",", " "), " ", ""))
            if (token.isNotEmpty() && token.containsOnly ("0123456789"))
                steps.push_back (token.getIntValue());
        if (! steps.empty())
            showSet (sets::makeSet (n, steps));
    };

    for (auto* b : { &primeButton, &complementButton, &invertButton, &zButton, &playButton, &clearButton })
        addAndMakeVisible (*b);
    addAndMakeVisible (forteEditor);

    refresh();
}

//==============================================================================
theory::PitchClassSet SetTheoryWidget::currentSet() const
{
    const int n = state.getDivisions();
    switch (sourceBox.getSelectedId())
    {
        case sourceSelectedChord:
            if (const auto* chord = state.getSelectedChord())
            {
                auto out = theory::PitchClassSet::withDivisions (n);
                for (const int note : chord->notes)
                    out.insert (state.getTuning().pitchClassOf (note));
                return out;
            }
            return theory::PitchClassSet::withDivisions (n);
        case sourceKey:
            return state.getKey().pitchClasses();
        default:
            return state.getActivePitchClasses();
    }
}

void SetTheoryWidget::showSet (const theory::PitchClassSet& newSet)
{
    std::vector<int> notes;
    for (const auto pc : newSet.toVector())
        notes.push_back (state.getTuning().noteOf (pc, 4));
    sourceBox.setSelectedId (sourceActive, juce::dontSendNotification);
    state.setManualNotes (notes); // notifies -> refresh
    refresh();
}

void SetTheoryWidget::appStateChanged (AppState&, int)
{
    refresh();
}

void SetTheoryWidget::refresh()
{
    const auto newSet = currentSet();
    if (! (newSet == set) || description.set.divisions() != newSet.divisions() || description.normalForm.empty())
    {
        set = newSet;
        description = sets::describe (set);
        const auto z = sets::zPartners (set);
        zPartners = z.partners;
        zComplete = z.complete;
        zCycle = 0;
        subsetGroups.clear();
        const int size = set.size();
        for (const int sub : size <= 3 ? std::vector<int> { 2 } : size == 4 ? std::vector<int> { 2, 3 } : std::vector<int> { 3, 4 })
            if (sub < size)
                subsetGroups.push_back ({ sub, sets::subsetClasses (set, sub) });
        fourier = sets::fourierMagnitudes (set);
    }

    const bool any = ! set.empty();
    primeButton.setEnabled (any);
    complementButton.setEnabled (any);
    invertButton.setEnabled (any);
    playButton.setEnabled (any);
    zButton.setEnabled (! zPartners.empty());
    zButton.setButtonText (zPartners.empty() ? juce::String::fromUTF8 ("Partenaire Z")
                                             : juce::String::fromUTF8 ("Partenaire Z (") + juce::String (zPartners.size()) + ")");
    resized();
    repaint();
}

//==============================================================================
void SetTheoryWidget::resized()
{
    auto area = getLocalBounds().reduced (10, 6);
    auto top = area.removeFromTop (kTopBarHeight).reduced (0, 3);
    sourceBox.setBounds (top.removeFromLeft (210));
    top.removeFromLeft (8);
    for (auto* b : { &primeButton, &complementButton, &invertButton, &zButton, &playButton, &clearButton })
    {
        const int w = juce::GlyphArrangement::getStringWidthInt (juce::Font (font (14.0f)), b->getButtonText()) + 22;
        b->setBounds (top.removeFromLeft (w));
        top.removeFromLeft (4);
    }
    top.removeFromLeft (4);
    forteEditor.setBounds (top.removeFromLeft (juce::jmin (150, juce::jmax (0, top.getWidth()))));

    area.removeFromTop (6);
    progressionArea = area.removeFromBottom (kProgressionHeight);
    area.removeFromBottom (6);
    const int circleSide = juce::jmin (area.getHeight(), static_cast<int> (area.getWidth() * 0.42f));
    circleArea = area.removeFromLeft (circleSide);
    area.removeFromLeft (14);
    panelArea = area;
}

float SetTheoryWidget::nodeRadius() const
{
    const int n = state.getDivisions();
    const float side = static_cast<float> (circleArea.getWidth());
    return juce::jlimit (5.0f, 17.0f, side * 1.4f / static_cast<float> (n) * 0.5f + 2.0f);
}

juce::Point<float> SetTheoryWidget::stepPosition (int step) const
{
    const int n = state.getDivisions();
    const auto c = circleArea.toFloat().getCentre();
    const float r = circleArea.getWidth() * 0.5f - nodeRadius() - 22.0f;
    const float angle = juce::MathConstants<float>::twoPi * static_cast<float> (step) / static_cast<float> (n);
    return c + juce::Point<float> (std::sin (angle), -std::cos (angle)) * r;
}

//==============================================================================
void SetTheoryWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    paintCircle (g);
    paintPanel (g);
    paintProgression (g);
}

void SetTheoryWidget::paintCircle (juce::Graphics& g)
{
    const int n = state.getDivisions();
    const auto c = circleArea.toFloat().getCentre();
    const float radius = circleArea.getWidth() * 0.5f - nodeRadius() - 22.0f;
    const float nr = nodeRadius();

    g.setColour (colours::panel);
    g.fillRoundedRectangle (circleArea.toFloat(), 8.0f);
    g.setColour (colours::dim);
    g.drawEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c), 1.0f);

    // Axes of inversional symmetry: TnI fixes the points n/2 and n/2 + N/2.
    for (const int k : description.symmetry.inversions)
    {
        const float a = juce::MathConstants<float>::pi * static_cast<float> (k) / static_cast<float> (n);
        const juce::Point<float> dir (std::sin (a), -std::cos (a));
        const juce::Line<float> axis (c - dir * (radius + nr + 12.0f), c + dir * (radius + nr + 12.0f));
        const float dashes[] = { 6.0f, 5.0f };
        g.setColour (kAxisColour.withAlpha (0.8f));
        g.drawDashedLine (axis, dashes, 2, 1.4f);
    }

    // Polygon of the set.
    const auto steps = sets::stepsOf (set);
    if (steps.size() >= 2)
    {
        juce::Path poly;
        for (std::size_t i = 0; i < steps.size(); ++i)
        {
            const auto p = stepPosition (steps[i]);
            if (i == 0) poly.startNewSubPath (p);
            else        poly.lineTo (p);
        }
        poly.closeSubPath();
        g.setColour (colours::accent.withAlpha (0.18f));
        g.fillPath (poly);
        g.setColour (colours::accent);
        g.strokePath (poly, juce::PathStrokeType (2.0f));
    }

    // Steps.
    const auto keySet = state.getKey().pitchClasses();
    const int first = description.normalForm.empty() ? -1 : description.normalForm.front();
    for (int k = 0; k < n; ++k)
    {
        const theory::PitchClass pc (k, n);
        const bool on = set.contains (pc);
        const auto node = juce::Rectangle<float> (nr * 2.0f, nr * 2.0f).withCentre (stepPosition (k));
        g.setColour (on ? colours::accent : colours::background);
        g.fillEllipse (node);
        g.setColour (on ? colours::accent : (keySet.contains (pc) ? colours::secondary.withAlpha (0.7f) : colours::dim));
        g.drawEllipse (node, k == first ? 2.5f : 1.0f);
        if (k == first)
        {
            g.setColour (colours::secondary);
            g.drawEllipse (node.expanded (3.0f), 1.5f);
        }

        // Step number inside, note name outside.
        if (nr >= 8.0f)
        {
            g.setColour (on ? colours::background : colours::textDim);
            g.setFont (font (juce::jmin (13.0f, nr * 0.9f), on));
            g.drawText (juce::String (k), node, juce::Justification::centred);
        }
        const bool labelled = n <= 24 || on || k % 2 == 0;
        if (labelled)
        {
            const float a = juce::MathConstants<float>::twoPi * static_cast<float> (k) / static_cast<float> (n);
            const auto lp = c + juce::Point<float> (std::sin (a), -std::cos (a)) * (radius + nr + 12.0f);
            g.setColour (on ? colours::text : colours::textDim);
            g.setFont (font (n <= 19 ? 12.0f : 10.0f, on));
            g.drawText (utf8 (pc.name()), juce::Rectangle<float> (46.0f, 14.0f).withCentre (lp), juce::Justification::centred);
        }
    }

    // Centre: class name.
    {
        const auto label = set.empty() ? juce::String ("-") : className (set);
        const float w = juce::GlyphArrangement::getStringWidth (juce::Font (font (22.0f, true)), label) + 18.0f;
        const auto box = juce::Rectangle<float> (w, 30.0f).withCentre (c);
        if (! set.empty())
        {
            g.setColour (colours::background.withAlpha (0.85f));
            g.fillRoundedRectangle (box, 6.0f);
        }
        g.setColour (colours::text);
        g.setFont (font (22.0f, true));
        g.drawText (label, box, juce::Justification::centred);
    }
    if (! description.symmetry.inversions.empty())
    {
        g.setColour (kAxisColour);
        g.setFont (font (11.0f));
        g.drawText (juce::String::fromUTF8 ("- - axes de symétrie"),
                    circleArea.toFloat().reduced (8.0f).removeFromBottom (14.0f), juce::Justification::centredLeft);
    }
}

juce::String SetTheoryWidget::noteList (const std::vector<int>& steps) const
{
    const int n = state.getDivisions();
    juce::StringArray names;
    for (const int s : steps)
        names.add (utf8 (theory::PitchClass (s, n).name()));
    return names.joinIntoString (" ");
}

juce::String SetTheoryWidget::className (const theory::PitchClassSet& s) const
{
    return utf8 (sets::catalogueName (s).toString());
}

void SetTheoryWidget::paintPanel (juce::Graphics& g)
{
    auto area = panelArea.toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (area, 8.0f);
    area = area.reduced (14.0f, 10.0f);
    const int n = state.getDivisions();

    if (set.empty())
    {
        g.setColour (colours::textDim);
        g.setFont (font (15.0f));
        g.drawFittedText (juce::String::fromUTF8 ("Jouez des notes, cliquez des pas sur le cercle, tapez un numéro de Forte "
                                                  "(4-Z15) ou choisissez une autre source en haut à gauche."),
                          area.toNearestInt(), juce::Justification::topLeft, 4);
        return;
    }

    const auto& d = description;
    const int k = set.size();

    // Header: number + usual name.
    {
        auto header = area.removeFromTop (34.0f);
        g.setColour (colours::accent);
        g.setFont (font (28.0f, true));
        const auto name = utf8 (d.name.toString());
        const float w = juce::GlyphArrangement::getStringWidth (juce::Font (font (28.0f, true)), name) + 14.0f;
        g.drawText (name, header.removeFromLeft (w), juce::Justification::centredLeft);
        g.setColour (colours::text);
        g.setFont (font (17.0f, true));
        g.drawFittedText (d.commonName.empty() ? juce::String() : utf8 (d.commonName), header.toNearestInt(),
                          juce::Justification::centredLeft, 1);
    }
    {
        juce::String sub;
        if (d.name.forte)
            sub << juce::String::fromUTF8 ("Numéro de Forte ");
        else
            sub << juce::String::fromUTF8 ("Catalogue du ") << n << "-TET, ";
        if (d.name.index > 0)
            sub << "classe " << d.name.index << " sur " << d.name.classesOfSize << " " << cardinalName (k);
        else
            sub << juce::String (sets::classCount (n, k), 0) << " " << cardinalName (k) << juce::String::fromUTF8 (" (rang non calculé)");
        sub << juce::String::fromUTF8 (" · ") << d.symmetry.classSize (n) << " ensembles dans la classe";
        g.setColour (colours::textDim);
        g.setFont (font (13.0f));
        g.drawText (sub, area.removeFromTop (18.0f), juce::Justification::centredLeft);
    }
    area.removeFromTop (8.0f);

    // Rows.
    const float labelW = 150.0f;
    auto row = [&] (const juce::String& label, const juce::String& value, juce::Colour colour = colours::text)
    {
        auto r = area.removeFromTop (21.0f);
        g.setColour (colours::textDim);
        g.setFont (font (14.0f));
        g.drawText (label, r.removeFromLeft (labelW), juce::Justification::centredLeft);
        g.setColour (colour);
        g.setFont (font (14.0f, true));
        g.drawFittedText (value, r.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    };

    juce::StringArray normalSteps;
    for (const int x : d.normalForm)
        normalSteps.add (juce::String (x));
    row (juce::String::fromUTF8 ("Forme normale"), "[" + noteList (d.normalForm) + "]   (" + normalSteps.joinIntoString (" ") + ")");

    auto prime = utf8 (sets::formatPrimeForm (d.primeForm, n));
    if (d.forteOrderPrimeForm != d.primeForm)
        prime << juce::String::fromUTF8 ("   ·   Forte : ") << utf8 (sets::formatPrimeForm (d.forteOrderPrimeForm, n));
    row (juce::String::fromUTF8 ("Forme première"), prime);
    row (juce::String::fromUTF8 ("Vecteur d'intervalles"), utf8 (sets::formatVector (d.intervalVector)));

    {
        juce::String sym;
        const bool tSym = d.symmetry.transpositions.size() > 1, iSym = ! d.symmetry.inversions.empty();
        if (! tSym && ! iSym)
            sym = juce::String::fromUTF8 ("aucune (seulement T0)");
        else
        {
            if (tSym)
                sym << operationList (d.symmetry.transpositions, "");
            if (tSym && iSym)
                sym << juce::String::fromUTF8 ("  ·  ");
            if (iSym)
                sym << operationList (d.symmetry.inversions, "I");
        }
        row (juce::String::fromUTF8 ("Invariance"), sym, iSym || tSym ? kAxisColour : colours::text);
    }

    if (k > 1 && k < n)
    {
        // Transposition / inversion keeping the most notes (T0 left out).
        auto best = [] (const std::vector<int>& counts, bool skipZero, std::vector<int>& which)
        {
            int top = -1;
            for (int i = skipZero ? 1 : 0; i < static_cast<int> (counts.size()); ++i)
            {
                const int c = counts[static_cast<std::size_t> (i)];
                if (c > top) { top = c; which.clear(); }
                if (c == top) which.push_back (i);
            }
            return top;
        };
        std::vector<int> tBest, iBest;
        const int tTop = best (sets::transpositionCommonTones (set), true, tBest);
        const int iTop = best (sets::inversionCommonTones (set), false, iBest);
        if (tBest.size() > 4) tBest.resize (4);
        if (iBest.size() > 4) iBest.resize (4);
        juce::String text;
        text << operationList (tBest, "") << " (" << tTop << ")  ·  " << operationList (iBest, "I") << " (" << iTop << ")";
        row (juce::String::fromUTF8 ("Notes communes max."), text);
    }

    {
        const auto comp = sets::complement (set);
        juce::String text = comp.empty() ? juce::String ("ensemble vide") : className (comp);
        if (const auto name = sets::commonName (comp); ! name.empty())
            text << juce::String::fromUTF8 (" · ") << utf8 (name);
        if (! comp.empty() && sets::primeForm (comp) == d.primeForm)
            text << juce::String::fromUTF8 ("  (auto-complémentaire)");
        row (juce::String::fromUTF8 ("Complément"), text);
    }

    {
        juce::String text;
        if (zPartners.empty())
            text = zComplete ? juce::String ("aucune") : juce::String::fromUTF8 ("aucune trouvée (recherche limitée)");
        else
        {
            juce::StringArray parts;
            for (const auto& p : zPartners)
                parts.add (className (p) + " " + utf8 (sets::formatPrimeForm (sets::primeForm (p), n)));
            text = parts.joinIntoString (", ");
            if (! zComplete)
                text << juce::String::fromUTF8 (" ... (recherche limitée)");
        }
        row (juce::String::fromUTF8 ("Relation Z"), text, zPartners.empty() ? colours::text : colours::secondary);
    }

    area.removeFromTop (10.0f);

    // Charts: interval vector and Fourier magnitudes, side by side.
    {
        auto charts = area.removeFromTop (juce::jlimit (90.0f, 150.0f, area.getHeight() * 0.45f));
        auto left = charts.removeFromLeft (charts.getWidth() * 0.5f - 10.0f);
        charts.removeFromLeft (20.0f);

        std::vector<double> iv;
        std::vector<juce::String> ivLabels, ivAxis;
        double ivMax = 1.0;
        for (std::size_t i = 0; i < d.intervalVector.size(); ++i)
        {
            iv.push_back (d.intervalVector[i]);
            ivLabels.push_back (juce::String (d.intervalVector[i]));
            ivAxis.push_back (juce::String (i + 1));
            ivMax = std::max (ivMax, static_cast<double> (d.intervalVector[i]));
        }
        drawBars (g, left, iv, ivMax, colours::accent, juce::String::fromUTF8 ("Classes d'intervalles (pas)"), ivLabels, ivAxis);

        std::vector<double> rel;
        std::vector<juce::String> fLabels, fAxis;
        for (std::size_t i = 0; i < fourier.size(); ++i)
        {
            const double m = sets::maxFourierMagnitude (n, k, static_cast<int> (i) + 1);
            const double v = m > 0.0 ? fourier[i] / m : 0.0;
            rel.push_back (v);
            fLabels.push_back (juce::String (juce::roundToInt (v * 100.0)));
            const auto q = sets::fourierQuality (n, static_cast<int> (i) + 1);
            fAxis.push_back ("f" + juce::String (i + 1));
            juce::ignoreUnused (q);
        }
        drawBars (g, charts, rel, 1.0, kFourierColour,
                  juce::String::fromUTF8 ("Fourier |f(k)| en % du maximum"), fLabels, fAxis);
    }

    // Strongest Fourier qualities in words (12-TET).
    if (n == 12 && ! fourier.empty() && k > 1 && k < n)
    {
        std::vector<std::pair<double, int>> ranked;
        for (std::size_t i = 0; i < fourier.size(); ++i)
            ranked.push_back ({ fourier[i] / sets::maxFourierMagnitude (n, k, static_cast<int> (i) + 1), static_cast<int> (i) + 1 });
        std::sort (ranked.rbegin(), ranked.rend());
        juce::String text = juce::String::fromUTF8 ("Couleur dominante : ");
        text << utf8 (sets::fourierQuality (n, ranked[0].second)) << " (f" << ranked[0].second << ")";
        if (ranked.size() > 1 && ranked[1].first > 0.5)
            text << juce::String::fromUTF8 (", puis ") << utf8 (sets::fourierQuality (n, ranked[1].second))
                 << " (f" << ranked[1].second << ")";
        g.setColour (kFourierColour);
        g.setFont (font (13.0f));
        g.drawText (text, area.removeFromTop (20.0f), juce::Justification::centredLeft);
    }
    area.removeFromTop (6.0f);

    // Subset classes.
    for (const auto& [size, list] : subsetGroups)
    {
        if (list.empty() || area.getHeight() < 44.0f)
            break;
        g.setColour (colours::textDim);
        g.setFont (font (13.0f, true));
        g.drawText (juce::String::fromUTF8 ("Sous-ensembles de ") + juce::String (size) + " notes ("
                        + cardinalName (size) + juce::String::fromUTF8 (" contenus, nombre d'occurrences)"),
                    area.removeFromTop (18.0f), juce::Justification::centredLeft);
        area.removeFromTop (4.0f);

        float x = area.getX(), y = area.getY();
        const float chipH = 22.0f;
        g.setFont (font (13.0f));
        for (const auto& sub : list)
        {
            juce::String text = className (sub.primeForm) + juce::String::fromUTF8 (" ×") + juce::String (sub.count);
            if (const auto name = sets::commonName (sub.primeForm); ! name.empty())
                text << " " << utf8 (name).toLowerCase();
            const float w = juce::GlyphArrangement::getStringWidth (juce::Font (font (13.0f)), text) + 14.0f;
            if (x + w > area.getRight())
            {
                x = area.getX();
                y += chipH + 4.0f;
            }
            if (y + chipH > area.getBottom())
                break;
            const juce::Rectangle<float> chip (x, y, w, chipH);
            g.setColour (colours::dim.withAlpha (0.7f));
            g.fillRoundedRectangle (chip, 5.0f);
            g.setColour (colours::text);
            g.drawText (text, chip, juce::Justification::centred);
            x += w + 6.0f;
        }
        area.removeFromTop (juce::jmin (area.getHeight(), y + chipH + 12.0f - area.getY()));
    }
}

void SetTheoryWidget::paintProgression (juce::Graphics& g)
{
    chordBoxes.clear();
    auto area = progressionArea.toFloat();
    g.setColour (colours::panel);
    g.fillRoundedRectangle (area, 8.0f);
    area = area.reduced (10.0f, 6.0f);

    g.setColour (colours::textDim);
    g.setFont (font (12.0f, true));
    g.drawText (juce::String::fromUTF8 ("Progression : classe de chaque accord et opération vers le suivant (clic = analyser l'accord)"),
                area.removeFromTop (16.0f), juce::Justification::centredLeft);

    const auto& prog = state.getProgression();
    if (prog.empty())
    {
        g.setFont (font (13.0f));
        g.drawText (juce::String::fromUTF8 ("Aucun accord : composez une progression dans la carte tonale ou la composition."),
                    area, juce::Justification::centredLeft);
        return;
    }

    const int n = state.getDivisions();
    std::vector<theory::PitchClassSet> chordSets;
    for (const auto& c : prog)
    {
        auto s = theory::PitchClassSet::withDivisions (n);
        for (const int note : c.notes)
            s.insert (state.getTuning().pitchClassOf (note));
        chordSets.push_back (s);
    }
    const auto steps = sets::analyseSteps (chordSets);

    const float gap = 44.0f;
    const float boxW = juce::jlimit (58.0f, 110.0f,
                                     (area.getWidth() - gap * static_cast<float> (prog.size() - 1)) / static_cast<float> (prog.size()));
    float x = area.getX();
    for (std::size_t i = 0; i < prog.size(); ++i)
    {
        if (x + boxW > area.getRight())
            break;
        const juce::Rectangle<float> box (x, area.getY() + 2.0f, boxW, area.getHeight() - 4.0f);
        chordBoxes.push_back (box.toNearestInt());
        const bool selected = static_cast<int> (i) == state.getSelectedChordIndex();
        g.setColour (selected ? colours::accent.withAlpha (0.25f) : colours::dim.withAlpha (0.5f));
        g.fillRoundedRectangle (box, 6.0f);
        if (selected)
        {
            g.setColour (colours::accent);
            g.drawRoundedRectangle (box, 6.0f, 1.5f);
        }
        const auto symbol = prog[i].symbol.empty() ? prog[i].chord.symbol() : prog[i].symbol;
        g.setColour (colours::text);
        g.setFont (font (15.0f, true));
        g.drawText (utf8 (symbol), box.withHeight (box.getHeight() * 0.5f), juce::Justification::centred);
        g.setColour (colours::accent);
        g.setFont (font (13.0f));
        g.drawText (chordSets[i].empty() ? juce::String ("-") : className (chordSets[i]),
                    box.withTrimmedTop (box.getHeight() * 0.5f), juce::Justification::centred);

        if (i < steps.size() && x + boxW + gap + boxW <= area.getRight())
        {
            const auto& step = steps[i];
            auto label = utf8 (step.relation.label());
            if (label.length() > 9)
                label = label.upToFirstOccurrenceOf (" ou ", false, false);
            const juce::Rectangle<float> link (x + boxW, box.getY(), gap, box.getHeight());
            g.setColour (step.relation.sameClass ? colours::secondary : (label.isEmpty() ? colours::dim : kAxisColour));
            g.setFont (font (12.0f, true));
            g.drawText (label.isEmpty() ? juce::String::fromUTF8 ("·") : label, link.withHeight (link.getHeight() * 0.55f),
                        juce::Justification::centredBottom);
            g.setColour (colours::textDim);
            g.setFont (font (11.0f));
            g.drawText (juce::String::fromUTF8 ("→"), link.withTrimmedTop (link.getHeight() * 0.55f), juce::Justification::centredTop);
        }
        x += boxW + gap;
    }
}

//==============================================================================
void SetTheoryWidget::mouseDown (const juce::MouseEvent& e)
{
    for (std::size_t i = 0; i < chordBoxes.size(); ++i)
        if (chordBoxes[i].contains (e.getPosition()))
        {
            sourceBox.setSelectedId (sourceSelectedChord, juce::dontSendNotification);
            state.setSelectedChordIndex (static_cast<int> (i));
            refresh();
            return;
        }

    if (! circleArea.contains (e.getPosition()))
        return;

    const int n = state.getDivisions();
    for (int k = 0; k < n; ++k)
    {
        if (stepPosition (k).getDistanceFrom (e.position) > nodeRadius() + 2.0f)
            continue;

        // Start from what is shown, so clicking edits the displayed set.
        const theory::PitchClass pc (k, n);
        auto edited = set;
        edited.toggle (pc);
        if (sourceBox.getSelectedId() == sourceActive)
        {
            // Remove the manual notes of this step in any octave, or add it.
            auto manual = state.getManualNotes();
            const auto before = manual.size();
            manual.erase (std::remove_if (manual.begin(), manual.end(),
                                          [&] (int note) { return state.getTuning().pitchClassOf (note) == pc; }),
                          manual.end());
            if (manual.size() == before)
                manual.push_back (state.getTuning().noteOf (pc, 4));
            state.setManualNotes (manual);
            refresh();
        }
        else
        {
            showSet (edited);
        }
        return;
    }
}

} // namespace mbox
