#include "ChordScalePanel.h"

#include "TensionPanel.h"
#include "../SoundSupport.h"
#include "../SectionMenu.h"
#include "../Widget.h"

#include <mbox/theory/Modes.h>

#include <algorithm>

namespace mbox::composition
{

namespace
{
    constexpr int kHeaderHeight = 32, kCardHeight = 104, kChordHeight = 22, kChordsTitle = 24;
    constexpr int kCardGap = 5, kChipWidth = 27, kChipGap = 3, kOpenSize = 20;

    const juce::Colour chordToneColour { 0xff4fc3f7 };
    const juce::Colour tensionColour   { 0xff81c784 };
    const juce::Colour avoidColour     { 0xffef5350 };
    const juce::Colour characteristicColour { 0xffffb74d };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::String capitalised (const std::string& s)
    {
        auto text = utf8 (s);
        return text.substring (0, 1).toUpperCase() + text.substring (1);
    }

    /** "ré dorien" -> "dorien" when the note is the chord root already shown. */
    juce::String modeOnly (const theory::ChordScale& s)
    {
        const auto name = utf8 (s.name);
        const int space = name.indexOfChar (' ');
        return space > 0 ? name.substring (space + 1) : name;
    }
} // namespace

theory::ChordScaleRequest chordScaleRequest (const AppState& state, bool withMelody)
{
    const auto& progression = state.getProgression();
    const int n = state.getDivisions();

    theory::ChordScaleRequest request;
    request.home = functionalKey (state.getKey());
    for (const auto& pc : progression)
    {
        request.chords.push_back (pc.chord);
        request.basses.push_back (pc.notes.empty() ? std::nullopt : std::optional (theory::PitchClass::fromNote (pc.notes.front(), n)));
    }
    request.melody.resize (progression.size());
    if (withMelody)
        for (const auto& w : state.getWrittenLine (WrittenVoice::melody))
            if (juce::isPositiveAndBelow (w.chordIndex, static_cast<int> (progression.size())))
                request.melody[static_cast<std::size_t> (w.chordIndex)].push_back (theory::PitchClass::fromNote (w.note, n));
    return request;
}

ChordScalePanel::ChordScalePanel (AppState& s) : state (s)
{
    addAndMakeVisible (cardsView);
    refresh();
}

int ChordScalePanel::selectedChord() const
{
    const int size = static_cast<int> (state.getProgression().size());
    const int selected = state.getSelectedChordIndex();
    return juce::isPositiveAndBelow (selected, size) ? selected : (size > 0 ? 0 : -1);
}

const std::vector<theory::ChordScale>* ChordScalePanel::selectedScales() const
{
    const int selected = selectedChord();
    return juce::isPositiveAndBelow (selected, static_cast<int> (choices.size())) ? &choices[static_cast<std::size_t> (selected)].scales : nullptr;
}

void ChordScalePanel::refresh()
{
    auto request = chordScaleRequest (state, ! melodyShown || melodyShown());
    request.maxScales = 8;
    choices = theory::progressionChordScales (request);
    hovered = heard = hoveredChip = -1;
    layoutCards();
    layoutChords();
    repaint();
    if (onHeightChanged)
        onHeightChanged();
}

int ChordScalePanel::heightForWidth (int) const
{
    const auto* scales = selectedScales();
    if (scales == nullptr)
        return kHeaderHeight;
    const int shown = juce::jmax (1, static_cast<int> (scales->size()));
    const int rows = (static_cast<int> (choices.size()) + 1) / 2;
    return kHeaderHeight + 4 + shown * (kCardHeight + kCardGap) + kChordsTitle + rows * (kChordHeight + 4);
}

void ChordScalePanel::layoutChords()
{
    chordChips.clear();
    // Two columns, under the cards.
    const auto area = getLocalBounds().withTrimmedTop (cardsView.getBottom() + kChordsTitle);
    const int width = (area.getWidth() - 4) / 2;
    for (int i = 0; i < static_cast<int> (choices.size()); ++i)
        chordChips.push_back ({ area.getX() + (i % 2) * (width + 4), area.getY() + (i / 2) * (kChordHeight + 4), width, kChordHeight });
}

void ChordScalePanel::layoutCards()
{
    cards.clear();
    const auto* scales = selectedScales();
    const int count = scales != nullptr ? static_cast<int> (scales->size()) : 0;
    cardsView.setBounds (getLocalBounds().withTrimmedTop (kHeaderHeight + 4).withHeight (scales != nullptr ? juce::jmax (1, count) * (kCardHeight + kCardGap) : 0));
    for (int i = 0; i < count; ++i)
    {
        Card c;
        c.bounds = { 0, i * (kCardHeight + kCardGap), cardsView.getWidth(), kCardHeight };
        c.openBounds = c.bounds.withTrimmedLeft (c.bounds.getWidth() - kOpenSize - 4).withTrimmedTop (4).withSize (kOpenSize, kOpenSize);
        cards.push_back (c);
    }
    cardsView.repaint();
}

void ChordScalePanel::resized()
{
    layoutCards();
    layoutChords();
}

juce::String ChordScalePanel::explanation (int index) const
{
    const auto* scales = selectedScales();
    if (scales == nullptr || ! juce::isPositiveAndBelow (index, static_cast<int> (scales->size())))
        return {};
    const auto& s = (*scales)[static_cast<std::size_t> (index)];
    juce::String text = capitalised (s.name) + " : " + utf8 (s.reason);
    for (const auto& note : s.notes)
        if (note.role == theory::ChordScaleRole::Avoid)
            text << "\n" << utf8 (note.label) << juce::String::fromUTF8 (" \xc3\xa0 \xc3\xa9viter : ") << utf8 (note.avoidReason);
    return text;
}

void ChordScalePanel::paint (juce::Graphics& g)
{
    auto header = getLocalBounds().removeFromTop (kHeaderHeight);
    const int selected = selectedChord();
    const auto& progression = state.getProgression();
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (colours::textDim);

    if (selected < 0 || choices.empty())
    {
        g.drawFittedText (juce::String::fromUTF8 ("Ajoutez des accords pour voir quelle gamme jouer sur chacun."), header, juce::Justification::topLeft, 2, 0.8f);
        return;
    }

    const auto& choice = choices[static_cast<std::size_t> (selected)];
    drawSectionText (g, utf8 (progression[static_cast<std::size_t> (selected)].symbol) + " : " + utf8 (choice.contextLabel)
                          + juce::String::fromUTF8 ("  \xc2\xb7  r\xc3\xa9""f\xc3\xa9rence : ") + utf8 (choice.referenceLabel)
                          + juce::String::fromUTF8 ("\nClic : \xc3\xa9""couter  \xc2\xb7  \xe2\x86\x97 : ouvrir dans Modes et gammes"),
                     header);

    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("Tous les accords", getLocalBounds().withTrimmedTop (cardsView.getBottom()).removeFromTop (kChordsTitle), juce::Justification::centredLeft);

    // Every chord and its first scale.
    for (std::size_t i = 0; i < chordChips.size() && i < choices.size() && i < progression.size(); ++i)
    {
        const auto r = chordChips[i].toFloat();
        const bool isSelected = static_cast<int> (i) == selected;
        g.setColour (isSelected ? colours::accent.withAlpha (0.3f) : colours::panel.brighter (static_cast<int> (i) == hoveredChip ? 0.2f : 0.08f));
        g.fillRoundedRectangle (r, 4.0f);
        if (isSelected)
        {
            g.setColour (colours::accent);
            g.drawRoundedRectangle (r.reduced (0.5f), 4.0f, 1.2f);
        }
        auto text = chordChips[i].reduced (6, 0);
        const auto symbol = utf8 (progression[i].symbol);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        const int symbolWidth = juce::jmin (text.getWidth() / 2, juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), symbol) + 6);
        g.drawText (symbol, text.removeFromLeft (symbolWidth), juce::Justification::centredLeft, true);
        if (! choices[i].scales.empty())
        {
            g.setColour (isSelected ? colours::text : colours::textDim);
            g.setFont (juce::FontOptions (11.5f));
            g.drawFittedText (modeOnly (choices[i].scales.front()), text, juce::Justification::centredLeft, 1, 0.75f);
        }
    }
}

void ChordScalePanel::Cards::paint (juce::Graphics& g)
{
    const auto* scales = panel.selectedScales();
    if (scales == nullptr)
        return;
    if (scales->empty())
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawText (juce::String::fromUTF8 ("Aucune gamme ne contient cet accord dans ce temp\xc3\xa9rament."), getLocalBounds(), juce::Justification::centredLeft);
        return;
    }

    for (std::size_t i = 0; i < scales->size() && i < panel.cards.size(); ++i)
    {
        const auto& s = (*scales)[i];
        const auto& card = panel.cards[i];
        const bool isHovered = static_cast<int> (i) == panel.hovered;
        const bool isHeard = static_cast<int> (i) == panel.heard;
        auto r = card.bounds.toFloat().reduced (0.5f);

        g.setColour (colours::panel.brighter (isHovered ? 0.2f : 0.08f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (isHeard ? colours::accent : colours::accent.withAlpha (i == 0 ? 0.55f : 0.25f));
        g.drawRoundedRectangle (r, 5.0f, isHeard ? 2.0f : 1.0f);

        // Score bar along the bottom.
        const auto bar = card.bounds.toFloat().reduced (6.0f, 0.0f).removeFromBottom (5.0f).withTrimmedBottom (2.0f);
        g.setColour (colours::dim);
        g.fillRoundedRectangle (bar, 1.5f);
        g.setColour (colours::accent.withAlpha (0.8f));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * static_cast<float> (s.score)), 1.5f);

        auto content = card.bounds.reduced (7, 3).withTrimmedBottom (8);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (14.5f, juce::Font::bold));
        g.drawFittedText (capitalised (s.name), content.removeFromTop (19).withTrimmedRight (kOpenSize + 2), juce::Justification::centredLeft, 1, 0.6f);

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.5f));
        juce::String source = utf8 (s.source);
        if (s.omitsFifth)
            source << (source.isEmpty() ? "" : ", ") << "sans la quinte";
        if (s.melodyMisses > 0)
            source << (source.isEmpty() ? "" : "  ") << juce::String::fromUTF8 ("\xe2\x99\xaa manque ") << s.melodyMisses;
        g.drawFittedText (source.isEmpty() ? juce::String (" ") : source, content.removeFromTop (14), juce::Justification::centredLeft, 1, 0.75f);
        content.removeFromTop (3);

        // Notes: degree label above, note name below.
        auto chipsRow = content.removeFromTop (juce::jmin (32, content.getHeight()));
        const int noteCount = juce::jmax (1, static_cast<int> (s.notes.size()));
        const int chipWidth = juce::jmin (kChipWidth, (chipsRow.getWidth() - kChipGap * (noteCount - 1)) / noteCount);
        const auto names = theory::modes::noteNames (s.scale); // one letter per degree: Bb, not A#, for a b9
        for (std::size_t k = 0; k < s.notes.size(); ++k)
        {
            const auto& note = s.notes[k];
            const auto chip = chipsRow.removeFromLeft (chipWidth).toFloat();
            chipsRow.removeFromLeft (kChipGap);
            const auto colour = note.role == theory::ChordScaleRole::ChordTone ? chordToneColour
                              : note.role == theory::ChordScaleRole::Avoid     ? avoidColour
                                                                               : tensionColour;
            if (note.role == theory::ChordScaleRole::ChordTone)
            {
                g.setColour (colour.withAlpha (0.85f));
                g.fillRoundedRectangle (chip, 3.0f);
            }
            else
            {
                g.setColour (colour.withAlpha (0.12f));
                g.fillRoundedRectangle (chip, 3.0f);
                g.setColour (colour.withAlpha (0.9f));
                g.drawRoundedRectangle (chip.reduced (0.5f), 3.0f, 1.0f);
            }
            if (note.characteristic)
            {
                g.setColour (characteristicColour);
                g.drawRoundedRectangle (chip.expanded (1.0f), 3.5f, 1.6f);
            }

            const bool filled = note.role == theory::ChordScaleRole::ChordTone;
            auto inner = chip.toNearestInt();
            g.setColour (filled ? colours::background : colour.brighter (0.3f));
            g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
            g.drawFittedText (utf8 (note.label), inner.removeFromTop (inner.getHeight() / 2 + 1), juce::Justification::centredBottom, 1, 0.6f);
            g.setColour (filled ? colours::background.withAlpha (0.8f) : colours::textDim);
            g.setFont (juce::FontOptions (9.5f));
            g.drawFittedText (utf8 (k < names.size() ? names[k] : theory::modes::noteName (note.pitch)), inner, juce::Justification::centredTop, 1, 0.6f);

            if (note.role == theory::ChordScaleRole::Avoid)
            {
                g.setColour (avoidColour.withAlpha (0.9f));
                g.drawLine (chip.getX() + 3.0f, chip.getBottom() - 3.0f, chip.getRight() - 3.0f, chip.getY() + 3.0f, 1.2f);
            }
            if (note.inMelody)
            {
                g.setColour (characteristicColour);
                g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ chip.getCentreX(), chip.getBottom() + 4.0f }));
            }
        }

        // Tensions / avoid notes, in words.
        content.removeFromTop (6);
        if (content.getHeight() >= 12)
        {
            juce::String summary;
            const auto avoid = s.avoidLabels();
            summary << juce::String::fromUTF8 ("tensions ") << (s.tensionLabels().empty() ? juce::String::fromUTF8 ("\xe2\x80\x94") : utf8 (s.tensionLabels()));
            g.setFont (juce::FontOptions (11.0f));
            g.setColour (tensionColour);
            auto line = content.removeFromTop (14);
            const int w = juce::jmin (line.getWidth(), juce::GlyphArrangement::getStringWidthInt (g.getCurrentFont(), summary) + 8);
            g.drawText (summary, line.removeFromLeft (w), juce::Justification::centredLeft, true);
            g.setColour (avoid.empty() ? colours::textDim : avoidColour);
            g.drawFittedText (avoid.empty() ? juce::String::fromUTF8 ("aucune note \xc3\xa0 \xc3\xa9viter") : juce::String::fromUTF8 ("\xc3\xa9viter ") + utf8 (avoid),
                              line, juce::Justification::centredLeft, 1, 0.7f);
        }

        // "↗" open in the scale explorer.
        const auto open = card.openBounds.toFloat();
        g.setColour (isHovered ? colours::accent : colours::dim);
        g.fillEllipse (open);
        g.setColour (isHovered ? colours::background : colours::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (juce::String::fromUTF8 ("\xe2\x86\x97"), card.openBounds, juce::Justification::centred);
    }
}

int ChordScalePanel::Cards::cardAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < panel.cards.size(); ++i)
        if (panel.cards[i].bounds.contains (p))
            return static_cast<int> (i);
    return -1;
}

void ChordScalePanel::Cards::mouseMove (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    panel.setHovered (i);
    setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    const bool overOpen = i >= 0 && panel.cards[static_cast<std::size_t> (i)].openBounds.expanded (2).contains (e.getPosition());
    setTooltip (overOpen ? juce::String::fromUTF8 ("Ouvrir cette gamme dans Modes et gammes (sans changer la tonalit\xc3\xa9)") : panel.explanation (i));
}

void ChordScalePanel::Cards::mouseExit (const juce::MouseEvent&) { panel.setHovered (-1); }

void ChordScalePanel::Cards::mouseDown (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    if (i < 0)
        return;
    if (panel.cards[static_cast<std::size_t> (i)].openBounds.expanded (2).contains (e.getPosition()))
        panel.openInExplorer (i);
    else
        panel.play (i);
}

void ChordScalePanel::mouseMove (const juce::MouseEvent& e)
{
    int chip = -1;
    for (std::size_t i = 0; i < chordChips.size(); ++i)
        if (chordChips[i].contains (e.getPosition()))
            chip = static_cast<int> (i);
    if (chip != hoveredChip)
    {
        hoveredChip = chip;
        repaint();
    }
    setMouseCursor (chip >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void ChordScalePanel::mouseExit (const juce::MouseEvent&)
{
    if (hoveredChip >= 0)
    {
        hoveredChip = -1;
        repaint();
    }
}

void ChordScalePanel::mouseDown (const juce::MouseEvent& e)
{
    for (std::size_t i = 0; i < chordChips.size(); ++i)
        if (chordChips[i].contains (e.getPosition()))
        {
            state.setSelectedChordIndex (static_cast<int> (i));
            return;
        }
}

void ChordScalePanel::setHovered (int index)
{
    if (index == hovered)
        return;
    hovered = index;
    cardsView.repaint();
}

void ChordScalePanel::play (int index)
{
    const auto* scales = selectedScales();
    const int selected = selectedChord();
    if (scales == nullptr || ! juce::isPositiveAndBelow (index, static_cast<int> (scales->size())))
        return;

    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);

    const auto& s = (*scales)[static_cast<std::size_t> (index)];
    const auto& chordNotes = state.getProgression()[static_cast<std::size_t> (selected)].notes;
    const int n = state.getDivisions();

    // The chord, then the scale from the root above the chord's bass, held over a soft chord.
    playNotes (*this, state, chordNotes, std::nullopt, 0.7f, 0.0, 1.0);
    int root = 5 * n + s.scale.tonic().value();
    if (s.scale.tonic().value() * 2 > n)
        root -= n;
    const double step = 0.26, start = 1.15;
    const int count = static_cast<int> (s.notes.size());
    playNotes (*this, state, chordNotes, std::nullopt, 0.4f, start, step * (count + 1) + 0.8);
    for (int i = 0; i <= count; ++i)
    {
        const int note = root + (i == count ? n : s.notes[static_cast<std::size_t> (i)].steps);
        playNotes (*this, state, { note }, std::nullopt, 0.8f, start + step * i, i == count ? 1.0 : step * 1.3);
    }

    heard = index;
    repaint();
    cardsView.repaint();
}

void ChordScalePanel::openInExplorer (int index)
{
    const auto* scales = selectedScales();
    const int selected = selectedChord();
    if (scales == nullptr || ! juce::isPositiveAndBelow (index, static_cast<int> (scales->size())))
        return;

    const auto& s = (*scales)[static_cast<std::size_t> (index)];
    const auto& choice = choices[static_cast<std::size_t> (selected)];
    const auto caption = state.getProgression()[static_cast<std::size_t> (selected)].symbol + " (" + choice.contextLabel + ")";
    state.setExploredScale (s.scale, caption);

    if (auto* tabs = findParentComponentOfClass<juce::TabbedComponent>())
        for (int i = 0; i < tabs->getNumTabs(); ++i)
            if (tabs->getTabNames()[i] == "Modes et gammes")
                tabs->setCurrentTabIndex (i);
}

} // namespace mbox::composition
