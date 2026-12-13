#include "FourPartPanel.h"

#include "../SoundSupport.h"
#include "../Widget.h"

#include <algorithm>

namespace mbox::composition
{

namespace
{
    constexpr int kHeaderHeight = 24, kCardGap = 6, kButtonHeight = 20;

    // One colour per voice, from the bass up.
    const juce::Colour voiceColours[4] = { juce::Colour (0xffff8a65),   // bass: coral
                                           juce::Colour (0xffffb74d),   // tenor: orange
                                           juce::Colour (0xff81c784),   // alto: green
                                           juce::Colour (0xff4fc3f7) }; // soprano: blue
    const juce::Colour errorColour { 0xffef5350 };
    const juce::Colour warningColour { 0xffffb74d };
    const juce::Colour cleanColour { 0xff81c784 };

    juce::String utf8 (const std::string& s) { return juce::String::fromUTF8 (s.c_str()); }

    juce::String plural (int count, const char* one, const char* many)
    {
        return juce::String (count) + " " + juce::String::fromUTF8 (count > 1 ? many : one);
    }

    juce::String faultsText (const theory::FourPartRealisation& r)
    {
        if (r.errors == 0 && r.warnings == 0)
            return juce::String::fromUTF8 ("Aucune faute");
        juce::StringArray parts;
        if (r.errors > 0)
            parts.add (plural (r.errors, "faute", "fautes"));
        if (r.warnings > 0)
            parts.add (plural (r.warnings, "avertissement", "avertissements"));
        return parts.joinIntoString (juce::String::fromUTF8 (" \xc2\xb7 "));
    }

    juce::Colour faultsColour (const theory::FourPartRealisation& r)
    {
        return r.errors > 0 ? errorColour : (r.warnings > 0 ? warningColour : cleanColour);
    }
} // namespace

FourPartPanel::FourPartPanel (AppState& s) : state (s)
{
    for (auto* label : { &sopranoLabel, &startLabel, &spacingLabel })
    {
        label->setFont (juce::FontOptions (12.0f));
        label->setColour (juce::Label::textColourId, colours::textDim);
        label->setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (*label);
    }
    sopranoLabel.setText ("Soprano", juce::dontSendNotification);
    startLabel.setText (juce::String::fromUTF8 ("D\xc3\xa9part"), juce::dontSendNotification);
    spacingLabel.setText ("Disposition", juce::dontSendNotification);

    sopranoBox.addItem ("Libre", 1);
    sopranoBox.addItem (juce::String::fromUTF8 ("M\xc3\xa9lodie"), 2);
    sopranoBox.setSelectedId (1, juce::dontSendNotification);
    sopranoBox.setTooltip (juce::String::fromUTF8 ("Libre : le soprano est \xc3\xa9" "crit avec les autres voix. M\xc3\xa9lodie : les notes de la "
                                                   "port\xc3\xa9" "e de m\xc3\xa9lodie restent au soprano, les trois autres voix sont \xc3\xa9" "crites dessous."));

    startBox.addItem ("Auto", 1);
    startBox.addItem ("Octave", 2);
    startBox.addItem ("Tierce", 3);
    startBox.addItem ("Quinte", 4);
    startBox.setSelectedId (1, juce::dontSendNotification);
    startBox.setTooltip (juce::String::fromUTF8 ("Note de l'accord au soprano sur le premier accord : position d'octave (fondamentale), "
                                                 "de tierce ou de quinte"));

    spacingBox.addItem ("Auto", 1);
    spacingBox.addItem (juce::String::fromUTF8 ("Serr\xc3\xa9" "e"), 2);
    spacingBox.addItem ("Large", 3);
    spacingBox.setSelectedId (1, juce::dontSendNotification);
    spacingBox.setTooltip (juce::String::fromUTF8 ("Position serr\xc3\xa9" "e : les trois voix sup\xc3\xa9rieures tiennent dans une octave. "
                                                   "Position large : plus d'une octave entre t\xc3\xa9nor et soprano."));

    for (auto* box : { &sopranoBox, &startBox, &spacingBox })
    {
        box->onChange = [this] { refresh(); };
        addAndMakeVisible (*box);
    }

    restoreButton.setTooltip (juce::String::fromUTF8 ("Remet les voicings d'avant le dernier \xc2\xab \xc3\x89" "crire \xc2\xbb"));
    restoreButton.onClick = [this] { restore(); };
    addAndMakeVisible (restoreButton);

    refresh();
}

bool FourPartPanel::usesMelody() const
{
    return sopranoBox.getSelectedId() == 2 && sopranoBox.isItemEnabled (2);
}

bool FourPartPanel::backupMatches() const
{
    const auto& progression = state.getProgression();
    if (backupChords.empty() || progression.size() != backupChords.size())
        return false;
    for (std::size_t i = 0; i < progression.size(); ++i)
        if (! (progression[i].chord == backupChords[i]) || progression[i].notes != writtenNotes[i])
            return false;
    return true;
}

void FourPartPanel::refresh()
{
    // "Mélodie" only makes sense with notes on the melody staff.
    std::vector<std::optional<int>> melody;
    if (melodyNotes)
        melody = melodyNotes();
    const bool hasMelody = std::any_of (melody.begin(), melody.end(), [] (const auto& m) { return m.has_value(); });
    sopranoBox.setItemEnabled (2, hasMelody);
    // On the melody, the first soprano note is given: no start to choose.
    startBox.setEnabled (! usesMelody());
    startLabel.setEnabled (! usesMelody());

    compute();
    restoreButton.setEnabled (backupMatches());
    layoutCards();
    repaint();
}

void FourPartPanel::compute()
{
    cards.clear();
    hovered = heard = written = -1;
    message.clear();
    setTooltip ({});

    const auto& progression = state.getProgression();
    const int n = state.getDivisions();
    if (progression.empty())
    {
        message = juce::String::fromUTF8 ("Ajoutez des accords pour les \xc3\xa9" "crire \xc3\xa0 quatre voix.");
        return;
    }

    std::vector<std::optional<int>> melody;
    if (usesMelody() && melodyNotes)
        melody = melodyNotes();

    std::vector<theory::FourPartChord> chords;
    sopranoOnMelody.assign (progression.size(), false);
    for (std::size_t i = 0; i < progression.size(); ++i)
    {
        const auto& pc = progression[i];
        theory::FourPartChord c { pc.chord, std::nullopt, {}, std::nullopt };
        if (! pc.notes.empty())
            c.bass = theory::PitchClass::fromNote (pc.notes.front(), n);
        const auto tones = pc.chord.pitchClasses();
        for (const int note : pc.notes)
        {
            const auto p = theory::PitchClass::fromNote (note, n);
            if (! tones.contains (p) && std::find (c.extraTones.begin(), c.extraTones.end(), p) == c.extraTones.end())
                c.extraTones.push_back (p);
        }
        if (i < melody.size())
            c.soprano = melody[i];
        sopranoOnMelody[i] = c.soprano.has_value();
        chords.push_back (std::move (c));
    }

    theory::FourPartSettings settings;
    settings.key = state.getKey();
    settings.start = usesMelody() ? theory::SopranoStart::automatic
                                  : static_cast<theory::SopranoStart> (juce::jmax (0, startBox.getSelectedId() - 1));
    settings.spacing = static_cast<theory::FourPartSpacing> (juce::jmax (0, spacingBox.getSelectedId() - 1));

    for (auto& r : theory::fourPartAlternatives (chords, n, settings, 4))
        cards.push_back ({ std::move (r), {}, {}, {} });

    if (cards.empty())
        message = juce::String::fromUTF8 ("Impossible d'\xc3\xa9" "crire ces accords \xc3\xa0 quatre voix avec ces r\xc3\xa9glages "
                                          "(une note de m\xc3\xa9lodie hors de port\xc3\xa9" "e des autres voix ?).");

    // The one already in the progression, if any.
    for (std::size_t i = 0; i < cards.size(); ++i)
    {
        const auto& voices = cards[i].realisation.voices;
        bool same = voices.size() == progression.size();
        for (std::size_t k = 0; same && k < voices.size(); ++k)
            same = chordNotes (cards[i].realisation, k) == progression[k].notes;
        if (same)
            written = static_cast<int> (i);
    }
}

void FourPartPanel::layoutCards()
{
    auto area = getLocalBounds().withTrimmedTop (kHeaderHeight + 4);
    const int count = static_cast<int> (cards.size());
    if (count == 0)
        return;
    const int width = juce::jlimit (170, 320, (area.getWidth() - kCardGap * (count - 1)) / count);
    for (int i = 0; i < count; ++i)
    {
        auto& card = cards[static_cast<std::size_t> (i)];
        card.bounds = area.withX (area.getX() + i * (width + kCardGap)).withWidth (width);
        auto buttons = card.bounds.reduced (7, 5).removeFromBottom (kButtonHeight);
        card.writeBounds = buttons.removeFromRight (64);
        buttons.removeFromRight (6);
        card.playBounds = buttons.removeFromRight (64);
    }
}

void FourPartPanel::resized()
{
    auto header = getLocalBounds().removeFromTop (kHeaderHeight);
    restoreButton.setBounds (header.removeFromRight (80).reduced (0, 1));
    header.removeFromRight (10);
    spacingBox.setBounds (header.removeFromRight (90).reduced (0, 1));
    spacingLabel.setBounds (header.removeFromRight (74));
    header.removeFromRight (6);
    startBox.setBounds (header.removeFromRight (86).reduced (0, 1));
    startLabel.setBounds (header.removeFromRight (50));
    header.removeFromRight (6);
    sopranoBox.setBounds (header.removeFromRight (96).reduced (0, 1));
    sopranoLabel.setBounds (header.removeFromRight (60));
    layoutCards();
}

void FourPartPanel::paint (juce::Graphics& g)
{
    auto header = getLocalBounds().removeFromTop (kHeaderHeight).withRight (sopranoLabel.getX() - 6);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (juce::String::fromUTF8 ("Choral \xc3\xa0 quatre voix"), header.removeFromLeft (150), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (colours::textDim);
    g.drawFittedText (juce::String::fromUTF8 ("Soprano, alto, t\xc3\xa9nor, basse : redoublements, renversements et conduite des voix "
                                              "sans fautes"),
                      header, juce::Justification::centredLeft, 1, 0.8f);

    if (cards.empty())
    {
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.5f));
        g.drawFittedText (message, getLocalBounds().withTrimmedTop (kHeaderHeight + 4).reduced (8), juce::Justification::centredLeft, 2);
        return;
    }

    for (std::size_t i = 0; i < cards.size(); ++i)
    {
        const auto& card = cards[i];
        const auto& r = card.realisation;
        const bool isHovered = static_cast<int> (i) == hovered;
        const bool isHeard = static_cast<int> (i) == heard;
        const bool isWritten = static_cast<int> (i) == written;
        auto bounds = card.bounds.toFloat().reduced (0.5f);

        g.setColour (colours::panel.brighter (isHovered ? 0.12f : 0.0f));
        g.fillRoundedRectangle (bounds, 5.0f);
        g.setColour (isHeard || isWritten ? colours::accent : colours::accent.withAlpha (0.3f));
        g.drawRoundedRectangle (bounds, 5.0f, isHeard || isWritten ? 2.0f : 1.0f);

        auto content = card.bounds.reduced (7, 4);
        auto top = content.removeFromTop (18);
        g.setColour (colours::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawFittedText (utf8 (r.label), top, juce::Justification::centredLeft, 1, 0.7f);

        auto status = content.removeFromTop (15);
        g.setFont (juce::FontOptions (11.5f));
        g.setColour (faultsColour (r));
        const auto faults = faultsText (r);
        g.drawText (faults, status, juce::Justification::centredLeft);
        g.setColour (colours::textDim);
        g.drawText (juce::String::fromUTF8 ("mouvement ") + juce::String (juce::roundToInt (r.movement))
                        + (isWritten ? juce::String::fromUTF8 (" \xc2\xb7 \xc3\xa9" "crit") : juce::String()),
                    status, juce::Justification::centredRight);

        // The four voices drawn across the chords.
        auto graph = content.withTrimmedBottom (kButtonHeight + 4).reduced (2, 3).toFloat();
        if (graph.getHeight() > 12.0f && ! r.voices.empty())
        {
            int low = r.voices.front()[0], high = r.voices.front()[3];
            for (const auto& v : r.voices)
            {
                low = juce::jmin (low, v[0]);
                high = juce::jmax (high, v[3]);
            }
            const float span = static_cast<float> (juce::jmax (1, high - low));
            const auto count = r.voices.size();
            const float stepX = count > 1 ? graph.getWidth() / static_cast<float> (count - 1) : 0.0f;
            auto pointFor = [&] (std::size_t k, int note)
            {
                const float x = count > 1 ? graph.getX() + stepX * static_cast<float> (k) : graph.getCentreX();
                const float y = graph.getBottom() - graph.getHeight() * static_cast<float> (note - low) / span;
                return juce::Point<float> (x, y);
            };
            for (std::size_t voice = 0; voice < 4; ++voice)
            {
                juce::Path line;
                for (std::size_t k = 0; k < count; ++k)
                {
                    const auto p = pointFor (k, r.voices[k][voice]);
                    if (k == 0)
                        line.startNewSubPath (p);
                    else
                        line.lineTo (p);
                }
                g.setColour (voiceColours[voice].withAlpha (0.9f));
                g.strokePath (line, juce::PathStrokeType (1.6f));
                if (count <= 24)
                    for (std::size_t k = 0; k < count; ++k)
                        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (pointFor (k, r.voices[k][voice])));
            }
        }

        // Buttons.
        for (const auto& [b, text, lit] : { std::tuple { card.playBounds, juce::String::fromUTF8 ("\xe2\x96\xb6 \xc3\x89" "couter"), isHeard },
                                            std::tuple { card.writeBounds, juce::String::fromUTF8 ("\xc3\x89" "crire"), isWritten } })
        {
            const auto area = b.toFloat();
            g.setColour (lit ? colours::accent : colours::dim.withAlpha (isHovered ? 1.0f : 0.7f));
            g.fillRoundedRectangle (area, 3.0f);
            g.setColour (lit ? colours::background : colours::text);
            g.setFont (juce::FontOptions (11.0f));
            g.drawText (text, b, juce::Justification::centred);
        }

        // Voice legend in the bottom left corner.
        auto legend = card.bounds.reduced (7, 5).removeFromBottom (kButtonHeight).withRight (card.playBounds.getX() - 4);
        if (legend.getWidth() > 60)
        {
            g.setFont (juce::FontOptions (10.5f, juce::Font::bold));
            static const char* letters[4] = { "B", "T", "A", "S" };
            for (int voice = 3; voice >= 0; --voice)
            {
                g.setColour (voiceColours[voice]);
                g.drawText (letters[voice], legend.removeFromLeft (12), juce::Justification::centred);
            }
        }
    }
}

std::vector<int> FourPartPanel::chordNotes (const theory::FourPartRealisation& r, std::size_t k) const
{
    const auto& v = r.voices[k];
    const bool onMelody = k < sopranoOnMelody.size() && sopranoOnMelody[k];
    return std::vector<int> (v.begin(), onMelody ? v.end() - 1 : v.end());
}

int FourPartPanel::cardAt (juce::Point<int> p) const
{
    for (std::size_t i = 0; i < cards.size(); ++i)
        if (cards[i].bounds.contains (p))
            return static_cast<int> (i);
    return -1;
}

juce::String FourPartPanel::tooltipFor (int index) const
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return {};
    const auto& r = cards[static_cast<std::size_t> (index)].realisation;
    const auto& progression = state.getProgression();
    const auto& tuning = state.getTuning();

    juce::StringArray lines;
    constexpr std::size_t kMaxLines = 16;
    for (std::size_t k = 0; k < r.voices.size() && k < progression.size() && k < kMaxLines; ++k)
    {
        const auto& pc = progression[k];
        const auto symbol = pc.symbol.empty() ? pc.chord.symbol() : pc.symbol;
        juce::StringArray notes;
        for (int voice = 3; voice >= 0; --voice)
            notes.add (utf8 (tuning.noteName (r.voices[k][static_cast<std::size_t> (voice)])));
        lines.add (juce::String (static_cast<int> (k + 1)) + ". " + utf8 (symbol) + " : " + notes.joinIntoString (" ")
                   + juce::String::fromUTF8 (" \xe2\x80\x94 ") + utf8 (r.doublings[k]));
    }
    if (r.voices.size() > kMaxLines)
        lines.add (juce::String::fromUTF8 ("\xe2\x80\xa6"));
    for (const auto& issue : r.issues)
        lines.add (juce::String::fromUTF8 (issue.severity == theory::VoiceLeadingSeverity::error ? "\xe2\x9c\x97 " : "! ")
                   + utf8 (issue.title) + " (accord " + juce::String (issue.chord + 1) + ") : " + utf8 (issue.detail));
    return lines.joinIntoString ("\n");
}

void FourPartPanel::setHovered (int index)
{
    if (index == hovered)
        return;
    hovered = index;
    setTooltip (tooltipFor (index));
    repaint();
}

void FourPartPanel::mouseMove (const juce::MouseEvent& e) { setHovered (cardAt (e.getPosition())); }

void FourPartPanel::mouseExit (const juce::MouseEvent&) { setHovered (-1); }

void FourPartPanel::mouseDown (const juce::MouseEvent& e)
{
    const int index = cardAt (e.getPosition());
    if (index < 0)
        return;
    if (cards[static_cast<std::size_t> (index)].writeBounds.contains (e.getPosition()))
        write (index);
    else
        play (index);
}

void FourPartPanel::play (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;
    if (onWillPlay)
        onWillPlay();
    stopAllNotes (*this);

    const auto& r = cards[static_cast<std::size_t> (index)].realisation;
    const auto& progression = state.getProgression();
    const double beat = secondsPerBeat ? juce::jlimit (0.15, 2.0, secondsPerBeat()) : 0.5;
    double t = 0.0;
    for (std::size_t k = 0; k < r.voices.size() && k < progression.size(); ++k)
    {
        const double length = progression[k].beats() * beat;
        playNotes (*this, state, std::vector<int> (r.voices[k].begin(), r.voices[k].end()), std::nullopt, 0.75f, t, length * 0.97);
        t += length;
    }
    heard = index;
    repaint();
}

void FourPartPanel::write (int index)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (cards.size())))
        return;
    const auto& progression = state.getProgression();
    const auto realisation = cards[static_cast<std::size_t> (index)].realisation;
    if (realisation.voices.size() != progression.size())
        return;

    // Keep what was there to put it back (unless it is already a realisation written here).
    if (! backupMatches())
    {
        backupChords.clear();
        backupNotes.clear();
        for (const auto& pc : progression)
        {
            backupChords.push_back (pc.chord);
            backupNotes.push_back (pc.notes);
        }
    }

    auto chords = progression;
    writtenNotes.clear();
    for (std::size_t k = 0; k < chords.size(); ++k)
    {
        chords[k].notes = chordNotes (realisation, k);
        writtenNotes.push_back (chords[k].notes);
    }
    const int last = static_cast<int> (chords.size()) - 1; // not in the call: the vector is moved from
    const int selected = state.getSelectedChordIndex();
    const AppState::NamedUndoStep step (state, "\xc3\xa9" "crire le choral");
    state.replaceChords (0, last, std::move (chords));
    state.setSelectedChordIndex (selected);
    if (onWritten)
        onWritten();
}

void FourPartPanel::restore()
{
    if (! backupMatches())
        return;
    auto chords = state.getProgression();
    for (std::size_t k = 0; k < chords.size(); ++k)
        chords[k].notes = backupNotes[k];
    backupChords.clear();
    backupNotes.clear();
    writtenNotes.clear();
    const int last = static_cast<int> (chords.size()) - 1;
    const int selected = state.getSelectedChordIndex();
    const AppState::NamedUndoStep step (state, "remettre les voicings d'avant le choral");
    state.replaceChords (0, last, std::move (chords));
    state.setSelectedChordIndex (selected);
}

} // namespace mbox::composition
