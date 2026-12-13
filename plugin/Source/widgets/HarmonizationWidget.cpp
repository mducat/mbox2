#include "HarmonizationWidget.h"

#include "TonalMapWidget.h"

#include <algorithm>
#include <cmath>

namespace mbox
{

namespace
{
    struct DurationChoice { double beats; const char* label; };
    constexpr DurationChoice kNoteDurations[] {
        { 0.25, "Double croche" }, { 0.5, "Croche" }, { 1.0, "Noire" }, { 1.5, "Noire pointée" },
        { 2.0, "Blanche" }, { 3.0, "Blanche pointée" }, { 4.0, "Ronde" },
    };
    constexpr int kDefaultDuration = 3; // Noire (1-based id)

    struct RhythmChoice { int beats; const char* label; };
    constexpr RhythmChoice kRhythms[] {
        { 1, "1 accord par temps" }, { 2, "2 accords par mesure" }, { 4, "1 accord par mesure" }, { 8, "1 accord / 2 mesures" },
    };
    constexpr int kDefaultRhythm = 3; // 1 per bar

    juce::String keyName (const theory::Key& k)
    {
        return juce::String::fromUTF8 (k.tonic.name (k.prefersFlats()).c_str()) + (k.mode == theory::Mode::Major ? " majeur" : " mineur");
    }

    double melodyEnd (const std::vector<theory::MelodyNote>& melody)
    {
        double end = 0.0;
        for (const auto& m : melody)
            end = std::max (end, m.end());
        return end;
    }

    juce::String symbols (const theory::Harmonization& h)
    {
        juce::StringArray s;
        for (const auto& c : h.chords)
            s.add (juce::String::fromUTF8 (c.symbol.c_str()));
        return s.joinIntoString ("  ");
    }
} // namespace

HarmonizationWidget::HarmonizationWidget (AppState& s) : Widget (s)
{
    title.setText ("Harmonisation", juce::dontSendNotification);
    title.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, colours::text);
    addChildComponent (title); // the tab bar names the tab

    // Toolbar group frames first, so that they sit behind their controls.
    for (auto* g : { &keyGroup, &inputGroup, &rhythmGroup, &playGroup })
        addAndMakeVisible (g);
    undoButton.setIconOnly (true);

    auto setupLabel = [this] (juce::Label& l, const char* text)
    {
        l.setText (juce::String::fromUTF8 (text), juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, colours::textDim);
        l.setJustificationType (juce::Justification::centredRight);
        addAndMakeVisible (l);
    };
    setupLabel (durationLabel, "Note");
    setupLabel (rhythmLabel, "Rythme");
    setupLabel (tempoLabel, "Tempo");

    keyLabel.setColour (juce::Label::textColourId, colours::text);
    keyLabel.setTooltip (juce::String::fromUTF8 ("Tonalité de l'harmonisation : celle choisie en haut de la fenêtre"));
    addAndMakeVisible (keyLabel);

    detectKeyButton.setTooltip (juce::String::fromUTF8 ("Devine la tonalité de la mélodie et l'applique"));
    detectKeyButton.onClick = [this] { detectKey(); };
    addAndMakeVisible (detectKeyButton);

    int id = 1;
    for (const auto& d : kNoteDurations)
        durationBox.addItem (juce::String::fromUTF8 (d.label), id++);
    durationBox.setSelectedId (kDefaultDuration, juce::dontSendNotification);
    durationBox.setTooltip (juce::String::fromUTF8 ("Durée des notes écrites dans la grille ou au clavier"));
    durationBox.onChange = [this]
    {
        if (const int i = durationBox.getSelectedId() - 1; i >= 0 && i < (int) std::size (kNoteDurations))
            roll.setNoteBeats (kNoteDurations[i].beats);
    };
    addAndMakeVisible (durationBox);

    id = 1;
    for (const auto& r : kRhythms)
        rhythmBox.addItem (juce::String::fromUTF8 (r.label), id++);
    rhythmBox.setSelectedId (kDefaultRhythm, juce::dontSendNotification);
    rhythmBox.setTooltip (juce::String::fromUTF8 ("Rythme harmonique : à quelle fréquence l'accord change"));
    rhythmBox.onChange = [this] { recompute(); };
    addAndMakeVisible (rhythmBox);

    stepInputToggle.setToggleState (true, juce::dontSendNotification);
    stepInputToggle.setColour (juce::ToggleButton::textColourId, colours::text);
    stepInputToggle.setTooltip (juce::String::fromUTF8 ("Chaque note jouée sur l'entrée MIDI s'ajoute à la fin de la mélodie"));
    addAndMakeVisible (stepInputToggle);

    undoButton.setTooltip (juce::String::fromUTF8 ("Retire la dernière note de la mélodie"));
    undoButton.onClick = [this] { removeLastNote(); };
    addAndMakeVisible (undoButton);

    clearButton.setTooltip (juce::String::fromUTF8 ("Efface toute la mélodie"));
    clearButton.onClick = [this] { setMelody ({}); };
    addAndMakeVisible (clearButton);

    addAndMakeVisible (soundBox);

    playButton.setTooltip (juce::String::fromUTF8 ("Écoute l'harmonisation choisie (double-clic sur une proposition aussi)"));
    playButton.onClick = [this] { playing ? stopPlayback() : startPlayback(); };
    addAndMakeVisible (playButton);

    tempoSlider.setRange (40.0, 220.0, 1.0);
    tempoSlider.setValue (90.0, juce::dontSendNotification);
    tempoSlider.setTextValueSuffix (" BPM");
    tempoSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 22);
    addAndMakeVisible (tempoSlider);

    for (auto* t : { &melodyToggle, &chordsToggle, &loopToggle })
    {
        t->setColour (juce::ToggleButton::textColourId, colours::text);
        addAndMakeVisible (*t);
    }
    melodyToggle.setToggleState (true, juce::dontSendNotification);
    chordsToggle.setToggleState (true, juce::dontSendNotification);

    insertButton.setTooltip (juce::String::fromUTF8 ("Écrit les accords de l'harmonisation choisie dans la progression (onglet Composition), "
                                                     "et la mélodie sur sa portée, où elle peut être modifiée"));
    insertButton.onClick = [this] { showInsertMenu(); };
    addAndMakeVisible (insertButton);

    info.setColour (juce::Label::textColourId, colours::textDim);
    info.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (info);

    roll.onMelodyEdited = [this] (std::vector<theory::MelodyNote> notes) { setMelody (std::move (notes)); };
    roll.onKeyClicked = [this] (int note)
    {
        playNotes (*this, state, { note }, std::nullopt, 0.8f, 0.0, 0.6);
        appendNote (note);
    };
    roll.onNotePreview = [this] (int note) { playNotes (*this, state, { note }, std::nullopt, 0.8f, 0.0, 0.5); };
    roll.onChordClicked = [this] (int index) { cycleChord (index); };
    roll.onChordMenuRequested = [this] (int index) { showChordMenu (index); };
    addAndMakeVisible (roll);

    proposals.setModel (this);
    proposals.setRowHeight (40);
    proposals.setColour (juce::ListBox::backgroundColourId, colours::panel);
    proposals.setColour (juce::ListBox::outlineColourId, colours::dim);
    proposals.setOutlineThickness (1);
    addAndMakeVisible (proposals);

    roll.setTuning (state.getTuning());
    roll.setMelody (state.getMelody());
    previousHeld = state.getHeldNotes();
    recompute();
}

HarmonizationWidget::~HarmonizationWidget()
{
    stopTimer();
    proposals.setModel (nullptr);
}

// ---------------------------------------------------------------------------
// State
// ---------------------------------------------------------------------------

void HarmonizationWidget::appStateChanged (AppState&, int changes)
{
    if (changes & AppState::tuningChanged)
        roll.setTuning (state.getTuning());
    if (changes & (AppState::melodyChanged | AppState::tuningChanged))
        roll.setMelody (state.getMelody());
    if (changes & (AppState::melodyChanged | AppState::tuningChanged | AppState::keyChanged | AppState::notationChanged))
    {
        if (playing)
            stopPlayback();
        recompute();
    }
    if (changes & AppState::activeNotesChanged)
        handleHeldNotes();
}

void HarmonizationWidget::setMelody (std::vector<theory::MelodyNote> notes)
{
    state.setMelody (std::move (notes));
}

void HarmonizationWidget::appendNote (int note)
{
    auto notes = state.getMelody();
    double beats = 1.0;
    if (const int i = durationBox.getSelectedId() - 1; i >= 0 && i < (int) std::size (kNoteDurations))
        beats = kNoteDurations[i].beats;
    notes.push_back ({ note, melodyEnd (notes), beats });
    setMelody (std::move (notes));
    roll.scrollToEnd();
}

void HarmonizationWidget::removeLastNote()
{
    auto notes = state.getMelody();
    if (notes.empty())
        return;
    const auto last = std::max_element (notes.begin(), notes.end(), [] (const auto& a, const auto& b) { return a.end() < b.end(); });
    notes.erase (last);
    setMelody (std::move (notes));
}

void HarmonizationWidget::handleHeldNotes()
{
    const auto held = state.getHeldNotes();
    std::vector<int> pressed;
    for (const int n : held)
        if (std::find (previousHeld.begin(), previousHeld.end(), n) == previousHeld.end())
            pressed.push_back (n);
    previousHeld = held;

    // Step input: the highest new note, only while this tab is on screen.
    if (! pressed.empty() && stepInputToggle.getToggleState() && isShowing() && ! playing)
        appendNote (*std::max_element (pressed.begin(), pressed.end()));
}

void HarmonizationWidget::detectKey()
{
    const auto& melody = state.getMelody();
    if (melody.empty())
        return;
    const auto key = theory::guessMelodyKey (melody, state.getDivisions());
    state.setKey (key.tonic.convertedTo (state.getDivisions()),
                  key.mode == theory::Mode::Major ? theory::scales::major : theory::scales::naturalMinor);
}

// ---------------------------------------------------------------------------
// Harmonisations
// ---------------------------------------------------------------------------

theory::Key HarmonizationWidget::currentKey() const
{
    return TonalMapWidget::keyFromScale (state.getKey());
}

theory::HarmonizerOptions HarmonizationWidget::options() const
{
    theory::HarmonizerOptions o;
    o.divisions = state.getDivisions();
    o.maxResults = 8;
    if (const int i = rhythmBox.getSelectedId() - 1; i >= 0 && i < (int) std::size (kRhythms))
        o.chordBeats = kRhythms[i].beats;
    return o;
}

void HarmonizationWidget::recompute()
{
    results = theory::harmonizeMelody (currentKey(), state.getMelody(), options());
    edited = results;
    selected = juce::jlimit (0, std::max (0, (int) results.size() - 1), selected);
    proposals.updateContent();
    proposals.selectRow (results.empty() ? -1 : selected, false, true);
    roll.setChords (current() != nullptr ? current()->chords : std::vector<theory::HarmonizedChord> {});
    updateLabels();
    repaint();
}

const theory::Harmonization* HarmonizationWidget::current() const
{
    return juce::isPositiveAndBelow (selected, (int) edited.size()) ? &edited[(std::size_t) selected] : nullptr;
}

void HarmonizationWidget::selectProposal (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) edited.size()))
        return;
    if (playing)
        stopPlayback();
    selected = index;
    roll.setChords (edited[(std::size_t) index].chords);
    updateLabels();
}

void HarmonizationWidget::setChord (int index, const theory::HarmonizedChord& chord)
{
    if (! juce::isPositiveAndBelow (selected, (int) edited.size()))
        return;
    auto& h = edited[(std::size_t) selected];
    if (! juce::isPositiveAndBelow (index, (int) h.chords.size()))
        return;
    h.chords[(std::size_t) index] = chord;

    // Overall fit, by length (an approximation of the melody's weighting).
    double fit = 0.0, total = 0.0;
    for (const auto& c : h.chords)
    {
        fit += c.fit * c.beats;
        total += c.beats;
    }
    h.fit = total > 0.0 ? fit / total : 1.0;

    roll.setChords (h.chords);
    proposals.repaintRow (selected);
    updateLabels();

    // Hear the new chord.
    const auto voicings = theory::voiceUnderMelody (h, state.getMelody(), state.getDivisions());
    if (juce::isPositiveAndBelow (index, (int) voicings.size()))
        playNotes (*this, state, voicings[(std::size_t) index], std::nullopt, 0.75f, 0.0, 1.6);
}

void HarmonizationWidget::cycleChord (int index)
{
    const auto* h = current();
    if (h == nullptr)
        return;
    const auto alternatives = theory::chordAlternatives (currentKey(), state.getMelody(), *h, index, options(), 12);
    if (alternatives.empty())
        return;
    const auto& now = h->chords[(std::size_t) index];
    int position = 0;
    for (std::size_t i = 0; i < alternatives.size(); ++i)
        if (alternatives[i].symbol == now.symbol)
            position = (int) i;
    setChord (index, alternatives[(std::size_t) ((position + 1) % (int) alternatives.size())]);
}

void HarmonizationWidget::showChordMenu (int index)
{
    const auto* h = current();
    if (h == nullptr)
        return;
    const auto alternatives = theory::chordAlternatives (currentKey(), state.getMelody(), *h, index, options(), 16);
    const auto now = h->chords[(std::size_t) index].symbol;

    juce::PopupMenu menu;
    menu.addSectionHeader (juce::String::fromUTF8 ("Accords possibles (les plus adaptés d'abord)"));
    for (const auto& alt : alternatives)
    {
        const auto label = juce::String::fromUTF8 ((alt.symbol + "   " + alt.numeral).c_str())
                         + "   " + juce::String (juce::roundToInt (alt.fit * 100.0)) + " %";
        menu.addItem (label, true, alt.symbol == now, [this, index, alt] { setChord (index, alt); });
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&roll).withMousePosition());
}

void HarmonizationWidget::updateLabels()
{
    keyLabel.setText (juce::String::fromUTF8 ("Tonalité : ") + keyName (currentKey()), juce::dontSendNotification);

    const bool any = current() != nullptr;
    playButton.setEnabled (any || playing);
    insertButton.setEnabled (any);

    juce::String text;
    if (state.getMelody().empty())
        text = juce::String::fromUTF8 ("Écrivez une mélodie : plusieurs harmonisations seront proposées dans la tonalité courante.");
    else if (const auto* h = current())
        text = juce::String::fromUTF8 (h->description.c_str())
             + juce::String::fromUTF8 ("  Clic sur un accord : accord suivant possible, clic droit : liste.");
    info.setText (text, juce::dontSendNotification);
}

// ---------------------------------------------------------------------------
// Insert and play
// ---------------------------------------------------------------------------

void HarmonizationWidget::showInsertMenu()
{
    juce::PopupMenu menu;
    menu.addItem (juce::String::fromUTF8 ("Remplacer la progression"), [this] { insert (true); });
    menu.addItem (juce::String::fromUTF8 ("Ajouter à la fin de la progression"), [this] { insert (false); });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&insertButton));
}

void HarmonizationWidget::insert (bool replace)
{
    const auto* h = current();
    if (h == nullptr)
        return;

    const int n = state.getDivisions();
    const auto voicings = theory::voiceUnderMelody (*h, state.getMelody(), n);
    const auto harmonization = *h; // the state change below triggers a recompute

    if (replace)
        state.clearProgression();
    const int first = (int) state.getProgression().size();

    for (std::size_t i = 0; i < harmonization.chords.size() && i < voicings.size(); ++i)
    {
        const auto& c = harmonization.chords[i];
        auto chord = c.chord.chord;
        if (const auto x = theory::extendChord (c.chord, c.extension))
            chord = x->base;
        ProgressionChord pc { theory::Chord (chord.root().convertedTo (n), chord.quality()), voicings[i], c.numeral, c.symbol,
                              juce::jlimit (ProgressionChord::kMinTicks, ProgressionChord::kMaxTicks,
                                            juce::roundToInt (c.beats * ProgressionChord::kTicksPerQuarter)) };
        state.appendChord (std::move (pc));
    }
    // The melody goes with its chords, on the melody staff of the Composition tab (written by hand).
    const auto& progression = state.getProgression();
    if (! state.getMelody().empty() && (int) progression.size() > first)
    {
        auto written = state.getWrittenLine (WrittenVoice::melody);
        // Chord `first` starts where the harmonisation starts in the melody's time.
        const double offset = harmonization.chords.empty() ? 0.0 : harmonization.chords.front().start;
        for (const auto& note : state.getMelody())
        {
            // In ticks from the first inserted chord; a note held over a chord change is tied there.
            int from = juce::roundToInt ((note.start - offset) * WrittenNote::kTicksPerBeat);
            const int to = from + juce::jmax (1, juce::roundToInt (note.beats * WrittenNote::kTicksPerBeat));
            int chordStart = 0;
            for (int c = first; c < (int) progression.size() && from < to; ++c)
            {
                const int chordEnd = chordStart + progression[(std::size_t) c].ticks;
                if (from >= chordStart && from < chordEnd)
                {
                    const int pieceEnd = juce::jmin (to, chordEnd);
                    const bool last = c + 1 == (int) progression.size();
                    written.push_back ({ note.note, c, from - chordStart, pieceEnd - from, pieceEnd < to && ! last });
                    from = pieceEnd;
                }
                chordStart = chordEnd;
            }
        }
        state.setWrittenLine (WrittenVoice::melody, std::move (written));
        auto settings = state.getCounterLine();
        settings.enabled = settings.written = true;
        state.setCounterLine (settings);
    }

    if ((int) state.getProgression().size() > first)
        state.setSelectedChordIndex (first);
}

double HarmonizationWidget::secondsPerBeat() const
{
    return 60.0 / juce::jmax (20.0, tempoSlider.getValue());
}

void HarmonizationWidget::startPlayback()
{
    const auto* h = current();
    if (h == nullptr || ! SoundSelector::chosenInstrument (*this))
        return;

    stopAllNotes (*this);
    const double spb = secondsPerBeat();
    const auto& melody = state.getMelody();

    if (chordsToggle.getToggleState())
    {
        const auto voicings = theory::voiceUnderMelody (*h, melody, state.getDivisions());
        for (std::size_t i = 0; i < h->chords.size() && i < voicings.size(); ++i)
            playNotes (*this, state, voicings[i], std::nullopt, 0.55f, h->chords[i].start * spb, h->chords[i].beats * spb * 0.97);
    }
    if (melodyToggle.getToggleState())
        for (const auto& m : melody)
            playNotes (*this, state, { m.note }, std::nullopt, 0.9f, m.start * spb, m.beats * spb * 0.95);

    double end = melodyEnd (melody);
    for (const auto& c : h->chords)
        end = std::max (end, c.start + c.beats);
    playLengthSeconds = end * spb;

    playing = true;
    playStartMs = juce::Time::getMillisecondCounterHiRes();
    playButton.setButtonText ("Stop");
    playButton.setIcon (Icon::stop);
    tempoSlider.setEnabled (false);
    startTimerHz (30);
}

void HarmonizationWidget::stopPlayback()
{
    if (! playing)
        return;
    playing = false;
    stopTimer();
    stopAllNotes (*this);
    roll.setPlayhead (-1.0);
    playButton.setButtonText ("Play");
    playButton.setIcon (Icon::play);
    tempoSlider.setEnabled (true);
}

void HarmonizationWidget::timerCallback()
{
    const double elapsed = (juce::Time::getMillisecondCounterHiRes() - playStartMs) / 1000.0;
    if (elapsed >= playLengthSeconds)
    {
        playing = false; // let the last chord ring
        stopTimer();
        roll.setPlayhead (-1.0);
        playButton.setButtonText ("Play");
        playButton.setIcon (Icon::play);
        tempoSlider.setEnabled (true);
        if (loopToggle.getToggleState())
            startPlayback();
        return;
    }
    roll.setPlayhead (elapsed / secondsPerBeat());
}

// ---------------------------------------------------------------------------
// Proposals list
// ---------------------------------------------------------------------------

int HarmonizationWidget::getNumRows()
{
    return (int) edited.size();
}

void HarmonizationWidget::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool isSelected)
{
    if (! juce::isPositiveAndBelow (row, (int) edited.size()))
        return;
    const auto& h = edited[(std::size_t) row];
    auto r = juce::Rectangle<int> (0, 0, width, height);

    if (isSelected)
    {
        g.setColour (colours::accent.withAlpha (0.18f));
        g.fillRect (r);
        g.setColour (colours::accent);
        g.fillRect (r.removeFromLeft (3));
    }
    g.setColour (colours::dim.withAlpha (0.6f));
    g.drawHorizontalLine (height - 1, 0.0f, (float) width);

    r = juce::Rectangle<int> (0, 0, width, height).reduced (10, 3);
    auto left = r.removeFromLeft (230);
    g.setColour (colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (juce::String::fromUTF8 (h.name.c_str()), left.removeFromTop (left.getHeight() / 2), juce::Justification::centredLeft, true);
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    const bool modified = row < (int) results.size() && results[(std::size_t) row].numerals() != h.numerals();
    g.drawText (juce::String::fromUTF8 ("Notes de la mélodie dans l'accord : ") + juce::String (juce::roundToInt (h.fit * 100.0)) + " %"
                    + (modified ? juce::String::fromUTF8 (" · modifiée") : juce::String()),
                left, juce::Justification::centredLeft, true);

    g.setColour (colours::text);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText (symbols (h), r.removeFromTop (r.getHeight() / 2), juce::Justification::centredLeft, true);
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText (juce::String::fromUTF8 (h.numerals().c_str()), r, juce::Justification::centredLeft, true);
}

void HarmonizationWidget::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    selectProposal (row);
}

void HarmonizationWidget::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    selectProposal (row);
    startPlayback();
}

// ---------------------------------------------------------------------------
// Layout
// ---------------------------------------------------------------------------

void HarmonizationWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
}

void HarmonizationWidget::resized()
{
    auto area = getLocalBounds().reduced (10, 8);

    using Item = ToolGroup::Item;
    constexpr int groupGap = 8;

    // Row 1: the key, then writing the melody; the sound on the right.
    auto row1 = area.removeFromTop (ToolGroup::kRowHeight);
    soundBox.setBounds (toolbarControlsArea (row1.removeFromRight (120)).reduced (0, 1));
    row1.removeFromRight (groupGap);
    keyGroup.layout (row1, { Item { &keyLabel, 150 }, Item { &detectKeyButton } });
    row1.removeFromLeft (groupGap);
    inputGroup.layout (row1, { Item { &durationLabel, 40 }, Item { &durationBox, 124 }, Item { &stepInputToggle, 0, 6 },
                               Item { &undoButton, 0, 4 }, Item { &clearButton } });

    // Row 2: how often the chords change, the playback, and the way out to the progression.
    area.removeFromTop (2);
    auto row2 = area.removeFromTop (ToolGroup::kRowHeight);
    insertButton.setButtonText (juce::String::fromUTF8 (row2.getWidth() >= 1000 ? "Insérer dans la progression…" : "Insérer…"));
    insertButton.setBounds (toolbarControlsArea (row2.removeFromRight (insertButton.getIdealWidth (true))).reduced (0, 1));
    row2.removeFromRight (groupGap);
    rhythmGroup.layout (row2, { Item { &rhythmLabel, 52 }, Item { &rhythmBox, 170 } });
    row2.removeFromLeft (groupGap);
    playGroup.layout (row2, { Item { &playButton }, Item { &tempoLabel, 50, 4 }, Item { &tempoSlider, 140 },
                              Item { &melodyToggle, 0, 6 }, Item { &chordsToggle }, Item { &loopToggle } });

    area.removeFromTop (4);
    info.setBounds (area.removeFromTop (20));
    area.removeFromTop (4);

    const int listHeight = juce::jlimit (120, 330, area.getHeight() * 2 / 5);
    proposals.setBounds (area.removeFromBottom (listHeight));
    area.removeFromBottom (6);
    roll.setBounds (area);
}

} // namespace mbox
