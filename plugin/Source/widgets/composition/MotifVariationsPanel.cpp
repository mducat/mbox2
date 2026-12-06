#include "MotifVariationsPanel.h"

#include "../Widget.h"

#include <algorithm>
#include <cctype>

namespace mbox::composition
{

namespace
{
    constexpr int kHeaderHeight = 24, kTextHeight = 18, kFooterHeight = 26;
    constexpr int kCardWidth = 138, kCardGap = 6;

    const juce::Colour melodyInk { 0xff81c784 }, bassInk { 0xffffb74d };

    juce::Colour kindColour (const theory::MotifVariation& v)
    {
        using K = theory::MotifVariationKind;
        switch (v.kind)
        {
            case K::inversion:
            case K::retrogradeInversion: return juce::Colour (0xffba68c8); // purple: mirrors
            case K::retrograde:          return juce::Colour (0xfff06292); // pink
            case K::augmentation:
            case K::diminution:          return juce::Colour (0xff4fc3f7); // blue: rhythm
            case K::sequence:            return juce::Colour (0xffffd54f); // yellow
            case K::transposition:       return juce::Colour (0xff81c784); // green
        }
        return colours::accent;
    }

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    void styleLabel (juce::Label& l, const char* text)
    {
        l.setText (juce::String::fromUTF8 (text), juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, colours::textDim);
        l.setJustificationType (juce::Justification::centredRight);
        l.setFont (juce::FontOptions (12.0f));
    }
} // namespace

MotifVariationsPanel::MotifVariationsPanel (AppState& s) : state (s)
{
    styleLabel (intervalLabel, "Intervalle");
    styleLabel (copiesLabel, "Fois");
    addAndMakeVisible (intervalLabel);
    addAndMakeVisible (copiesLabel);

    intervalBox.setTooltip (juce::String::fromUTF8 ("Intervalle des séquences et des transpositions, en degrés de la gamme"));
    directionBox.addItem ("Montant", 1);
    directionBox.addItem ("Descendant", 2);
    directionBox.setSelectedId (1, juce::dontSendNotification);
    directionBox.setTooltip (juce::String::fromUTF8 ("Sens des séquences et des transpositions"));
    for (int c = 2; c <= 6; ++c)
        copiesBox.addItem (juce::String (c), c);
    copiesBox.setSelectedId (3, juce::dontSendNotification);
    copiesBox.setTooltip (juce::String::fromUTF8 ("Nombre d'énoncés du motif dans une séquence (le motif compris)"));
    for (auto* box : { &intervalBox, &directionBox, &copiesBox })
    {
        box->onChange = [this] { refresh(); };
        addAndMakeVisible (*box);
    }

    playMotifButton.setTooltip (juce::String::fromUTF8 ("Écouter le motif sélectionné"));
    playMotifButton.onClick = [this]
    {
        if (onPlay && ! motif.empty())
            onPlay (motif, withChordsToggle.getToggleState());
    };
    addAndMakeVisible (playMotifButton);

    replaceButton.setTooltip (juce::String::fromUTF8 ("Écrit la variation choisie à la place du motif (double-clic sur une carte)"));
    replaceButton.onClick = [this] { insert (chosen, Placement::replace); };
    afterButton.setTooltip (juce::String::fromUTF8 ("Écrit la variation choisie juste après le motif, à la place des notes qui y étaient"));
    afterButton.onClick = [this] { insert (chosen, Placement::after); };
    addAndMakeVisible (replaceButton);
    addAndMakeVisible (afterButton);

    withChordsToggle.setToggleState (true, juce::dontSendNotification);
    withChordsToggle.setTooltip (juce::String::fromUTF8 ("Joue les accords de la progression sous le motif ou la variation écoutés"));
    withChordsToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    addAndMakeVisible (withChordsToggle);

    closeButton.setTooltip (juce::String::fromUTF8 ("Désélectionner le motif"));
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);

    viewport.setViewedComponent (&cardsView, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);
    updateButtons();
}

void MotifVariationsPanel::setMotif (theory::Motif m, bool isBass, const juce::String& place)
{
    const bool same = m == motif && isBass == bass;
    motif = std::move (m);
    bass = isBass;
    where = place;
    if (! same)
    {
        chosen = -1;
        viewport.setViewPosition (0, 0);
    }
    refresh();
}

void MotifVariationsPanel::refresh()
{
    // Interval names follow the size of the scale ("tierce" in a 7-note scale).
    const int size = state.getKey().numDegrees();
    const int previous = juce::jmax (1, intervalBox.getSelectedId());
    if (intervalBox.getNumItems() == 0 || intervalBox.getProperties()["size"] != juce::var (size))
    {
        intervalBox.clear (juce::dontSendNotification);
        for (int d = 1; d <= size; ++d)
            intervalBox.addItem (utf8 (size == 7 ? [] (int x) { auto n = theory::degreeIntervalName (x, 7); n[0] = static_cast<char> (std::toupper (n[0])); return n; } (d)
                                                 : theory::degreeIntervalName (d, size)),
                                 d);
        intervalBox.getProperties().set ("size", size);
        intervalBox.setSelectedId (juce::jlimit (1, size, previous), juce::dontSendNotification);
    }

    const int sign = directionBox.getSelectedId() == 2 ? -1 : 1;
    const theory::MotifVariationOptions options { sign * juce::jmax (1, intervalBox.getSelectedId()), juce::jmax (2, copiesBox.getSelectedId()) };
    variations = theory::motifVariations (motif, state.getKey(), options);
    if (chosen >= static_cast<int> (variations.size()))
        chosen = -1;
    hovered = -1;
    layoutCards();
    updateButtons();
    repaint();
}

void MotifVariationsPanel::updateButtons()
{
    const bool has = juce::isPositiveAndBelow (chosen, static_cast<int> (variations.size()));
    replaceButton.setEnabled (has);
    afterButton.setEnabled (has);
}

void MotifVariationsPanel::resized()
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (kHeaderHeight);
    closeButton.setBounds (header.removeFromRight (24).reduced (0, 2));
    header.removeFromRight (8);
    copiesBox.setBounds (header.removeFromRight (52).reduced (0, 2));
    copiesLabel.setBounds (header.removeFromRight (36));
    header.removeFromRight (6);
    directionBox.setBounds (header.removeFromRight (112).reduced (0, 2));
    header.removeFromRight (4);
    intervalBox.setBounds (header.removeFromRight (104).reduced (0, 2));
    intervalLabel.setBounds (header.removeFromRight (64));
    header.removeFromRight (8);
    playMotifButton.setBounds (header.removeFromRight (70).reduced (0, 2));

    auto footer = area.removeFromBottom (kFooterHeight);
    replaceButton.setBounds (footer.removeFromLeft (150).reduced (0, 2));
    footer.removeFromLeft (6);
    afterButton.setBounds (footer.removeFromLeft (170).reduced (0, 2));
    footer.removeFromLeft (12);
    withChordsToggle.setBounds (footer.removeFromLeft (150));

    area.removeFromTop (kTextHeight);
    viewport.setBounds (area.withTrimmedBottom (4));
    layoutCards();
}

void MotifVariationsPanel::layoutCards()
{
    const int height = juce::jmax (40, viewport.getHeight() - viewport.getScrollBarThickness() - 2);
    cardBounds.clear();
    int x = 0;
    for (std::size_t i = 0; i < variations.size(); ++i)
    {
        cardBounds.push_back ({ x, 0, kCardWidth, height });
        x += kCardWidth + kCardGap;
    }
    cardsView.setSize (juce::jmax (x - kCardGap, viewport.getWidth()), height);
    cardsView.repaint();
}

void MotifVariationsPanel::paint (juce::Graphics& g)
{
    auto area = getLocalBounds();
    auto header = area.removeFromTop (kHeaderHeight);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (juce::String::fromUTF8 ("Variations du motif"), header.removeFromLeft (148), juce::Justification::centredLeft);
    g.setColour (bass ? bassInk : melodyInk);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (where, header.withTrimmedRight (playMotifButton.getWidth() + 300), juce::Justification::centredLeft, true);

    // The hovered (or chosen) variation's explanation.
    auto text = area.removeFromTop (kTextHeight);
    const int shown = hovered >= 0 ? hovered : chosen;
    g.setFont (juce::FontOptions (12.0f));
    if (juce::isPositiveAndBelow (shown, static_cast<int> (variations.size())))
    {
        const auto& v = variations[static_cast<std::size_t> (shown)];
        g.setColour (kindColour (v));
        const auto name = utf8 (v.name) + " : ";
        const int nameWidth = juce::jmin (text.getWidth() / 3, juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), name) + 2);
        g.drawText (name, text.removeFromLeft (nameWidth), juce::Justification::centredLeft, true);
        g.setColour (colours::text);
        g.drawText (utf8 (v.description), text, juce::Justification::centredLeft, true);
    }
    else
    {
        g.setColour (colours::textDim);
        g.drawText (juce::String::fromUTF8 ("Clic : écouter  ·  double-clic : remplacer le motif  ·  Maj + clic / Maj + ← → : étendre la sélection"),
                    text, juce::Justification::centredLeft, true);
    }

    if (variations.empty())
    {
        g.setColour (colours::textDim);
        g.drawText (juce::String::fromUTF8 ("Aucune variation pour ce motif."), viewport.getBounds(), juce::Justification::centredLeft);
    }
}

void MotifVariationsPanel::Cards::paint (juce::Graphics& g)
{
    const auto& motif = panel.motif;
    const auto ink = panel.bass ? bassInk : melodyInk;
    if (motif.empty())
        return;
    const int origin = std::min_element (motif.begin(), motif.end(), [] (const auto& a, const auto& b) { return a.start < b.start; })->start;

    for (std::size_t i = 0; i < panel.variations.size() && i < panel.cardBounds.size(); ++i)
    {
        const auto& v = panel.variations[i];
        const auto colour = kindColour (v);
        const bool isHovered = static_cast<int> (i) == panel.hovered;
        const bool isChosen = static_cast<int> (i) == panel.chosen;
        const auto bounds = panel.cardBounds[i];
        const auto r = bounds.toFloat().reduced (0.5f);

        g.setColour (colours::panel.brighter (isHovered ? 0.12f : 0.0f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (isChosen ? colour : colour.withAlpha (0.35f));
        g.drawRoundedRectangle (r, 5.0f, isChosen ? 2.0f : 1.0f);

        auto content = bounds.reduced (7, 5);
        g.setColour (colour);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawFittedText (utf8 (v.name), content.removeFromTop (16), juce::Justification::centredLeft, 1, 0.75f);
        content.removeFromTop (3);

        // Piano roll: the motif in grey behind, the variation in the line's colour.
        int low = motif.front().note, high = low, end = origin + theory::motif::span (motif);
        for (const auto* m : { &motif, &v.notes })
            for (const auto& n : *m)
            {
                low = std::min (low, n.note);
                high = std::max (high, n.note);
                end = std::max (end, n.end());
            }
        const auto roll = content.toFloat();
        g.setColour (colours::background.withAlpha (0.6f));
        g.fillRoundedRectangle (roll, 3.0f);
        const float rows = static_cast<float> (high - low + 1);
        const float rowHeight = juce::jmin (6.0f, (roll.getHeight() - 4.0f) / rows);
        const float rollTop = roll.getCentreY() - 0.5f * rowHeight * rows;
        const float tickWidth = (roll.getWidth() - 6.0f) / static_cast<float> (juce::jmax (1, end - origin));
        const auto noteRect = [&] (const theory::MotifNote& n)
        {
            return juce::Rectangle<float> (roll.getX() + 3.0f + static_cast<float> (n.start - origin) * tickWidth,
                                           rollTop + static_cast<float> (high - n.note) * rowHeight,
                                           juce::jmax (2.0f, static_cast<float> (n.length) * tickWidth - 1.0f),
                                           juce::jmax (2.0f, rowHeight - 0.5f));
        };
        // Bar lines of the motif's length, to see a sequence's statements.
        g.setColour (colours::dim);
        for (int t = origin + theory::motif::span (motif); t < end; t += juce::jmax (1, theory::motif::span (motif)))
        {
            const float x = roll.getX() + 3.0f + static_cast<float> (t - origin) * tickWidth;
            g.drawVerticalLine (juce::roundToInt (x), roll.getY() + 2.0f, roll.getBottom() - 2.0f);
        }
        g.setColour (colours::textDim.withAlpha (0.35f));
        for (const auto& n : motif)
            g.fillRect (noteRect (n));
        g.setColour (isHovered || isChosen ? ink.brighter (0.2f) : ink);
        for (const auto& n : v.notes)
            g.fillRoundedRectangle (noteRect (n), 1.0f);
    }
}

int MotifVariationsPanel::Cards::cardAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < panel.cardBounds.size(); ++i)
        if (panel.cardBounds[i].contains (p))
            return static_cast<int> (i);
    return -1;
}

void MotifVariationsPanel::Cards::mouseMove (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    panel.setHovered (i);
    setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void MotifVariationsPanel::Cards::mouseExit (const juce::MouseEvent&) { panel.setHovered (-1); }

void MotifVariationsPanel::Cards::mouseDown (const juce::MouseEvent& e)
{
    if (const int i = cardAt (e.getPosition()); i >= 0)
        panel.play (i);
}

void MotifVariationsPanel::Cards::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int i = cardAt (e.getPosition()); i >= 0)
        panel.insert (i, Placement::replace);
}

void MotifVariationsPanel::setHovered (int index)
{
    if (index == hovered)
        return;
    hovered = index;
    repaint();
    cardsView.repaint();
}

void MotifVariationsPanel::play (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (variations.size())))
        return;
    chosen = index;
    updateButtons();
    repaint();
    cardsView.repaint();
    if (onPlay)
        onPlay (variations[static_cast<std::size_t> (index)].notes, withChordsToggle.getToggleState());
}

void MotifVariationsPanel::insert (int index, Placement placement)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (variations.size())) || ! onInsert)
        return;
    const auto notes = variations[static_cast<std::size_t> (index)].notes; // the call changes the motif
    onInsert (notes, placement);
}

} // namespace mbox::composition
