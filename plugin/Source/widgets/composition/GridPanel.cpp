#include "GridPanel.h"

#include "../SectionMenu.h"
#include "../SoundSupport.h"
#include "../Widget.h"

#include <mbox/theory/Modes.h>

namespace mbox::composition
{

namespace
{
    constexpr int kRowHeight = 27, kSettingsRows = 6, kTextHeight = 32;
    constexpr int kProposals = 3, kCardGap = 5;
    constexpr int kCardPadding = 5, kCardTitle = 17;
    constexpr int kBarsPerLine = 4, kChordHeight = 14, kLineGap = 3, kSectionHeight = 13;
    const juce::Colour gridInk { 0xffba9bf0 };

    juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }
    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::String modeName (const theory::ScaleType& mode)
    {
        if (&mode == &theory::scales::major)
            return "majeur";
        if (&mode == &theory::scales::naturalMinor)
            return "mineur";
        return juce::String::fromUTF8 (mode.displayName().data(), static_cast<int> (mode.displayName().size())).toLowerCase();
    }
} // namespace

GridPanel::GridPanel (AppState& s) : state (s)
{
    const auto label = [this] (juce::Label& l, const char* text)
    {
        l.setText (utf8 (text), juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, colours::textDim);
        l.setJustificationType (juce::Justification::centredRight);
        l.setFont (juce::FontOptions (12.0f));
        addAndMakeVisible (l);
    };
    label (styleLabel, "Style");
    label (modeLabel, "Mode");
    label (lengthLabel, "Longueur");
    label (colourLabel, "Couleur");
    label (placeLabel, "Où");

    for (std::size_t i = 0; i < std::size (theory::kProgressionStyles); ++i)
        styleBox.addItem (theory::progressionStyleName (theory::kProgressionStyles[i]), static_cast<int> (i) + 1);
    styleBox.setSelectedId (1, juce::dontSendNotification);
    styleBox.setTooltip (utf8 ("Jazz : ii – V – I, anatole, blues, AABA. Pop : boucles de quatre accords, couplet et refrain. "
                               "Modal : autour de la note caractéristique du mode, sans V – I. "
                               "Baroque : marches, basses de lamento ou de folia, cadences chiffrées."));
    modeBox.setTooltip (utf8 ("Mode de la grille, sur la tonique de la tonalité choisie en haut de la fenêtre"));

    for (const int bars : theory::kProgressionLengths)
        lengthBox.addItem (juce::String (bars) + " mesures", bars);
    lengthBox.setSelectedId (8, juce::dontSendNotification);
    lengthBox.setTooltip (utf8 ("À partir de 16 mesures (12 en pop et en modal), la grille a plusieurs sections. Jazz : 12 mesures = un blues, 32 = un AABA."));

    colourBox.addItem ("Simple", 1);
    colourBox.addItem ("Courante", 2);
    colourBox.addItem ("Riche", 3);
    colourBox.setSelectedId (2, juce::dontSendNotification);
    colourBox.setTooltip (utf8 ("Les mêmes grilles, plus ou moins habillées : accords nus, couleurs habituelles du style, "
                                "ou substitutions, emprunts, accords de passage et extensions"));

    placeBox.addItem (utf8 ("À la fin"), static_cast<int> (Place::append));
    placeBox.addItem (utf8 ("Après l'accord sélectionné"), static_cast<int> (Place::afterSelected));
    placeBox.addItem (utf8 ("À la place de tout"), static_cast<int> (Place::replace));
    placeBox.setSelectedId (static_cast<int> (Place::append), juce::dontSendNotification);
    placeBox.setTooltip (utf8 ("Où écrire la grille. « À la place de tout » remplace la progression (Ctrl+Z pour la retrouver), "
                               "et règle aussi le mode de la tonalité et les sections du morceau."));

    styleBox.onChange = [this] { variantBase = 0; fillModes (state.getKey().type()); refresh(); };
    for (auto* box : { &modeBox, &lengthBox })
        box->onChange = [this] { variantBase = 0; refresh(); };
    colourBox.onChange = [this] { refresh(); };
    for (auto* box : { &styleBox, &modeBox, &lengthBox, &colourBox, &placeBox })
        addAndMakeVisible (*box);

    againButton.setTooltip (utf8 ("Trois autres grilles"));
    againButton.onClick = [this]
    {
        variantBase += 100; // past the variants skipped because they came out the same
        chosen = -1;
        refresh();
    };
    addAndMakeVisible (againButton);

    writeButton.setTooltip (utf8 ("Écrit la grille choisie dans la composition. Double-clic sur une grille : pareil."));
    writeButton.onClick = [this] { write (chosen); };
    addAndMakeVisible (writeButton);

    addAndMakeVisible (cardsView);
    fillModes (state.getKey().type());
    updateButtons();
}

// -- Generation ------------------------------------------------------------------

theory::ProgressionStyle GridPanel::style() const
{
    return theory::kProgressionStyles[static_cast<std::size_t> (juce::jlimit (1, static_cast<int> (std::size (theory::kProgressionStyles)), styleBox.getSelectedId()) - 1)];
}

const theory::ScaleType& GridPanel::mode() const
{
    const auto& modes = theory::progressionModes (style());
    return *modes[static_cast<std::size_t> (juce::jlimit (1, static_cast<int> (modes.size()), modeBox.getSelectedId()) - 1)];
}

void GridPanel::fillModes (const theory::ScaleType& wanted)
{
    const auto& modes = theory::progressionModes (style());
    const auto& closest = theory::closestProgressionMode (style(), wanted);
    const auto tonic = utf8 (theory::modes::noteName (state.getKey().tonic()));
    modeBox.clear (juce::dontSendNotification);
    for (std::size_t i = 0; i < modes.size(); ++i)
    {
        modeBox.addItem (tonic + " " + modeName (*modes[i]), static_cast<int> (i) + 1);
        if (modes[i] == &closest)
            modeBox.setSelectedId (static_cast<int> (i) + 1, juce::dontSendNotification);
    }
}

void GridPanel::refresh()
{
    stopPreview();

    // The mode follows the key when it changes, else it stays as chosen (its name may have changed).
    const auto& keyType = state.getKey().type();
    const auto* wanted = shownKeyType == &keyType ? &mode() : &keyType;
    shownKeyType = &keyType;
    fillModes (*wanted);

    placeBox.setItemEnabled (static_cast<int> (Place::afterSelected), state.getSelectedChord() != nullptr);
    if (state.getSelectedChord() == nullptr && placeBox.getSelectedId() == static_cast<int> (Place::afterSelected))
        placeBox.setSelectedId (static_cast<int> (Place::append), juce::dontSendNotification);

    theory::StyleProgressionSettings settings;
    settings.style = style();
    settings.mode = &mode();
    settings.bars = lengthBox.getSelectedId();
    settings.colour = static_cast<theory::ProgressionColour> (juce::jlimit (1, 3, colourBox.getSelectedId()) - 1);
    settings.variant = variantBase;

    proposals.clear();
    for (auto& grid : theory::generateStyleProgressions (settings, kProposals))
    {
        auto symbols = grid.symbols (state.getKey().tonic());
        proposals.push_back ({ std::move (grid), std::move (symbols) });
    }
    if (chosen >= static_cast<int> (proposals.size()))
        chosen = -1;
    hovered = -1;
    layoutCards();
    updateButtons();
    repaint();
    if (onHeightChanged)
        onHeightChanged();
}

int GridPanel::insertionIndex() const
{
    switch (static_cast<Place> (placeBox.getSelectedId()))
    {
        case Place::replace:       return 0;
        case Place::afterSelected: return state.getSelectedChordIndex() + 1;
        case Place::append:        break;
    }
    return static_cast<int> (state.getProgression().size());
}

std::vector<theory::RealisedGridChord> GridPanel::realise (const Proposal& p) const
{
    std::vector<int> previous;
    if (const int index = insertionIndex(); index > 0)
        previous = state.getProgression()[static_cast<std::size_t> (index - 1)].notes;
    return theory::realiseStyleProgression (p.grid, state.getKey().tonic(), state.getTimeSignature(), std::move (previous));
}

// -- Listening -------------------------------------------------------------------

void GridPanel::play (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (proposals.size())))
        return;
    const bool wasPlaying = playingCard == index;
    stopPreview();
    chosen = index;
    updateButtons();
    cardsView.repaint();
    if (wasPlaying)
        return;

    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);
    const double tick = (secondsPerQuarter ? secondsPerQuarter() : 0.5) / theory::kTicksPerQuarter;
    int at = 0;
    for (auto& c : realise (proposals[static_cast<std::size_t> (index)]))
    {
        playNotes (*this, state, std::move (c.notes), std::nullopt, 0.75f, at * tick, c.ticks * tick * 0.97);
        at += c.ticks;
    }
    if (! SoundSelector::chosenInstrument (*this))
        return; // muted: nothing to follow

    playingCard = index;
    barSeconds = state.getTimeSignature().barTicks() * tick;
    playStartMs = juce::Time::getMillisecondCounterHiRes();
    startTimerHz (20);
    timerCallback();
}

void GridPanel::stopPreview()
{
    if (playingCard < 0)
        return;
    stopTimer();
    playingCard = playingBar = -1;
    stopAllNotes (*this);
    cardsView.repaint();
}

void GridPanel::timerCallback()
{
    const int bar = static_cast<int> ((juce::Time::getMillisecondCounterHiRes() - playStartMs) / 1000.0 / juce::jmax (0.01, barSeconds));
    if (! juce::isPositiveAndBelow (playingCard, static_cast<int> (proposals.size()))
        || bar >= proposals[static_cast<std::size_t> (playingCard)].grid.bars)
    {
        // Over: the last chord rings on by itself.
        stopTimer();
        playingCard = playingBar = -1;
        cardsView.repaint();
        return;
    }
    if (bar != playingBar)
    {
        playingBar = bar;
        cardsView.repaint();
    }
}

// -- Writing ---------------------------------------------------------------------

void GridPanel::write (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (proposals.size())))
        return;
    stopPreview();
    if (onWillWrite)
        onWillWrite();

    chosen = index;
    const auto p = proposals[static_cast<std::size_t> (index)]; // writing refreshes the proposals
    const int at = insertionIndex();
    std::vector<ProgressionChord> chords;
    for (auto& c : realise (p))
        chords.push_back ({ c.chord, std::move (c.notes), c.numeral, c.symbol, c.ticks, {} });
    if (chords.empty())
        return;
    const int count = static_cast<int> (chords.size());

    const AppState::NamedUndoStep step (state, "écrire une grille");
    if (static_cast<Place> (placeBox.getSelectedId()) == Place::replace)
        state.clearProgression();
    const bool whole = state.getProgression().empty();
    if (whole && &theory::closestProgressionMode (p.grid.style, state.getKey().type()) != p.grid.mode)
        state.setKey (state.getKey().tonic(), *p.grid.mode);

    if (at >= static_cast<int> (state.getProgression().size()))
        state.appendChords (std::move (chords));
    else
        for (int k = 0; k < count; ++k)
            state.insertChord (at + k, std::move (chords[static_cast<std::size_t> (k)]));
    if (whole)
        state.setSections (theory::formSections (p.grid));
    state.setSelectedChordIndex (at); // "Play" starts there

    if (onWritten)
        onWritten (utf8 ("Grille ") + utf8 (theory::progressionStyleName (p.grid.style)).toLowerCase() + utf8 (" écrite : ")
                   + juce::String (p.grid.bars) + " mesures, " + juce::String (count) + " accords");
}

void GridPanel::updateButtons()
{
    writeButton.setEnabled (juce::isPositiveAndBelow (chosen, static_cast<int> (proposals.size())));
}

void GridPanel::setHovered (int index)
{
    if (index == hovered)
        return;
    hovered = index;
    juce::String tip;
    if (juce::isPositiveAndBelow (index, static_cast<int> (proposals.size())))
    {
        // The degrees, bar by bar.
        const auto& grid = proposals[static_cast<std::size_t> (index)].grid;
        tip = ideasOf (grid);
        tip << (tip.isEmpty() ? "" : "\n");
        for (std::size_t i = 0; i < grid.chords.size(); ++i)
        {
            const bool newBar = i == 0 || grid.chords[i].bar != grid.chords[i - 1].bar;
            tip << (newBar ? (i > 0 && grid.chords[i].bar % kBarsPerLine == 0 ? "\n" : i > 0 ? " | " : "") : " ") << utf8 (grid.chords[i].numeral);
        }
    }
    cardsView.setTooltip (tip);
    cardsView.repaint();
}

// -- Layout and painting ------------------------------------------------------------

juce::String GridPanel::ideasOf (const theory::StyleProgression& grid)
{
    juce::StringArray ideas;
    for (const auto& i : grid.ideas)
        ideas.add (utf8 (i));
    auto text = ideas.joinIntoString (", ");
    // A capital first, except on a degree: "ii – V – I" and "bVII" are not "Ii" and "BVII".
    const bool degree = text.startsWith ("ii") || (text.length() > 1 && juce::CharacterFunctions::isUpperCase (text[1]));
    return text.isEmpty() || degree ? text : text.substring (0, 1).toUpperCase() + text.substring (1);
}

std::vector<GridPanel::Line> GridPanel::linesOf (const theory::StyleProgression& grid)
{
    std::vector<int> chordsIn (static_cast<std::size_t> (juce::jmax (0, grid.bars)), 0);
    for (const auto& c : grid.chords)
        ++chordsIn[static_cast<std::size_t> (c.bar)];

    std::vector<Line> lines;
    for (int b = 0; b < grid.bars; b += kBarsPerLine)
    {
        Line line;
        line.firstBar = b;
        int most = 1;
        for (int k = b; k < juce::jmin (grid.bars, b + kBarsPerLine); ++k)
            most = juce::jmax (most, chordsIn[static_cast<std::size_t> (k)]);
        line.height = most * kChordHeight + 4;
        for (const auto& s : grid.sections)
            if (s.bar == b)
                line.section = utf8 (s.label);
        lines.push_back (std::move (line));
    }
    return lines;
}

int GridPanel::ideaLines (const theory::StyleProgression& grid)
{
    const int length = ideasOf (grid).length();
    return length == 0 ? 0 : length < 44 ? 1 : length < 90 ? 2 : length < 135 ? 3 : 4;
}

int GridPanel::cardHeight (const theory::StyleProgression& grid)
{
    int height = 2 * kCardPadding + kCardTitle + ideaLines (grid) * 14;
    for (const auto& line : linesOf (grid))
        height += line.height + kLineGap + (line.section.isEmpty() ? 0 : kSectionHeight);
    return height;
}

int GridPanel::heightForWidth (int) const
{
    int height = kSettingsRows * kRowHeight + kTextHeight;
    for (const auto& p : proposals)
        height += cardHeight (p.grid) + kCardGap;
    return height;
}

void GridPanel::resized()
{
    auto area = getLocalBounds();
    const auto placeRow = [&area] (juce::Label& label, juce::Component& control)
    {
        auto row = area.removeFromTop (kRowHeight);
        label.setBounds (row.removeFromLeft (62));
        control.setBounds (row.withTrimmedLeft (4).reduced (0, 2));
    };
    placeRow (styleLabel, styleBox);
    placeRow (modeLabel, modeBox);
    placeRow (lengthLabel, lengthBox);
    placeRow (colourLabel, colourBox);
    placeRow (placeLabel, placeBox);
    auto buttons = area.removeFromTop (kRowHeight).reduced (0, 1);
    againButton.setBounds (buttons.removeFromLeft (34));
    buttons.removeFromLeft (6);
    writeButton.setBounds (buttons);
    textArea = area.removeFromTop (kTextHeight);
    layoutCards();
}

void GridPanel::layoutCards()
{
    cardsView.setBounds (getLocalBounds().withTrimmedTop (textArea.getBottom()));
    cardBounds.clear();
    int y = 0;
    for (const auto& p : proposals)
    {
        const int height = cardHeight (p.grid);
        cardBounds.push_back ({ 0, y, cardsView.getWidth(), height });
        y += height + kCardGap;
    }
    cardsView.repaint();
}

void GridPanel::paint (juce::Graphics& g)
{
    g.setFont (juce::FontOptions (12.0f));
    g.setColour (colours::textDim);
    drawSectionText (g, utf8 ("Clic : écouter, re-clic : arrêter\nDouble-clic ou « Écrire » : mettre sur la portée"), textArea);
}

void GridPanel::Cards::paint (juce::Graphics& g)
{
    for (std::size_t i = 0; i < panel.proposals.size() && i < panel.cardBounds.size(); ++i)
    {
        const auto& p = panel.proposals[i];
        const bool isHovered = static_cast<int> (i) == panel.hovered;
        const bool isChosen = static_cast<int> (i) == panel.chosen;
        const bool isPlaying = static_cast<int> (i) == panel.playingCard;
        const auto bounds = panel.cardBounds[i];
        const auto r = bounds.toFloat().reduced (0.5f);

        g.setColour (colours::panel.brighter (isHovered ? 0.2f : 0.08f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (isChosen ? gridInk : gridInk.withAlpha (0.3f));
        g.drawRoundedRectangle (r, 5.0f, isChosen ? 2.0f : 1.0f);

        auto content = bounds.reduced (6, kCardPadding);
        auto top = content.removeFromTop (kCardTitle);
        g.setColour (gridInk);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("Grille " + juce::String (i + 1), top, juce::Justification::centredLeft);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (isPlaying ? "mesure " + juce::String (panel.playingBar + 1) + " / " + juce::String (p.grid.bars)
                              : juce::String (static_cast<int> (p.grid.chords.size())) + " accords",
                    top, juce::Justification::centredRight);

        std::size_t next = 0; // chord to draw
        std::vector<std::string> before; // the chords of the bar before
        for (const auto& line : linesOf (p.grid))
        {
            if (line.section.isNotEmpty())
            {
                g.setColour (colours::secondary);
                g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
                g.drawText (line.section, content.removeFromTop (kSectionHeight), juce::Justification::centredLeft);
            }
            const auto row = content.removeFromTop (line.height);
            content.removeFromTop (kLineGap);
            for (int k = 0; k < kBarsPerLine && line.firstBar + k < p.grid.bars; ++k)
            {
                const int bar = line.firstBar + k;
                const int x = row.getX() + row.getWidth() * k / kBarsPerLine;
                const juce::Rectangle<int> cell (x, row.getY(), row.getX() + row.getWidth() * (k + 1) / kBarsPerLine - x - 2, row.getHeight());
                const bool heard = isPlaying && bar == panel.playingBar;
                g.setColour (heard ? gridInk.withAlpha (0.45f) : colours::background.withAlpha (0.6f));
                g.fillRoundedRectangle (cell.toFloat(), 3.0f);

                std::vector<std::string> symbols;
                for (; next < p.grid.chords.size() && p.grid.chords[next].bar == bar; ++next)
                    symbols.push_back (p.symbols[next]);
                const bool same = k > 0 && symbols == before;
                before = symbols;
                g.setColour (same ? colours::textDim : colours::text);
                g.setFont (juce::FontOptions (12.0f));
                auto text = cell.reduced (3, 0).withSizeKeepingCentre (cell.getWidth() - 6, same ? kChordHeight : static_cast<int> (symbols.size()) * kChordHeight);
                if (same)
                    g.drawText ("%", text, juce::Justification::centredLeft);
                else
                    for (const auto& s : symbols)
                        g.drawFittedText (utf8 (s), text.removeFromTop (kChordHeight), juce::Justification::centredLeft, 1, 0.55f);
            }
        }

        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawFittedText (ideasOf (p.grid), content, juce::Justification::topLeft, ideaLines (p.grid), 0.8f);
    }
}

int GridPanel::Cards::cardAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < panel.cardBounds.size(); ++i)
        if (panel.cardBounds[i].contains (p))
            return static_cast<int> (i);
    return -1;
}

void GridPanel::Cards::mouseMove (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    panel.setHovered (i);
    setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void GridPanel::Cards::mouseExit (const juce::MouseEvent&) { panel.setHovered (-1); }

void GridPanel::Cards::mouseDown (const juce::MouseEvent& e)
{
    if (const int i = cardAt (e.getPosition()); i >= 0)
        panel.play (i);
}

void GridPanel::Cards::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int i = cardAt (e.getPosition()); i >= 0)
        panel.write (i);
}

} // namespace mbox::composition
