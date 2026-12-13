#include "MelodyPanel.h"

#include "TensionPanel.h"
#include "../Widget.h"

#include <algorithm>
#include <cmath>

namespace mbox::composition
{

namespace
{
    constexpr int kHeaderHeight = 26, kTextHeight = 18;
    constexpr int kProposals = 4, kCardGap = 6, kMinCardWidth = 190;
    const juce::Colour melodyInk { 0xff81c784 }, kTargetColour { 0xffffd54f };

    juce::String utf8 (const char* s) { return juce::String::fromUTF8 (s); }

    void styleLabel (juce::Label& l, const char* text)
    {
        l.setText (utf8 (text), juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, colours::textDim);
        l.setJustificationType (juce::Justification::centredRight);
        l.setFont (juce::FontOptions (12.0f));
    }

    struct Register
    {
        const char* label;
        int low, high; // 12-TET MIDI notes
    };
    constexpr Register kRegisters[] = {
        { "Grave (do4\xe2\x80\x93sol5)", 60, 79 },
        { "M\xc3\xa9" "dium (mi4\xe2\x80\x93" "do6)", 64, 84 },
        { "Aigu (la4\xe2\x80\x93mi6)", 69, 88 },
    };

    int noteFromMidi (int midi, int divisions)
    {
        const int octave = static_cast<int> (std::floor (midi / 12.0));
        return octave * divisions + theory::edo::fromSemitones (midi - octave * 12, divisions);
    }

    /** "10e", "octave", "3ce"... from a size in semitones (rounded). */
    juce::String ambitusName (double semitones)
    {
        static const char* names[] = { "unisson", "2de", "2de", "3ce", "3ce", "4te", "4te aug.", "5te", "6te", "6te", "7e", "7e", "octave" };
        const int s = juce::roundToInt (semitones);
        if (s <= 12)
            return utf8 (names[juce::jmax (0, s)]);
        static const int degreeOf[] = { 1, 2, 2, 3, 3, 4, 4, 5, 6, 6, 7, 7 };
        return juce::String (7 * (s / 12) + degreeOf[s % 12]) + "e";
    }
} // namespace

MelodyPanel::MelodyPanel (AppState& s) : state (s)
{
    styleLabel (contourLabel, "Contour");
    styleLabel (densityLabel, "Densit\xc3\xa9");
    styleLabel (leapsLabel, "Sauts");
    styleLabel (scopeLabel, "Sur");
    for (auto* l : { &contourLabel, &densityLabel, &leapsLabel, &scopeLabel })
        addAndMakeVisible (*l);

    for (std::size_t i = 0; i < std::size (theory::kMelodyContours); ++i)
        contourBox.addItem (utf8 (theory::melodyContourName (theory::kMelodyContours[i])), static_cast<int> (i) + 1);
    contourBox.setSelectedId (1, juce::dontSendNotification);
    contourBox.setTooltip (utf8 ("Forme de la m\xc3\xa9lodie du d\xc3\xa9" "but \xc3\xa0 la fin : arc (climax aux 2/3), mont\xc3\xa9" "e, descente, "
                                 "vall\xc3\xa9" "e, une vague par phrase, ou libre (autour du milieu du registre)"));

    for (std::size_t i = 0; i < std::size (kRegisters); ++i)
        registerBox.addItem (utf8 (kRegisters[i].label), static_cast<int> (i) + 1);
    registerBox.setSelectedId (2, juce::dontSendNotification);
    registerBox.setTooltip (utf8 ("Tessiture de la m\xc3\xa9lodie (elle reste de pr\xc3\xa9" "f\xc3\xa9rence au-dessus des voicings des accords)"));

    scopeBox.addItem (utf8 ("Toute la grille"), static_cast<int> (Scope::all));
    scopeBox.addItem (utf8 ("Depuis l'accord s\xc3\xa9lectionn\xc3\xa9"), static_cast<int> (Scope::fromSelected));
    scopeBox.addItem (utf8 ("Accords sans m\xc3\xa9lodie"), static_cast<int> (Scope::empty));
    scopeBox.setSelectedId (static_cast<int> (Scope::all), juce::dontSendNotification);
    scopeBox.setTooltip (utf8 ("O\xc3\xb9 \xc3\xa9" "crire la m\xc3\xa9lodie : sur toute la grille (elle remplace la m\xc3\xa9lodie \xc3\xa9" "crite), "
                               "de l'accord s\xc3\xa9lectionn\xc3\xa9 \xc3\xa0 la fin, ou seulement sur les accords qui n'ont pas encore de notes "
                               "(ce qui est d\xc3\xa9j\xc3\xa0 \xc3\xa9" "crit reste)"));

    for (auto* box : { &contourBox, &registerBox, &scopeBox })
    {
        box->onChange = [this] { refresh(); };
        addAndMakeVisible (*box);
    }

    densitySlider.setRange (0.0, 1.0, 0.05);
    densitySlider.setValue (0.45, juce::dontSendNotification);
    densitySlider.setTooltip (utf8 ("Densit\xc3\xa9 rythmique : \xc3\xa0 gauche des blanches et des rondes, \xc3\xa0 droite des croches et des doubles croches"));
    leapsSlider.setRange (0.0, 1.0, 0.05);
    leapsSlider.setValue (0.3, juce::dontSendNotification);
    leapsSlider.setTooltip (utf8 ("\xc3\x80 gauche une m\xc3\xa9lodie conjointe (par degr\xc3\xa9s), \xc3\xa0 droite des arp\xc3\xa8ges et de grands sauts "
                                  "(toujours rattrap\xc3\xa9s par un degr\xc3\xa9 en sens inverse)"));
    for (auto* slider : { &densitySlider, &leapsSlider })
    {
        slider->onDragEnd = [this] { refresh(); };
        slider->onValueChange = [this, slider]
        {
            if (! slider->isMouseButtonDown())
                refresh();
        };
        addAndMakeVisible (*slider);
    }

    tensionToggle.setTooltip (utf8 ("La m\xc3\xa9lodie suit la courbe de tension (bande \xc2\xab Tension \xc2\xbb) : elle monte, se resserre et "
                                    "ose des appoggiatures o\xc3\xb9 la courbe est haute, se calme o\xc3\xb9 elle retombe. "
                                    "Sans courbe dessin\xc3\xa9" "e, elle suit la tension mesur\xc3\xa9" "e des accords."));
    motifToggle.setToggleState (true, juce::dontSendNotification);
    motifToggle.setTooltip (utf8 ("Le rythme et la forme des premi\xc3\xa8res mesures reviennent dans chaque phrase "
                                  "(mesures 1-2-1'-cadence, s\xc3\xa9quences tonales)"));
    for (auto* t : { &tensionToggle, &motifToggle })
    {
        t->setColour (juce::ToggleButton::textColourId, colours::text);
        t->onClick = [this] { refresh(); };
        addAndMakeVisible (*t);
    }

    againButton.setTooltip (utf8 ("Quatre autres m\xc3\xa9lodies"));
    againButton.onClick = [this]
    {
        variantBase += kProposals;
        chosen = -1;
        refresh();
    };
    addAndMakeVisible (againButton);

    writeButton.setTooltip (utf8 ("\xc3\x89" "crit la m\xc3\xa9lodie choisie sur la port\xc3\xa9" "e de la m\xc3\xa9lodie, comme \xc3\xa9" "crite \xc3\xa0 la main "
                                  "(on peut ensuite la retoucher note par note). Double-clic sur une carte : pareil."));
    writeButton.onClick = [this] { write (chosen); };
    addAndMakeVisible (writeButton);

    viewport.setViewedComponent (&cardsView, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (6);
    addAndMakeVisible (viewport);
    updateButtons();
}

// -- Generation ------------------------------------------------------------------

std::vector<int> MelodyPanel::chordStarts() const
{
    return state.chordStartTicks();
}

bool MelodyPanel::chordHasMelody (int chord) const
{
    for (const auto& w : state.getWrittenLine (WrittenVoice::melody))
        if (w.chordIndex == chord)
            return true;
    return false;
}

std::pair<int, int> MelodyPanel::chordRange() const
{
    const int count = static_cast<int> (state.getProgression().size());
    if (count == 0)
        return { 0, -1 };
    if (scopeBox.getSelectedId() == static_cast<int> (Scope::fromSelected))
        return { juce::jlimit (0, count - 1, juce::jmax (0, state.getSelectedChordIndex())), count - 1 };
    return { 0, count - 1 };
}

theory::TensionCurve MelodyPanel::tensionTarget() const
{
    if (! tensionToggle.getToggleState())
        return {};
    if (! state.getTensionCurve().empty())
        return state.getTensionCurve();

    // No curve drawn: the measured tension of the chords, beat by beat.
    const auto tensions = theory::progressionTension (voicedProgression (state), state.getTuning(), functionalKey (state.getKey()),
                                                      tensionSettings (*this, state));
    theory::TensionCurve curve;
    const auto& progression = state.getProgression();
    for (std::size_t i = 0; i < progression.size() && i < tensions.size(); ++i)
        for (int b = 0, beats = juce::jmax (1, juce::roundToInt (progression[i].beats())); b < beats; ++b)
            curve.values.push_back (tensions[i].total);
    return curve;
}

theory::MelodySettings MelodyPanel::currentSettings() const
{
    theory::MelodySettings s;
    s.contour = theory::kMelodyContours[static_cast<std::size_t> (juce::jlimit (1, static_cast<int> (std::size (theory::kMelodyContours)),
                                                                                 contourBox.getSelectedId()) - 1)];
    s.density = densitySlider.getValue();
    s.leaps = leapsSlider.getValue();
    const auto& reg = kRegisters[static_cast<std::size_t> (juce::jlimit (1, static_cast<int> (std::size (kRegisters)), registerBox.getSelectedId()) - 1)];
    const int n = state.getDivisions();
    s.low = noteFromMidi (reg.low, n);
    s.high = noteFromMidi (reg.high, n);
    s.repeatMotif = motifToggle.getToggleState();
    s.tension = shownTension;
    return s;
}

void MelodyPanel::refresh()
{
    proposals.clear();
    shownTension = tensionTarget();
    const auto& progression = state.getProgression();
    const auto [first, last] = chordRange();
    if (! progression.empty() && first <= last)
    {
        std::vector<theory::MelodyChord> chords;
        for (int i = first; i <= last; ++i)
        {
            const auto& pc = progression[static_cast<std::size_t> (i)];
            chords.push_back ({ pc.chord, pc.ticks, pc.notes });
        }
        auto settings = currentSettings();
        settings.startTick = chordStarts()[static_cast<std::size_t> (first)];
        for (int k = 0; k < kProposals; ++k)
        {
            settings.variant = variantBase + k;
            Proposal p;
            p.variant = settings.variant;
            for (auto note : theory::generateMelody (chords, state.getKey(), state.getTimeSignature(), settings))
            {
                note.chordIndex += first;
                if (writesOnlyEmptyChords() && chordHasMelody (note.chordIndex))
                    continue;
                p.notes.push_back (note);
            }
            p.stats = theory::melodyStats (p.notes, state.getDivisions());
            proposals.push_back (std::move (p));
        }
    }
    if (chosen >= static_cast<int> (proposals.size()))
        chosen = -1;
    hovered = -1;
    layoutCards();
    updateButtons();
    repaint();
}

theory::Motif MelodyPanel::absolute (const Proposal& p) const
{
    const auto starts = chordStarts();
    theory::Motif notes;
    for (const auto& n : p.notes)
        notes.push_back ({ n.note, starts[static_cast<std::size_t> (n.chordIndex)] + n.start, n.length });
    return notes;
}

void MelodyPanel::play (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (proposals.size())))
        return;
    chosen = index;
    updateButtons();
    repaint();
    cardsView.repaint();
    if (onWillPlay)
        onWillPlay();
    if (onPlay)
        onPlay (absolute (proposals[static_cast<std::size_t> (index)]), true);
}

void MelodyPanel::write (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (proposals.size())))
        return;
    if (onWillWrite)
        onWillWrite();

    chosen = index;
    const auto p = proposals[static_cast<std::size_t> (index)]; // writing refreshes the proposals
    const auto [first, last] = chordRange();

    // The notes written outside the chords the melody covers stay (all of them with "Accords sans mélodie").
    std::vector<WrittenNote> notes;
    for (const auto& w : state.getWrittenLine (WrittenVoice::melody))
        if (writesOnlyEmptyChords() || w.chordIndex < first || w.chordIndex > last)
            notes.push_back (w);
    for (const auto& n : p.notes)
        notes.push_back ({ n.note, n.chordIndex, n.start, n.length, false });
    std::sort (notes.begin(), notes.end(), [] (const WrittenNote& a, const WrittenNote& b)
               { return a.chordIndex != b.chordIndex ? a.chordIndex < b.chordIndex : a.start < b.start; });

    const AppState::NamedUndoStep step (state, "\xc3\xa9" "crire la m\xc3\xa9lodie g\xc3\xa9n\xc3\xa9r\xc3\xa9" "e");
    state.setWrittenLine (WrittenVoice::melody, std::move (notes));
    auto settings = state.getCounterLine();
    settings.enabled = settings.written = true;
    state.setCounterLine (settings);
}

void MelodyPanel::updateButtons()
{
    writeButton.setEnabled (juce::isPositiveAndBelow (chosen, static_cast<int> (proposals.size())));
}

void MelodyPanel::setHovered (int index)
{
    if (index == hovered)
        return;
    hovered = index;
    repaint();
    cardsView.repaint();
}

// -- Layout and painting ------------------------------------------------------------

void MelodyPanel::resized()
{
    // One row of settings when there is room, else two (the cards get smaller).
    auto area = getLocalBounds();
    const bool twoRows = area.getWidth() < 1040;
    auto header = area.removeFromTop (kHeaderHeight);
    auto second = twoRows ? area.removeFromTop (kHeaderHeight) : header;
    header.removeFromLeft (70); // title
    writeButton.setBounds (header.removeFromRight (70).reduced (0, 2));
    header.removeFromRight (4);
    againButton.setBounds (header.removeFromRight (28).reduced (0, 2));
    header.removeFromRight (8);

    // Contour [box] Densité [—] Sauts [—] | [Registre] [x] Tension [x] Motif  Sur [box]
    const int rest = 136 + 74 + 64 + 4 + 28 + 150 + 6;
    const int fixed = 54 + 92 + 6 + 58 + 6 + 50 + 6 + (twoRows ? 0 : rest);
    const int slider = juce::jlimit (50, 120, (header.getWidth() - fixed) / 2);
    contourLabel.setBounds (header.removeFromLeft (54));
    contourBox.setBounds (header.removeFromLeft (92).reduced (2, 2));
    header.removeFromLeft (6);
    densityLabel.setBounds (header.removeFromLeft (58));
    densitySlider.setBounds (header.removeFromLeft (slider));
    header.removeFromLeft (6);
    leapsLabel.setBounds (header.removeFromLeft (50));
    leapsSlider.setBounds (header.removeFromLeft (slider));
    header.removeFromLeft (6);

    auto& row = twoRows ? second : header;
    if (twoRows)
        row.removeFromLeft (70);
    registerBox.setBounds (row.removeFromLeft (136).reduced (2, 2));
    row.removeFromLeft (6);
    tensionToggle.setBounds (row.removeFromLeft (74));
    motifToggle.setBounds (row.removeFromLeft (64));
    row.removeFromLeft (4);
    scopeLabel.setBounds (row.removeFromLeft (28));
    scopeBox.setBounds (row.removeFromLeft (juce::jmax (0, juce::jmin (200, row.getWidth()))).reduced (2, 2));

    textArea = area.removeFromTop (kTextHeight);
    viewport.setBounds (area.withTrimmedBottom (2));
    layoutCards();
}

void MelodyPanel::layoutCards()
{
    const int height = juce::jmax (40, viewport.getHeight() - 8);
    const int count = juce::jmax (1, static_cast<int> (proposals.size()));
    const int width = juce::jmax (kMinCardWidth, (viewport.getWidth() - (count - 1) * kCardGap) / count);
    cardBounds.clear();
    int x = 0;
    for (std::size_t i = 0; i < proposals.size(); ++i)
    {
        cardBounds.push_back ({ x, 0, width, height });
        x += width + kCardGap;
    }
    cardsView.setSize (juce::jmax (x - kCardGap, viewport.getWidth()), height);
    cardsView.repaint();
}

void MelodyPanel::paint (juce::Graphics& g)
{
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (utf8 ("M\xc3\xa9lodie"), getLocalBounds().removeFromTop (kHeaderHeight).removeFromLeft (70), juce::Justification::centredLeft);

    auto text = textArea;
    g.setFont (juce::FontOptions (12.0f));
    const int shown = hovered >= 0 ? hovered : chosen;
    if (juce::isPositiveAndBelow (shown, static_cast<int> (proposals.size())))
    {
        const auto& st = proposals[static_cast<std::size_t> (shown)].stats;
        const double semis = 12.0 / state.getDivisions();
        juce::String line;
        line << "Proposition " << (shown + 1) << " : " << st.notes << " notes, ambitus " << ambitusName (st.ambitusSteps * semis)
             << ", " << juce::roundToInt (100.0 * st.chordToneShare) << utf8 (" % de notes des accords, ")
             << juce::roundToInt (100.0 * st.stepShare) << utf8 (" % de mouvements conjoints");
        g.setColour (melodyInk);
        g.drawText (line, text, juce::Justification::centredLeft, true);
    }
    else
    {
        g.setColour (colours::textDim);
        g.drawText (utf8 ("Clic : \xc3\xa9" "couter avec les accords  \xc2\xb7  double-clic ou \xc2\xab \xc3\x89" "crire \xc2\xbb : "
                          "la mettre sur la port\xc3\xa9" "e de la m\xc3\xa9lodie  \xc2\xb7  \xe2\x86\xbb : d'autres m\xc3\xa9lodies"),
                    text, juce::Justification::centredLeft, true);
    }

    if (proposals.empty())
    {
        g.setColour (colours::textDim);
        g.drawText (utf8 (state.getProgression().empty() ? "Ajoute des accords pour g\xc3\xa9n\xc3\xa9rer une m\xc3\xa9lodie dessus."
                                                         : "Tous les accords ont d\xc3\xa9j\xc3\xa0 une m\xc3\xa9lodie."),
                    viewport.getBounds(), juce::Justification::centredLeft);
    }
}

void MelodyPanel::Cards::paint (juce::Graphics& g)
{
    const auto starts = panel.chordStarts();
    const auto [first, last] = panel.chordRange();
    if (panel.proposals.empty() || last < first)
        return;
    const int from = starts[static_cast<std::size_t> (first)], to = starts[static_cast<std::size_t> (last) + 1];
    const int barTicks = juce::jmax (1, panel.state.getTimeSignature().barTicks());

    // The same pitch scale on every card, to compare them.
    const auto settings = panel.currentSettings();
    const int low = settings.low, high = settings.high;

    for (std::size_t i = 0; i < panel.proposals.size() && i < panel.cardBounds.size(); ++i)
    {
        const auto& p = panel.proposals[i];
        const bool isHovered = static_cast<int> (i) == panel.hovered;
        const bool isChosen = static_cast<int> (i) == panel.chosen;
        const auto bounds = panel.cardBounds[i];
        const auto r = bounds.toFloat().reduced (0.5f);

        g.setColour (colours::panel.brighter (isHovered ? 0.12f : 0.0f));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (isChosen ? melodyInk : melodyInk.withAlpha (0.3f));
        g.drawRoundedRectangle (r, 5.0f, isChosen ? 2.0f : 1.0f);

        auto content = bounds.reduced (7, 5);
        auto top = content.removeFromTop (16);
        g.setColour (melodyInk);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("Proposition " + juce::String (i + 1), top, juce::Justification::centredLeft);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String (p.stats.notes) + " notes", top, juce::Justification::centredRight);
        content.removeFromTop (3);

        const auto roll = content.toFloat();
        g.setColour (colours::background.withAlpha (0.6f));
        g.fillRoundedRectangle (roll, 3.0f);
        const float tickWidth = (roll.getWidth() - 6.0f) / static_cast<float> (juce::jmax (1, to - from));
        const auto xOf = [&] (int tick) { return roll.getX() + 3.0f + static_cast<float> (tick - from) * tickWidth; };
        const float rowHeight = (roll.getHeight() - 6.0f) / static_cast<float> (juce::jmax (1, high - low + 1));
        const auto yOf = [&] (double note) { return roll.getY() + 3.0f + static_cast<float> (high - note) * rowHeight; };

        // Bar lines (dim) and chord changes.
        g.setColour (colours::dim.withAlpha (0.6f));
        for (int t = (from / barTicks + 1) * barTicks; t < to; t += barTicks)
            g.drawVerticalLine (juce::roundToInt (xOf (t)), roll.getY() + 2.0f, roll.getBottom() - 2.0f);
        g.setColour (colours::dim);
        for (int c = first + 1; c <= last; ++c)
            g.drawVerticalLine (juce::roundToInt (xOf (starts[static_cast<std::size_t> (c)])), roll.getY() + 2.0f, roll.getBottom() - 2.0f);

        // The tension target, as a height in the range.
        if (! panel.shownTension.empty())
        {
            juce::Path curve;
            for (int t = from; t <= to; t += juce::jmax (1, theory::kTicksPerQuarter / 2))
            {
                const double v = panel.shownTension.at (static_cast<double> (t) / theory::kTicksPerQuarter);
                const juce::Point<float> pt (xOf (t), roll.getBottom() - 3.0f - static_cast<float> (v) * (roll.getHeight() - 6.0f));
                t == from ? curve.startNewSubPath (pt) : curve.lineTo (pt);
            }
            g.setColour (kTargetColour.withAlpha (0.55f));
            g.strokePath (curve, juce::PathStrokeType (1.2f));
        }

        // The notes: chord tones full, other notes lighter.
        const auto ink = isHovered || isChosen ? melodyInk.brighter (0.2f) : melodyInk;
        for (const auto& n : p.notes)
        {
            const int at = starts[static_cast<std::size_t> (n.chordIndex)] + n.start;
            const juce::Rectangle<float> rect (xOf (at), yOf (n.note) - juce::jmax (1.0f, rowHeight) * 0.5f,
                                               juce::jmax (2.0f, static_cast<float> (n.length) * tickWidth - 1.0f), juce::jmax (2.5f, rowHeight));
            g.setColour (n.chordTone ? ink : ink.withAlpha (0.5f));
            g.fillRoundedRectangle (rect, 1.0f);
        }
        if (p.stats.climax >= 0)
        {
            const auto& c = p.notes[static_cast<std::size_t> (p.stats.climax)];
            const float x = xOf (starts[static_cast<std::size_t> (c.chordIndex)] + c.start);
            g.setColour (kTargetColour);
            g.fillEllipse (x - 1.0f, yOf (c.note) - juce::jmax (2.5f, rowHeight) * 0.5f - 5.0f, 3.5f, 3.5f);
        }
    }
}

int MelodyPanel::Cards::cardAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < panel.cardBounds.size(); ++i)
        if (panel.cardBounds[i].contains (p))
            return static_cast<int> (i);
    return -1;
}

void MelodyPanel::Cards::mouseMove (const juce::MouseEvent& e)
{
    const int i = cardAt (e.getPosition());
    panel.setHovered (i);
    setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void MelodyPanel::Cards::mouseExit (const juce::MouseEvent&) { panel.setHovered (-1); }

void MelodyPanel::Cards::mouseDown (const juce::MouseEvent& e)
{
    if (const int i = cardAt (e.getPosition()); i >= 0)
        panel.play (i);
}

void MelodyPanel::Cards::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (const int i = cardAt (e.getPosition()); i >= 0)
        panel.write (i);
}

} // namespace mbox::composition
