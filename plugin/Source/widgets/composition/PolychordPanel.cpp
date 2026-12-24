#include "PolychordPanel.h"

#include "ChordScalePanel.h"
#include "../SectionMenu.h"
#include "../SoundSupport.h"
#include "../Widget.h"

#include <algorithm>

namespace mbox::composition
{

namespace
{
    constexpr int kButtonsHeight = 26, kHeaderHeight = 32, kTop = kButtonsHeight + 5 + kHeaderHeight + 4;
    constexpr int kCardHeight = 84, kCardGap = 5, kRoundSize = 20, kFractionWidth = 58;

    const juce::Colour chordToneColour { 0xff4fc3f7 };
    const juce::Colour tensionColour   { 0xff81c784 };
    const juce::Colour outsideColour   { 0xffffb74d };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    /** Soft (green) to harsh (red). */
    juce::Colour colourForTension (double tension)
    {
        return juce::Colour (0xff81c784).interpolatedWith (juce::Colour (0xffef5350), static_cast<float> (juce::jlimit (0.0, 1.0, tension)));
    }

    /** The numeral once the chord has its seventh: "V" -> "V7", "I" -> "IM7"; figures already there stay. */
    std::string numeralWithSeventh (std::string numeral, const theory::Chord& before, const theory::Chord& after)
    {
        if (before == after || numeral.empty())
            return numeral;
        const auto end = std::min (numeral.find ('/'), numeral.size());
        if (numeral.find_first_not_of ("bB#IViv") < end)
            return numeral;
        return numeral.insert (end, &after.quality() == &theory::chords::major7 ? "M7" : "7");
    }
} // namespace

PolychordPanel::PolychordPanel (AppState& s) : state (s)
{
    for (auto* b : { &structuresButton, &polychordsButton })
    {
        b->setClickingTogglesState (false);
        addAndMakeVisible (*b);
    }
    structuresButton.setTooltip (juce::String::fromUTF8 ("Structures supérieures : des triades faites des tensions de l'accord. "
                                                         "Elles l'enrichissent sans changer sa fonction (E sur G7 = G13(b9))."));
    polychordsButton.setTooltip (juce::String::fromUTF8 ("Polyaccords : n'importe quelle triade par-dessus l'accord complet, "
                                                         "de la plus douce à la plus dure (F#|C, l'accord de Pétrouchka)."));
    structuresButton.onClick = [this] { setKind (theory::StackKind::UpperStructure); };
    polychordsButton.onClick = [this] { setKind (theory::StackKind::Polychord); };
    addAndMakeVisible (cardsView);
    refresh();
}

void PolychordPanel::setKind (theory::StackKind newKind)
{
    if (kind != newKind)
    {
        kind = newKind;
        refresh();
    }
}

int PolychordPanel::selectedChord() const
{
    const int size = static_cast<int> (state.getProgression().size());
    const int selected = state.getSelectedChordIndex();
    return juce::isPositiveAndBelow (selected, size) ? selected : (size > 0 ? 0 : -1);
}

void PolychordPanel::refresh()
{
    structuresButton.setToggleState (kind == theory::StackKind::UpperStructure, juce::dontSendNotification);
    polychordsButton.setToggleState (kind == theory::StackKind::Polychord, juce::dontSendNotification);

    cards.clear();
    hovered = heard = -1;
    cardsView.setTooltip ({});

    const auto& progression = state.getProgression();
    if (const int selected = selectedChord(); selected < 0)
    {
        contextText = juce::String::fromUTF8 ("Ajoutez des accords pour leur superposer des triades.");
    }
    else
    {
        const auto at = static_cast<std::size_t> (selected);
        const auto& current = progression[at];
        const auto choice = theory::progressionChordScales (chordScaleRequest (state, ! melodyShown || melodyShown()))[at];
        const auto bass = current.notes.empty() ? std::nullopt : std::optional (current.notes.front());
        const auto previous = selected > 0 ? progression[at - 1].notes : std::vector<int> {};
        const auto onTop = theory::upperTriadOf (current.chord, current.notes);
        const bool isPolychord = current.symbol.find ('|') != std::string::npos;

        for (auto& s : kind == theory::StackKind::Polychord ? theory::polychords (current.chord, choice.context, bass)
                                                            : theory::upperStructures (current.chord, choice.context, bass))
        {
            Card card { std::move (s), {}, 0, false, {}, {}, {} };
            card.voicing = theory::smoothestVoicing (card.chord, previous);
            const auto& c = card.chord;
            const auto flatRoot = c.lower.root().name (true);
            const bool flats = flatRoot.ends_with ('b') && c.lowerName.starts_with (flatRoot);
            card.title = kind == theory::StackKind::Polychord
                           ? "= " + theory::describeChord (theory::PitchClassSet::fromNotes (c.voicings.front(), state.getDivisions()), c.lower.root(), flats)
                           : c.symbol;
            card.inPlace = onTop && onTop->pitchClasses() == card.chord.upper.pitchClasses()
                        && isPolychord == (kind == theory::StackKind::Polychord);
            if (card.inPlace)
                for (std::size_t v = 0; v < card.chord.voicings.size(); ++v)
                    if (card.chord.voicings[v] == current.notes)
                        card.voicing = static_cast<int> (v);
            cards.push_back (std::move (card));
        }
        contextText = "Sur " + utf8 (current.symbol) + " : " + utf8 (choice.contextLabel);
    }

    layoutCards();
    repaint();
    if (onHeightChanged)
        onHeightChanged();
}

int PolychordPanel::heightForWidth (int) const
{
    return kTop + juce::jmax (1, static_cast<int> (cards.size())) * (kCardHeight + kCardGap) - kCardGap;
}

void PolychordPanel::layoutCards()
{
    cardsView.setBounds (getLocalBounds().withTrimmedTop (kTop));
    int y = 0;
    for (auto& c : cards)
    {
        c.bounds = { 0, y, cardsView.getWidth(), kCardHeight };
        c.insertBounds = c.bounds.withTrimmedLeft (c.bounds.getWidth() - kRoundSize - 5).withTrimmedTop (5).withSize (kRoundSize, kRoundSize);
        c.turnBounds = c.insertBounds.translated (0, kRoundSize + 5);
        y += kCardHeight + kCardGap;
    }
    cardsView.repaint();
}

void PolychordPanel::resized()
{
    auto buttons = getLocalBounds().removeFromTop (kButtonsHeight);
    structuresButton.setBounds (buttons.removeFromLeft ((buttons.getWidth() - 5) / 2));
    buttons.removeFromLeft (5);
    polychordsButton.setBounds (buttons);
    layoutCards();
}

void PolychordPanel::paint (juce::Graphics& g)
{
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (colours::textDim);
    drawSectionText (g, contextText + (cards.empty() ? juce::String() : juce::String::fromUTF8 ("\nClic : écouter  ·  ↻ : renverser  ·  + : écrire")),
                     getLocalBounds().withTrimmedTop (kButtonsHeight + 5).removeFromTop (kHeaderHeight));
    if (cards.empty() && selectedChord() >= 0)
        g.drawFittedText (juce::String::fromUTF8 ("Aucune structure supérieure pour cet accord. Essayez les polyaccords."),
                          cardsView.getBounds().removeFromTop (kCardHeight), juce::Justification::topLeft, 2);
}

void PolychordPanel::Cards::paint (juce::Graphics& g)
{
    const auto clip = g.getClipBounds();
    for (std::size_t i = 0; i < panel.cards.size(); ++i)
        if (panel.cards[i].bounds.intersects (clip))
            paintCard (g, panel.cards[i], static_cast<int> (i) == panel.hovered, static_cast<int> (i) == panel.heard);
}

void PolychordPanel::Cards::paintCard (juce::Graphics& g, const Card& card, bool isHovered, bool isHeard) const
{
    const auto& s = card.chord;
    const auto colour = colourForTension (s.tension);
    const auto r = card.bounds.toFloat().reduced (0.5f);
    g.setColour (colours::panel.brighter (isHovered ? 0.2f : 0.08f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (isHeard || card.inPlace ? colours::accent : colours::accent.withAlpha (0.25f));
    g.drawRoundedRectangle (r, 5.0f, isHeard || card.inPlace ? 2.0f : 1.0f);

    // Tension along the bottom, from soft to harsh.
    const auto bar = card.bounds.toFloat().reduced (6.0f, 0.0f).removeFromBottom (5.0f).withTrimmedBottom (2.0f);
    g.setColour (colours::dim);
    g.fillRoundedRectangle (bar, 1.5f);
    g.setColour (colour);
    g.fillRoundedRectangle (bar.withWidth (juce::jmax (3.0f, bar.getWidth() * static_cast<float> (s.tension))), 1.5f);

    auto content = card.bounds.reduced (7, 5).withTrimmedBottom (6);

    // The two chords, one over the other.
    auto fraction = content.removeFromLeft (kFractionWidth);
    const auto line = fraction.getCentre().toFloat();
    g.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    g.setColour (colours::text);
    g.drawFittedText (utf8 (s.upperName), fraction.removeFromTop (fraction.getHeight() / 2).withTrimmedBottom (2), juce::Justification::centredBottom, 1, 0.6f);
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawFittedText (utf8 (s.lowerName), fraction.withTrimmedTop (3), juce::Justification::centredTop, 1, 0.6f);
    g.setColour (colours::accent);
    g.fillRect (juce::Rectangle<float> (kFractionWidth - 14.0f, 1.5f).withCentre (line));

    content.removeFromLeft (8);
    content.removeFromRight (kRoundSize + 4);

    // The name of the whole.
    auto top = content.removeFromTop (19);
    if (card.inPlace)
    {
        const auto badge = top.removeFromRight (50).reduced (0, 2);
        g.setColour (colours::accent.withAlpha (0.25f));
        g.fillRoundedRectangle (badge.toFloat(), 3.0f);
        g.setColour (colours::accent);
        g.setFont (juce::FontOptions (10.5f));
        g.drawText ("en place", badge, juce::Justification::centred);
    }
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
    g.drawFittedText (utf8 (card.title), top, juce::Justification::centredLeft, 1, 0.6f);

    // The notes of the triad: degree over the chord, then name.
    content.removeFromTop (2);
    auto chips = content.removeFromTop (30);
    for (const auto& t : s.tones)
    {
        const auto chip = chips.removeFromLeft (juce::jmin (32, chips.getWidth())).toFloat();
        chips.removeFromLeft (4);
        const auto chipColour = t.chordTone ? chordToneColour : t.outsideKey ? outsideColour : tensionColour;
        g.setColour (chipColour.withAlpha (t.chordTone ? 0.85f : 0.12f));
        g.fillRoundedRectangle (chip, 3.0f);
        g.setColour (chipColour.withAlpha (0.9f));
        g.drawRoundedRectangle (chip.reduced (0.5f), 3.0f, 1.0f);
        auto inner = chip.toNearestInt();
        g.setColour (t.chordTone ? colours::background : chipColour.brighter (0.3f));
        g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
        g.drawFittedText (utf8 (t.label), inner.removeFromTop (inner.getHeight() / 2 + 1), juce::Justification::centredBottom, 1, 0.6f);
        g.setColour (t.chordTone ? colours::background.withAlpha (0.8f) : colours::textDim);
        g.setFont (juce::FontOptions (10.0f));
        g.drawFittedText (utf8 (t.name), inner, juce::Justification::centredTop, 1, 0.6f);
    }

    content.removeFromTop (3);
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (s.melodyClash ? outsideColour : colours::textDim);
    g.drawFittedText (s.melodyClash ? juce::String::fromUTF8 ("♪ frotte contre la mélodie")
                                    : utf8 (s.scaleName.empty() ? s.summary : s.scaleName),
                      content.withTrimmedRight (-kRoundSize), juce::Justification::topLeft, 1, 0.7f);

    // "+" writes, "↻" turns the triad.
    for (const auto& [bounds, isPlus] : { std::pair { card.insertBounds, true }, std::pair { card.turnBounds, false } })
    {
        const auto round = bounds.toFloat();
        g.setColour (isHovered ? colours::accent : colours::dim);
        g.fillEllipse (round);
        const auto ink = isHovered ? colours::background : colours::text;
        g.setColour (ink);
        if (isPlus)
        {
            g.fillRect (juce::Rectangle<float> (9.0f, 2.0f).withCentre (round.getCentre()));
            g.fillRect (juce::Rectangle<float> (2.0f, 9.0f).withCentre (round.getCentre()));
        }
        else
            drawIcon (g, Icon::refresh, round.reduced (3.5f), ink);
    }
}

int PolychordPanel::Cards::cardAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < panel.cards.size(); ++i)
        if (panel.cards[i].bounds.contains (p))
            return static_cast<int> (i);
    return -1;
}

void PolychordPanel::Cards::mouseMove (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    panel.setHovered (i);
    setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (i < 0)
        return;
    const auto& card = panel.cards[static_cast<std::size_t> (i)];
    setTooltip (card.insertBounds.expanded (2).contains (e.getPosition()) ? juce::String::fromUTF8 ("Écrire cet accord dans la progression")
                : card.turnBounds.expanded (2).contains (e.getPosition()) ? juce::String::fromUTF8 ("Renversement suivant de la triade du haut")
                                                                          : utf8 (card.chord.reason));
}

void PolychordPanel::Cards::mouseExit (const juce::MouseEvent&) { panel.setHovered (-1); }

void PolychordPanel::Cards::mouseDown (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    if (i < 0)
        return;
    const auto& card = panel.cards[static_cast<std::size_t> (i)];
    if (card.insertBounds.expanded (2).contains (e.getPosition()))
        panel.write (i);
    else if (card.turnBounds.expanded (2).contains (e.getPosition()))
        panel.turn (i);
    else
        panel.play (i);
}

void PolychordPanel::Cards::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    if (i < 0)
        return;
    const auto& card = panel.cards[static_cast<std::size_t> (i)];
    if (! card.insertBounds.expanded (2).contains (e.getPosition()) && ! card.turnBounds.expanded (2).contains (e.getPosition()))
        panel.write (i);
}

void PolychordPanel::setHovered (int index)
{
    if (index == hovered)
        return;
    hovered = index;
    if (index < 0)
        cardsView.setTooltip ({});
    cardsView.repaint();
}

void PolychordPanel::play (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;
    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);

    // The chord below, the triad on top of it, then where the progression goes.
    const auto& card = cards[static_cast<std::size_t> (index)];
    const auto& notes = card.chord.voicings[static_cast<std::size_t> (card.voicing)];
    const auto split = notes.end() - 3;
    const double triadAt = 0.6, nextAt = 2.4;
    playNotes (*this, state, { notes.begin(), split }, std::nullopt, 0.65f, 0.0, nextAt - 0.05);
    playNotes (*this, state, { split, notes.end() }, std::nullopt, 0.75f, triadAt, nextAt - triadAt - 0.05);
    const auto& progression = state.getProgression();
    if (const auto next = static_cast<std::size_t> (selectedChord()) + 1; next < progression.size())
        playNotes (*this, state, progression[next].notes, std::nullopt, 0.7f, nextAt, 1.8);

    heard = index;
    cardsView.repaint();
}

void PolychordPanel::turn (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;
    auto& card = cards[static_cast<std::size_t> (index)];
    card.voicing = (card.voicing + 1) % static_cast<int> (card.chord.voicings.size());
    if (card.inPlace)
        write (index); // turned where it stands
    else
        play (index);
}

void PolychordPanel::write (int index)
{
    const int selected = selectedChord();
    if (selected < 0 || ! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;

    const auto card = cards[static_cast<std::size_t> (index)]; // refresh() rebuilds the cards
    if (onWillPlay)
        onWillPlay();

    auto chord = state.getProgression()[static_cast<std::size_t> (selected)];
    chord.degree = numeralWithSeventh (chord.degree, chord.chord, card.chord.lower);
    chord.chord = card.chord.lower;
    chord.notes = card.chord.voicings[static_cast<std::size_t> (card.voicing)];
    chord.symbol = card.chord.symbol;
    chord.omitted = card.chord.omitted;
    {
        const AppState::NamedUndoStep step (state, kind == theory::StackKind::Polychord ? "\xc3\xa9""crire un polyaccord"
                                                                                       : "\xc3\xa9""crire une structure sup\xc3\xa9rieure");
        state.replaceChord (selected, chord);
        state.setSelectedChordIndex (selected);
    }
    if (onWritten)
        onWritten();
    playNotes (*this, state, chord.notes, std::nullopt, 0.75f, 0.0, 2.0);
}

} // namespace mbox::composition
