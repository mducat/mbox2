#include "MotifVariationsPanel.h"

#include "../SectionMenu.h"
#include "../Widget.h"

#include <algorithm>
#include <cctype>

namespace mbox::composition
{

namespace
{
    constexpr int kRowHeight = 27, kTextHeight = 32;
    constexpr int kSettingsHeight = 7 * kRowHeight + kTextHeight;
    constexpr int kCardHeight = 84, kCardGap = 5;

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

    addAndMakeVisible (cardsView);
    updateButtons();
}

void MotifVariationsPanel::setMotif (theory::Motif m, bool isBass, const juce::String& place)
{
    const bool same = m == motif && isBass == bass;
    motif = std::move (m);
    bass = isBass;
    where = place;
    if (! same)
        chosen = -1;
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
    if (onHeightChanged)
        onHeightChanged();
}

void MotifVariationsPanel::updateButtons()
{
    const bool has = juce::isPositiveAndBelow (chosen, static_cast<int> (variations.size()));
    replaceButton.setEnabled (has);
    afterButton.setEnabled (has);
}

int MotifVariationsPanel::heightForWidth (int) const
{
    const int rows = (static_cast<int> (variations.size()) + 1) / 2;
    return kSettingsHeight + juce::jmax (1, rows) * (kCardHeight + kCardGap);
}

void MotifVariationsPanel::resized()
{
    auto area = getLocalBounds();
    const auto nextRow = [&area] { return area.removeFromTop (kRowHeight).reduced (0, 2); };

    auto row = nextRow(); // the motif's place, painted, and "x"
    closeButton.setBounds (row.removeFromRight (24));
    row = nextRow();
    playMotifButton.setBounds (row.removeFromLeft (76));
    row.removeFromLeft (6);
    withChordsToggle.setBounds (row);
    row = nextRow();
    intervalLabel.setBounds (row.removeFromLeft (62));
    intervalBox.setBounds (row.withTrimmedLeft (4));
    row = nextRow();
    copiesLabel.setBounds (row.removeFromLeft (62));
    row.removeFromLeft (4);
    copiesBox.setBounds (row.removeFromLeft (54));
    row.removeFromLeft (4);
    directionBox.setBounds (row);
    area.removeFromTop (4);
    replaceButton.setBounds (nextRow());
    afterButton.setBounds (nextRow());
    layoutCards();
}

void MotifVariationsPanel::layoutCards()
{
    cardsView.setBounds (getLocalBounds().withTrimmedTop (kSettingsHeight));
    const int width = (cardsView.getWidth() - kCardGap) / 2;
    cardBounds.clear();
    for (int i = 0; i < static_cast<int> (variations.size()); ++i)
        cardBounds.push_back ({ (i % 2) * (width + kCardGap), (i / 2) * (kCardHeight + kCardGap), width, kCardHeight });
    cardsView.repaint();
}

juce::String MotifVariationsPanel::explanation (int index) const
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (variations.size())))
        return {};
    const auto& v = variations[static_cast<std::size_t> (index)];
    return utf8 (v.name) + " : " + utf8 (v.description);
}

void MotifVariationsPanel::paint (juce::Graphics& g)
{
    g.setColour (bass ? bassInk : melodyInk);
    g.setFont (juce::FontOptions (12.0f));
    g.drawFittedText (where, getLocalBounds().removeFromTop (kRowHeight).withTrimmedRight (28), juce::Justification::centredLeft, 1, 0.75f);

    g.setColour (colours::textDim);
    drawSectionText (g, variations.empty() ? juce::String::fromUTF8 ("Aucune variation pour ce motif.")
                                         : juce::String::fromUTF8 ("Clic : écouter  ·  double-clic : remplacer\nMaj + clic : étendre la sélection"),
                     getLocalBounds().withTrimmedTop (kSettingsHeight - kTextHeight).removeFromTop (kTextHeight));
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

        g.setColour (colours::panel.brighter (isHovered ? 0.2f : 0.08f));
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
    cardsView.setTooltip (explanation (index));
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
