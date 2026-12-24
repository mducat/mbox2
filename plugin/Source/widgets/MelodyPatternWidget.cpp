#include "MelodyPatternWidget.h"

#include "../state/CompositionLines.h"
#include "../state/CompositionMidi.h"

#include <algorithm>
#include <cmath>

namespace mbox
{

namespace
{
    struct DurationChoice { int ticks; const char* label; };
    constexpr DurationChoice kNoteValues[] {
        { 3, "Double croche" }, { 4, "Croche de triolet" }, { 6, "Croche" }, { 9, "Croche point\xc3\xa9" "e" },
        { 8, "Noire de triolet" }, { 12, "Noire" }, { 18, "Noire point\xc3\xa9" "e" }, { 24, "Blanche" },
        { 36, "Blanche point\xc3\xa9" "e" }, { 48, "Ronde" },
    };
    constexpr int kDefaultNoteValue = 3; // Croche (1-based id)

    struct TranspositionChoice { theory::PatternTransposition mode; const char* label; const char* tip; };
    constexpr TranspositionChoice kTranspositions[] {
        { theory::PatternTransposition::followChord, "Suit l'accord",
          "Le bloc garde son r\xc3\xb4le sur l'accord o\xc3\xb9 on le colle : un arp\xc3\xa8ge de do coll\xc3\xa9 sur fa devient un arp\xc3\xa8ge de fa "
          "(transposition par degr\xc3\xa9s de la gamme, octave la plus proche de la souris)" },
        { theory::PatternTransposition::diatonic, "Dans la gamme",
          "La premi\xc3\xa8re note va sur la note de la gamme sous la souris, les autres suivent par degr\xc3\xa9s : "
          "une tierce majeure peut devenir mineure (transposition tonale)" },
        { theory::PatternTransposition::real, "Intervalles exacts",
          "La premi\xc3\xa8re note va sous la souris, tous les intervalles sont gard\xc3\xa9s au pas pr\xc3\xa8s (transposition r\xc3\xa9" "elle, peut sortir de la gamme)" },
        { theory::PatternTransposition::exact, "Hauteurs exactes", "Les notes du bloc telles quelles, seul le moment change" },
    };

    std::vector<WrittenNote> notesOf (const std::vector<ShownLineNote>& shown)
    {
        std::vector<WrittenNote> out;
        for (const auto& s : shown)
            out.push_back (s.note);
        return out;
    }

    int endOf (const theory::Motif& m)
    {
        int end = 0;
        for (const auto& n : m)
            end = std::max (end, n.end());
        return end;
    }

    juce::String quoted (const std::string& name)
    {
        return juce::String::fromUTF8 ("\xc2\xab ") + juce::String::fromUTF8 (name.c_str()) + juce::String::fromUTF8 (" \xc2\xbb");
    }
} // namespace

MelodyPatternWidget::MelodyPatternWidget (AppState& s) : Widget (s)
{
    for (auto* g : { &lineGroup, &writeGroup, &playGroup, &blockGroup })
        addAndMakeVisible (g);

    auto setupLabel = [this] (juce::Label& l, const char* text, juce::Justification j = juce::Justification::centredRight)
    {
        l.setText (juce::String::fromUTF8 (text), juce::dontSendNotification);
        l.setColour (juce::Label::textColourId, colours::textDim);
        l.setJustificationType (j);
        addAndMakeVisible (l);
    };
    setupLabel (durationLabel, "Note");
    setupLabel (tempoLabel, "Tempo");
    setupLabel (pasteLabel, "Coller");
    setupLabel (libraryTitle, "Biblioth\xc3\xa8que de blocs", juce::Justification::centredLeft);
    setupLabel (editorTitle, "Bloc", juce::Justification::centredLeft);
    setupLabel (lengthLabel, "Longueur");
    libraryTitle.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    libraryTitle.setColour (juce::Label::textColourId, colours::text);
    editorTitle.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    editorTitle.setColour (juce::Label::textColourId, colours::text);

    // Which line the roll writes.
    for (auto* b : { &melodyButton, &bassButton })
    {
        b->setRadioGroupId (1);
        addAndMakeVisible (*b);
        b->onClick = [this]
        {
            arm (false);
            roll.setSelection ({});
            roll.fitPitchRange();
            refreshLine();
            roll.fitPitchRange();
        };
    }
    melodyButton.setToggleState (true, juce::dontSendNotification);
    melodyButton.setTooltip (juce::String::fromUTF8 ("Écrire la mélodie de la composition (la portée au-dessus des accords)"));
    bassButton.setTooltip (juce::String::fromUTF8 ("Écrire la basse de la composition (la portée sous les accords)"));
    ghostToggle.setToggleState (true, juce::dontSendNotification);
    ghostToggle.setTooltip (juce::String::fromUTF8 ("Montre l'autre ligne en gris (la basse sous la mélodie, ou l'inverse), et la fait entendre"));
    ghostToggle.onClick = [this] { refreshLine(); };
    addAndMakeVisible (ghostToggle);

    int id = 1;
    for (const auto& d : kNoteValues)
        durationBox.addItem (juce::String::fromUTF8 (d.label), id++);
    durationBox.setSelectedId (kDefaultNoteValue, juce::dontSendNotification);
    durationBox.setTooltip (juce::String::fromUTF8 ("Durée des notes écrites d'un clic, et grille sur laquelle elles se placent"));
    durationBox.onChange = [this]
    {
        roll.setNoteLength (noteLengthTicks());
        editor.setNoteLength (noteLengthTicks());
    };
    addAndMakeVisible (durationBox);

    clearButton.setTooltip (juce::String::fromUTF8 ("Efface toutes les notes de la ligne (Ctrl+Z pour revenir)"));
    clearButton.onClick = [this] { writeLine ({}, editingBass() ? "effacer la basse" : "effacer la m\xc3\xa9lodie"); };
    addAndMakeVisible (clearButton);

    dragLineButton.setTooltip (juce::String::fromUTF8 ("Glisser la ligne (mélodie ou basse) sur une piste, un canal ou le piano roll du DAW"));
    dragLineButton.getContent = [this]
    { return dragContent (roll.getNotes(), partName (editingBass() ? CompositionPart::bass : CompositionPart::melody)); };
    dragBlockButton.setTooltip (juce::String::fromUTF8 ("Glisser le bloc choisi, tel qu'il est écrit, sur une piste, un canal ou le piano roll du DAW"));
    dragBlockButton.getContent = [this]() -> std::optional<MidiDragContent>
    {
        const auto* p = currentPattern();
        return p != nullptr ? dragContent (p->notes, juce::String::fromUTF8 (p->name.c_str())) : std::nullopt;
    };
    for (auto* b : { &dragLineButton, &dragBlockButton })
    {
        b->onMessage = [this] (const juce::String& text)
        {
            notice = text;
            updateInfo();
        };
        addAndMakeVisible (*b);
    }

    playButton.setTooltip (juce::String::fromUTF8 ("Écoute les accords et les lignes de la composition"));
    playButton.onClick = [this] { playing ? stopPlayback() : startPlayback(); };
    addAndMakeVisible (playButton);
    tempoSlider.setRange (40.0, 220.0, 1.0);
    tempoSlider.setValue (90.0, juce::dontSendNotification);
    tempoSlider.setTextValueSuffix (" BPM");
    tempoSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 70, 22);
    addAndMakeVisible (tempoSlider);
    addAndMakeVisible (loopToggle);
    addAndMakeVisible (soundBox);

    createButton.setTooltip (juce::String::fromUTF8 ("Fait un bloc des notes sélectionnées (glisser dans la grille pour les choisir, "
                                                     "Maj+clic pour en ajouter)"));
    createButton.onClick = [this] { createFromSelection(); };
    addAndMakeVisible (createButton);

    id = 1;
    for (const auto& t : kTranspositions)
        transpositionBox.addItem (juce::String::fromUTF8 (t.label), id++);
    transpositionBox.setSelectedId (1, juce::dontSendNotification);
    transpositionBox.onChange = [this]
    {
        if (const int i = transpositionBox.getSelectedId() - 1; i >= 0 && i < (int) std::size (kTranspositions))
            transpositionBox.setTooltip (juce::String::fromUTF8 (kTranspositions[i].tip));
        roll.setPastePreview (armed ? [this] (int tick, int note) { return placedAt (tick, note); } : std::function<theory::Motif (int, int)> {});
    };
    transpositionBox.setTooltip (juce::String::fromUTF8 (kTranspositions[0].tip));
    addAndMakeVisible (transpositionBox);

    fitToggle.setTooltip (juce::String::fromUTF8 ("Les notes du bloc qui tombent sur un temps et ne sont pas dans l'accord "
                                                  "vont sur la note de l'accord la plus proche"));
    fitToggle.onClick = [this] { if (armed) arm (true); };
    addAndMakeVisible (fitToggle);

    pasteEndButton.setTooltip (juce::String::fromUTF8 ("Colle le bloc choisi juste après la dernière note de la ligne "
                                                       "(double-clic sur un bloc aussi)"));
    pasteEndButton.onClick = [this] { pasteAtEnd(); };
    addAndMakeVisible (pasteEndButton);

    info.setColour (juce::Label::textColourId, colours::textDim);
    info.setFont (juce::FontOptions (12.0f));
    addAndMakeVisible (info);

    // The roll of the line.
    roll.setEmptyText (juce::String::fromUTF8 ("Cliquez dans la grille pour écrire une note, glissez pour sélectionner des notes,\n"
                                               "puis « Créer un bloc ». Un clic sur un bloc de la bibliothèque le colle où vous cliquez."));
    roll.onEdited = [this] (theory::Motif notes) { writeLine (notes, editingBass() ? "\xc3\xa9" "crire la basse" : "\xc3\xa9" "crire la m\xc3\xa9lodie"); };
    roll.onNotePreview = [this] (int note) { playNotes (*this, state, { note }, std::nullopt, 0.8f, 0.0, 0.45); };
    roll.onSelectionChanged = [this] { updateInfo(); };
    roll.onPaste = [this] (int tick, int note) { pasteAt (tick, note); };
    roll.onPasteCancelled = [this] { arm (false); };
    roll.onContextMenu = [this] (juce::PopupMenu& menu)
    {
        const auto n = static_cast<int> (roll.getSelection().size());
        menu.addItem (juce::String::fromUTF8 ("Créer un bloc avec la sélection") + (n > 0 ? " (" + juce::String (n) + (n > 1 ? " notes)" : " note)") : juce::String()),
                      n > 0, false, [this] { createFromSelection(); });
        if (const auto* p = currentPattern())
            menu.addItem (juce::String::fromUTF8 ("Coller ") + quoted (p->name) + juce::String::fromUTF8 (" à la fin"), [this] { pasteAtEnd(); });
    };
    addAndMakeVisible (roll);

    // The library.
    library.setModel (this);
    library.setRowHeight (54);
    library.setColour (juce::ListBox::backgroundColourId, colours::panel);
    library.setColour (juce::ListBox::outlineColourId, colours::dim);
    library.setOutlineThickness (1);
    addAndMakeVisible (library);

    newButton.setTooltip (juce::String::fromUTF8 ("Un bloc vide d'une mesure, à écrire dans le petit rouleau (il est pensé sur la tonique)"));
    newButton.onClick = [this] { newPattern(); };
    duplicateButton.setTooltip (juce::String::fromUTF8 ("Copie le bloc choisi, pour en faire une variante"));
    duplicateButton.onClick = [this] { duplicatePattern(); };
    deleteButton.setTooltip (juce::String::fromUTF8 ("Supprime le bloc choisi (Ctrl+Z pour revenir)"));
    deleteButton.onClick = [this] { deletePattern(); };
    for (auto* b : { &newButton, &duplicateButton, &deleteButton })
        addAndMakeVisible (*b);

    nameEditor.setTooltip ("Nom du bloc");
    nameEditor.setColour (juce::TextEditor::backgroundColourId, colours::panel);
    nameEditor.setColour (juce::TextEditor::outlineColourId, colours::dim);
    nameEditor.onReturnKey = [this] { renamePattern (nameEditor.getText()); roll.grabKeyboardFocus(); };
    nameEditor.onFocusLost = [this] { renamePattern (nameEditor.getText()); };
    addAndMakeVisible (nameEditor);

    for (int beats = 1; beats <= 16; ++beats)
        lengthBox.addItem (juce::String (beats) + " temps", beats);
    lengthBox.setTooltip (juce::String::fromUTF8 ("Place que prend le bloc : collé deux fois de suite, les copies se suivent"));
    lengthBox.onChange = [this] { setPatternLength (lengthBox.getSelectedId()); };
    addAndMakeVisible (lengthBox);

    playBlockButton.setTooltip (juce::String::fromUTF8 ("Écoute le bloc seul"));
    playBlockButton.onClick = [this]
    {
        if (const auto* p = currentPattern())
            playMotif (p->notes, false);
    };
    addAndMakeVisible (playBlockButton);

    editor.setShowsChordLane (false);
    editor.setNoteColour (colours::secondary);
    editor.setEmptyText (juce::String::fromUTF8 ("Cliquez pour écrire les notes du bloc"));
    editor.onEdited = [this] (theory::Motif notes) { editPatternNotes (notes); };
    editor.onNotePreview = [this] (int note) { playNotes (*this, state, { note }, std::nullopt, 0.8f, 0.0, 0.45); };
    addAndMakeVisible (editor);

    roll.setNoteLength (noteLengthTicks());
    editor.setNoteLength (noteLengthTicks());
    roll.setTuning (state.getTuning());
    editor.setTuning (state.getTuning());
    refreshChords();
    refreshLine();
    roll.fitPitchRange();
    if (! state.getPatterns().empty())
        current = 0;
    refreshEditor();
    updateInfo();
}

MelodyPatternWidget::~MelodyPatternWidget()
{
    stopTimer();
    library.setModel (nullptr);
}

// ---------------------------------------------------------------------------
// State

void MelodyPatternWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::tuningChanged) != 0)
    {
        roll.setTuning (state.getTuning());
        editor.setTuning (state.getTuning());
    }
    if ((changes & (AppState::progressionChanged | AppState::meterChanged | AppState::tuningChanged | AppState::keyChanged
                    | AppState::notationChanged)) != 0)
        refreshChords();
    if ((changes & (AppState::linesChanged | AppState::progressionChanged | AppState::meterChanged | AppState::tuningChanged
                    | AppState::keyChanged)) != 0)
    {
        if (playing)
            stopPlayback();
        refreshLine();
    }
    if ((changes & (AppState::patternsChanged | AppState::tuningChanged | AppState::keyChanged | AppState::meterChanged)) != 0)
    {
        const int count = static_cast<int> (state.getPatterns().size());
        if (current >= count)
            current = count - 1;
        if (current < 0 && count > 0)
            current = 0;
        if (current < 0)
            arm (false);
        refreshEditor();
        if (armed)
            arm (true); // the preview follows the new notes
    }
    updateInfo();
}

void MelodyPatternWidget::refreshChords()
{
    starts = state.chordStartTicks();
    const auto& meter = state.getTimeSignature();
    roll.setMeter (meter.barTicks(), meter.beatTicks());
    editor.setMeter (meter.barTicks(), meter.beatTicks());
    roll.setKey (state.getKey());
    editor.setKey (state.getKey());

    std::vector<patterns::RollChord> chords;
    const auto& progression = state.getProgression();
    for (std::size_t i = 0; i < progression.size(); ++i)
    {
        const auto& pc = progression[i];
        chords.push_back ({ starts[i], starts[i + 1],
                            juce::String::fromUTF8 ((pc.symbol.empty() ? pc.chord.symbol() : pc.symbol).c_str()),
                            juce::String::fromUTF8 (pc.degree.c_str()), pc.chord });
    }
    roll.setChords (std::move (chords));
    roll.setLimit (juce::jmax (1, starts.back()));
}

void MelodyPatternWidget::refreshLine()
{
    const auto lines = computeShownLines (state);
    const auto& mine = editingBass() ? lines.bass : lines.melody;
    const auto& other = editingBass() ? lines.melody : lines.bass;
    roll.setNotes (lineAsMotif (notesOf (mine), starts));
    roll.setGhostNotes (ghostToggle.getToggleState() ? lineAsMotif (notesOf (other), starts) : theory::Motif {});
}

void MelodyPatternWidget::writeLine (const theory::Motif& notes, const char* what)
{
    int dropped = 0;
    auto line = motifAsLine (notes, starts, &dropped);
    {
        const AppState::NamedUndoStep step (state, what);
        commitWrittenLine (state, voice(), std::move (line));
    }
    notice = dropped > 0 ? juce::String (dropped) + juce::String::fromUTF8 (dropped > 1 ? " notes tombent" : " note tombe")
                               + juce::String::fromUTF8 (" après la fin de la progression : ajoutez des accords pour les écrire.")
                         : juce::String();
    refreshLine();
    updateInfo();
}

int MelodyPatternWidget::noteLengthTicks() const
{
    const int i = durationBox.getSelectedId() - 1;
    return i >= 0 && i < (int) std::size (kNoteValues) ? kNoteValues[i].ticks : theory::kTicksPerQuarter;
}

// ---------------------------------------------------------------------------
// Blocks

std::vector<theory::PatternChord> MelodyPatternWidget::patternChords() const
{
    std::vector<theory::PatternChord> chords;
    const auto& progression = state.getProgression();
    for (std::size_t i = 0; i < progression.size() && i + 1 < starts.size(); ++i)
        chords.push_back ({ starts[i], starts[i + 1], progression[i].chord });
    return chords;
}

theory::PatternPlacement MelodyPatternWidget::placementAt (int tick, int anchorNote) const
{
    theory::PatternPlacement placement;
    placement.start = tick;
    placement.anchorNote = anchorNote;
    const int i = transpositionBox.getSelectedId() - 1;
    placement.transposition = i >= 0 && i < (int) std::size (kTranspositions) ? kTranspositions[i].mode : theory::PatternTransposition::followChord;
    placement.fitToChords = fitToggle.getToggleState();
    placement.beatTicks = state.getTimeSignature().beatTicks();
    return placement;
}

theory::Motif MelodyPatternWidget::placedAt (int tick, int anchorNote) const
{
    const auto* p = currentPattern();
    if (p == nullptr)
        return {};
    return theory::placePattern (*p, placementAt (tick, anchorNote), state.getKey(), patternChords());
}

const theory::MelodyPattern* MelodyPatternWidget::currentPattern() const
{
    const auto& all = state.getPatterns();
    return juce::isPositiveAndBelow (current, static_cast<int> (all.size())) ? &all[(std::size_t) current] : nullptr;
}

void MelodyPatternWidget::selectPattern (int index, bool shouldArm)
{
    if (! juce::isPositiveAndBelow (index, static_cast<int> (state.getPatterns().size())))
        return;
    current = index;
    refreshEditor();
    arm (shouldArm);
}

void MelodyPatternWidget::arm (bool shouldArm)
{
    armed = shouldArm && currentPattern() != nullptr && ! currentPattern()->notes.empty();
    roll.setPastePreview (armed ? [this] (int tick, int note) { return placedAt (tick, note); } : std::function<theory::Motif (int, int)> {});
    if (armed)
        roll.grabKeyboardFocus();
    library.repaint();
    updateInfo();
}

void MelodyPatternWidget::pasteAt (int tick, int anchorNote)
{
    const auto* p = currentPattern();
    if (p == nullptr || p->notes.empty())
        return;
    const auto placed = placedAt (tick, anchorNote);
    const auto name = p->name;
    const int regionEnd = tick + p->length;
    writeLine (theory::pasteIntoLine (roll.getNotes(), placed, regionEnd),
               ("coller le bloc " + quoted (name)).toRawUTF8());
    if (notice.isEmpty())
        notice = juce::String::fromUTF8 ("Bloc ") + quoted (name) + juce::String::fromUTF8 (" collé mesure ")
               + juce::String (tick / state.getTimeSignature().barTicks() + 1) + ".";
    playMotif (placed, true);
    updateInfo();
}

void MelodyPatternWidget::pasteAtEnd()
{
    const auto* p = currentPattern();
    if (p == nullptr || p->notes.empty())
    {
        notice = juce::String::fromUTF8 ("Choisissez d'abord un bloc dans la bibliothèque (ou créez-en un).");
        updateInfo();
        return;
    }
    const auto& line = roll.getNotes();
    const int beat = state.getTimeSignature().beatTicks();
    const int end = endOf (line);
    const int tick = (end + beat - 1) / beat * beat;
    // The first note near the last note of the line, or where the block was written.
    const int anchor = line.empty() ? p->notes.front().note : line.back().note;
    pasteAt (tick, anchor);
    roll.scrollToTick (tick);
}

void MelodyPatternWidget::createFromSelection()
{
    auto selected = roll.selectedNotes();
    if (selected.empty())
    {
        notice = juce::String::fromUTF8 ("Sélectionnez d'abord des notes : glissez dans la grille autour d'elles (Maj+clic pour en ajouter).");
        updateInfo();
        return;
    }
    std::sort (selected.begin(), selected.end(), [] (const auto& a, const auto& b) { return a.start < b.start; });

    // The chord under the first note: the block remembers its role on it.
    std::optional<theory::PitchClass> root;
    const auto& progression = state.getProgression();
    for (std::size_t i = 0; i < progression.size() && i + 1 < starts.size(); ++i)
        if (selected.front().start >= starts[i] && selected.front().start < starts[i + 1])
            root = progression[i].chord.root();

    auto all = state.getPatterns();
    all.push_back (theory::makePattern (std::move (selected), theory::nextPatternName (all), root, state.getTimeSignature().beatTicks(), editingBass()));
    const auto name = all.back().name;
    state.setPatterns (std::move (all), "cr\xc3\xa9" "er un bloc");
    current = static_cast<int> (state.getPatterns().size()) - 1;
    library.updateContent();
    library.selectRow (current, false, true);
    refreshEditor();
    notice = juce::String::fromUTF8 ("Bloc ") + quoted (name) + juce::String::fromUTF8 (" créé : cliquez dessus puis dans la grille pour le coller.");
    updateInfo();
}

void MelodyPatternWidget::newPattern()
{
    auto all = state.getPatterns();
    theory::MelodyPattern p;
    p.name = theory::nextPatternName (all);
    p.length = state.getTimeSignature().barTicks();
    p.chordRoot = state.getKey().tonic(); // written on the tonic
    p.bass = editingBass();
    all.push_back (std::move (p));
    state.setPatterns (std::move (all), "nouveau bloc");
    selectPattern (static_cast<int> (state.getPatterns().size()) - 1, false);
    editor.fitPitchRange();
}

void MelodyPatternWidget::duplicatePattern()
{
    const auto* p = currentPattern();
    if (p == nullptr)
        return;
    auto all = state.getPatterns();
    auto copy = *p;
    copy.name = theory::nextPatternName (all);
    all.insert (all.begin() + current + 1, std::move (copy));
    state.setPatterns (std::move (all), "dupliquer un bloc");
    selectPattern (current + 1, false);
}

void MelodyPatternWidget::deletePattern()
{
    if (currentPattern() == nullptr)
        return;
    auto all = state.getPatterns();
    all.erase (all.begin() + current);
    arm (false);
    state.setPatterns (std::move (all), "supprimer un bloc");
}

void MelodyPatternWidget::renamePattern (const juce::String& name)
{
    const auto* p = currentPattern();
    const auto text = name.trim().toStdString();
    if (p == nullptr || text.empty() || text == p->name)
    {
        if (p != nullptr)
            nameEditor.setText (juce::String::fromUTF8 (p->name.c_str()), false);
        return;
    }
    auto all = state.getPatterns();
    all[(std::size_t) current].name = text;
    state.setPatterns (std::move (all), "renommer un bloc");
}

void MelodyPatternWidget::setPatternLength (int beats)
{
    const auto* p = currentPattern();
    if (p == nullptr || beats <= 0)
        return;
    const int length = beats * state.getTimeSignature().beatTicks();
    if (length == p->length)
        return;
    auto all = state.getPatterns();
    auto& changed = all[(std::size_t) current];
    changed.length = length;
    std::erase_if (changed.notes, [length] (const theory::MotifNote& m) { return m.start >= length; });
    for (auto& m : changed.notes)
        m.length = juce::jmin (m.length, length - m.start);
    state.setPatterns (std::move (all), "changer la longueur d'un bloc");
}

void MelodyPatternWidget::editPatternNotes (const theory::Motif& notes)
{
    if (currentPattern() == nullptr)
        return;
    auto all = state.getPatterns();
    all[(std::size_t) current].notes = notes;
    state.setPatterns (std::move (all), "modifier un bloc");
}

void MelodyPatternWidget::refreshEditor()
{
    library.updateContent();
    if (current >= 0)
        library.selectRow (current, false, true);
    else
        library.deselectAllRows();
    library.repaint();

    const auto* p = currentPattern();
    const bool has = p != nullptr;
    for (juce::Component* c : { (juce::Component*) &nameEditor, (juce::Component*) &lengthBox, (juce::Component*) &playBlockButton,
                                (juce::Component*) &editor, (juce::Component*) &duplicateButton, (juce::Component*) &deleteButton,
                                (juce::Component*) &pasteEndButton, (juce::Component*) &dragBlockButton })
        c->setEnabled (has);
    if (! has)
    {
        editorTitle.setText ("Bloc", juce::dontSendNotification);
        nameEditor.setText ({}, false);
        editor.setNotes ({});
        editor.setLimit (state.getTimeSignature().barTicks());
        return;
    }

    if (! nameEditor.hasKeyboardFocus (true))
        nameEditor.setText (juce::String::fromUTF8 (p->name.c_str()), false);
    auto title = juce::String::fromUTF8 ("Bloc choisi");
    if (p->chordRoot)
        title << juce::String::fromUTF8 (" (pensé sur ") << juce::String::fromUTF8 (p->chordRoot->convertedTo (state.getDivisions()).name().c_str()) << ")";
    editorTitle.setText (title, juce::dontSendNotification);
    const int beat = state.getTimeSignature().beatTicks();
    lengthBox.setSelectedId (juce::jlimit (1, 16, (p->length + beat - 1) / beat), juce::dontSendNotification);
    const bool first = editor.getNotes().empty();
    editor.setNotes (p->notes);
    editor.setLimit (p->length);
    if (first)
        editor.fitPitchRange();
}

void MelodyPatternWidget::updateInfo()
{
    juce::String text;
    if (armed && currentPattern() != nullptr)
    {
        text = juce::String::fromUTF8 ("Coller ") + quoted (currentPattern()->name)
             + juce::String::fromUTF8 (" : cliquez dans la grille (la souris donne le moment et la hauteur de départ). "
                                       "Échap ou clic droit pour arrêter.");
    }
    else if (state.getProgression().empty())
    {
        text = juce::String::fromUTF8 ("Écrivez d'abord des accords (onglet Composition) : la mélodie et la basse se posent sur eux.");
    }
    else
    {
        const auto n = roll.getSelection().size();
        if (n > 0)
            text = juce::String ((int) n) + (n > 1 ? juce::String::fromUTF8 (" notes sélectionnées : « Créer un bloc » en fait un bloc. ")
                                                     : juce::String::fromUTF8 (" note sélectionnée. "));
        text += notice;
    }
    info.setText (text, juce::dontSendNotification);
}

std::optional<MidiDragContent> MelodyPatternWidget::dragContent (const theory::Motif& notes, const juce::String& name) const
{
    if (notes.empty())
        return std::nullopt;

    midiexport::Song song;
    song.tempoBpm = quartersPerMinute (state, tempoSlider.getValue());
    song.numerator = state.getTimeSignature().numerator;
    song.denominator = state.getTimeSignature().denominator;
    song.tuning = state.getTuning();
    midiexport::Track track { name, 1, {} };
    constexpr double tickBeats = 1.0 / theory::kTicksPerQuarter;
    for (const auto& n : notes)
        track.notes.push_back ({ n.note, n.start * tickBeats, n.end() * tickBeats, 0.8f });
    song.tracks = { std::move (track) };
    return MidiDragContent { std::move (song), name };
}

// ---------------------------------------------------------------------------
// Sound

double MelodyPatternWidget::secondsPerTick() const
{
    // The tempo counts the beats of the time signature (dotted quarters in 6/8).
    return 60.0 / juce::jmax (1.0, tempoSlider.getValue()) / state.getTimeSignature().beatTicks();
}

void MelodyPatternWidget::playMotif (const theory::Motif& notes, bool withChords)
{
    if (notes.empty() || playing)
        return;
    stopAllNotes (*this);
    const double tick = secondsPerTick();
    int origin = notes.front().start, end = notes.front().end();
    for (const auto& n : notes)
    {
        origin = juce::jmin (origin, n.start);
        end = juce::jmax (end, n.end());
    }
    for (const auto& n : notes)
        playNotes (*this, state, { n.note }, std::nullopt, 0.85f, (n.start - origin) * tick, n.length * tick * 0.95);
    if (withChords)
    {
        const auto& progression = state.getProgression();
        for (std::size_t i = 0; i < progression.size() && i + 1 < starts.size(); ++i)
        {
            const int from = juce::jmax (starts[i], origin), to = juce::jmin (starts[i + 1], end);
            if (from < to)
                playNotes (*this, state, progression[i].notes, std::nullopt, 0.45f, (from - origin) * tick, (to - from) * tick * 0.97);
        }
    }
}

void MelodyPatternWidget::startPlayback()
{
    if (starts.back() <= 0 || ! SoundSelector::chosenInstrument (*this))
        return;
    stopAllNotes (*this);
    const double tick = secondsPerTick();
    const auto& progression = state.getProgression();
    for (std::size_t i = 0; i < progression.size(); ++i)
        playNotes (*this, state, progression[i].notes, std::nullopt, 0.45f, starts[i] * tick, (starts[i + 1] - starts[i]) * tick * 0.97);

    const auto lines = computeShownLines (state);
    const bool bothLines = ghostToggle.getToggleState();
    for (const auto* line : { &lines.melody, &lines.bass })
    {
        const bool mine = (line == &lines.bass) == editingBass();
        if (! mine && ! bothLines)
            continue;
        for (const auto& n : lineAsMotif (notesOf (*line), starts))
            playNotes (*this, state, { n.note }, std::nullopt, mine ? 0.9f : 0.7f, n.start * tick, n.length * tick * 0.95);
    }

    playLengthSeconds = starts.back() * tick;
    playing = true;
    playStartMs = juce::Time::getMillisecondCounterHiRes();
    playButton.setButtonText ("Stop");
    playButton.setIcon (Icon::stop);
    tempoSlider.setEnabled (false);
    startTimerHz (30);
}

void MelodyPatternWidget::stopPlayback()
{
    if (! playing)
        return;
    playing = false;
    stopTimer();
    stopAllNotes (*this);
    roll.setPlayhead (-1);
    playButton.setButtonText ("Play");
    playButton.setIcon (Icon::play);
    tempoSlider.setEnabled (true);
}

void MelodyPatternWidget::timerCallback()
{
    const double elapsed = (juce::Time::getMillisecondCounterHiRes() - playStartMs) / 1000.0;
    if (elapsed >= playLengthSeconds)
    {
        playing = false; // let the last chord ring
        stopTimer();
        roll.setPlayhead (-1);
        playButton.setButtonText ("Play");
        playButton.setIcon (Icon::play);
        tempoSlider.setEnabled (true);
        if (loopToggle.getToggleState())
            startPlayback();
        return;
    }
    roll.setPlayhead (static_cast<int> (elapsed / secondsPerTick()));
}

// ---------------------------------------------------------------------------
// Library list

int MelodyPatternWidget::getNumRows()
{
    return static_cast<int> (state.getPatterns().size());
}

void MelodyPatternWidget::paintListBoxItem (int row, juce::Graphics& g, int width, int height, bool selected)
{
    const auto& all = state.getPatterns();
    if (! juce::isPositiveAndBelow (row, static_cast<int> (all.size())))
        return;
    const auto& p = all[(std::size_t) row];
    const bool isArmed = armed && row == current;

    auto area = juce::Rectangle<int> (0, 0, width, height).reduced (4, 3).toFloat();
    g.setColour (selected ? colours::accent.withAlpha (0.16f) : colours::background.withAlpha (0.5f));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (isArmed ? colours::secondary : (selected ? colours::accent.withAlpha (0.7f) : colours::dim));
    g.drawRoundedRectangle (area, 5.0f, isArmed ? 2.0f : 1.0f);

    // Mini roll on the right.
    auto inner = area.reduced (8.0f, 5.0f);
    auto mini = inner.removeFromRight (juce::jmin (120.0f, inner.getWidth() * 0.42f));
    g.setColour (colours::panel.darker (0.3f));
    g.fillRoundedRectangle (mini, 3.0f);
    if (! p.notes.empty())
    {
        const auto [lo, hi] = std::minmax_element (p.notes.begin(), p.notes.end(), [] (const auto& a, const auto& b) { return a.note < b.note; });
        const int range = juce::jmax (hi->note - lo->note, state.getDivisions() / 2);
        const float rowH = juce::jmax (2.0f, (mini.getHeight() - 6.0f) / (range + 1));
        const float xScale = (mini.getWidth() - 4.0f) / juce::jmax (1, p.length);
        const float base = mini.getBottom() - 3.0f - 0.5f * ((mini.getHeight() - 6.0f) - rowH * (hi->note - lo->note + 1));
        g.setColour (colours::textDim.withAlpha (0.4f));
        const int beat = state.getTimeSignature().beatTicks();
        for (int t = beat; t < p.length; t += beat)
            g.drawVerticalLine (static_cast<int> (mini.getX() + 2.0f + t * xScale), mini.getY() + 2.0f, mini.getBottom() - 2.0f);
        g.setColour (p.bass ? colours::accent.darker (0.2f) : colours::secondary);
        for (const auto& m : p.notes)
            g.fillRoundedRectangle (mini.getX() + 2.0f + m.start * xScale, base - (m.note - lo->note + 1) * rowH,
                                    juce::jmax (2.0f, m.length * xScale - 1.0f), juce::jmax (2.0f, rowH - 0.5f), 1.5f);
    }

    g.setColour (colours::text);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawFittedText (juce::String::fromUTF8 (p.name.c_str()) + (p.bass ? juce::String::fromUTF8 (" · basse") : juce::String()),
                      inner.removeFromTop (inner.getHeight() * 0.5f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    g.setColour (colours::textDim);
    g.setFont (juce::FontOptions (11.0f));
    auto description = juce::String::fromUTF8 (theory::describePattern (p, state.getKey(), state.getTimeSignature().beatTicks()).c_str());
    if (p.notes.empty())
        description = juce::String::fromUTF8 ("vide : écrivez-le en dessous");
    g.drawFittedText (description, inner.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void MelodyPatternWidget::listBoxItemClicked (int row, const juce::MouseEvent&)
{
    // A click arms the block for pasting; a second click on the armed block stops.
    if (row == current && armed)
        arm (false);
    else
        selectPattern (row, true);
}

void MelodyPatternWidget::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    selectPattern (row, false);
    pasteAtEnd();
}

void MelodyPatternWidget::selectedRowsChanged (int lastRowSelected)
{
    if (lastRowSelected >= 0 && lastRowSelected != current)
        selectPattern (lastRowSelected, false);
}

// ---------------------------------------------------------------------------
// Layout

void MelodyPatternWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
}

void MelodyPatternWidget::resized()
{
    auto area = getLocalBounds().reduced (10, 8);
    using Item = ToolGroup::Item;
    constexpr int groupGap = 8;
    const bool wide = area.getWidth() >= 1100;

    // Row 1: the line, writing, playback; the sound on the right.
    auto row1 = area.removeFromTop (ToolGroup::kRowHeight);
    soundBox.setBounds (toolbarControlsArea (row1.removeFromRight (120)).reduced (0, 1));
    row1.removeFromRight (groupGap);
    lineGroup.layout (row1, { Item { &melodyButton }, Item { &bassButton }, Item { &ghostToggle, 0, 6 } }, wide);
    row1.removeFromLeft (groupGap);
    writeGroup.layout (row1, { Item { &durationLabel, 40 }, Item { &durationBox, 150 }, Item { &clearButton, 0, 4 }, Item { &dragLineButton, 0, 4 } }, wide);
    row1.removeFromLeft (groupGap);
    playGroup.layout (row1, { Item { &playButton }, Item { &tempoLabel, 50, 4 }, Item { &tempoSlider, 140 }, Item { &loopToggle, 0, 4 } }, wide);

    // Row 2: the blocks.
    area.removeFromTop (2);
    auto row2 = area.removeFromTop (ToolGroup::kRowHeight);
    blockGroup.layout (row2, { Item { &createButton }, Item { &pasteLabel, 52, 8 }, Item { &transpositionBox, 170 },
                               Item { &fitToggle, 0, 6 }, Item { &pasteEndButton, 0, 6 } });

    area.removeFromTop (4);
    info.setBounds (area.removeFromTop (20));
    area.removeFromTop (4);

    // The library on the right, the roll of the line on the left.
    auto side = area.removeFromRight (juce::jlimit (260, 380, area.getWidth() / 3));
    area.removeFromRight (8);
    roll.setBounds (area);

    libraryTitle.setBounds (side.removeFromTop (20));
    side.removeFromTop (2);
    auto buttons = side.removeFromTop (26);
    const int w = buttons.getWidth() / 3;
    newButton.setBounds (buttons.removeFromLeft (w).reduced (1, 0));
    duplicateButton.setBounds (buttons.removeFromLeft (w).reduced (1, 0));
    deleteButton.setBounds (buttons.reduced (1, 0));
    side.removeFromTop (4);

    const int editorHeight = juce::jlimit (150, 260, side.getHeight() / 2);
    auto editorArea = side.removeFromBottom (editorHeight);
    side.removeFromBottom (6);
    library.setBounds (side);

    editorTitle.setBounds (editorArea.removeFromTop (20));
    auto nameRow = editorArea.removeFromTop (24);
    playBlockButton.setBounds (nameRow.removeFromRight (playBlockButton.getIdealWidth (false) + 4));
    nameRow.removeFromRight (2);
    dragBlockButton.setShowsText (false);
    dragBlockButton.setBounds (nameRow.removeFromRight (dragBlockButton.getIdealWidth (false) + 4));
    nameRow.removeFromRight (4);
    lengthBox.setBounds (nameRow.removeFromRight (88));
    lengthLabel.setBounds (nameRow.removeFromRight (62));
    nameEditor.setBounds (nameRow);
    editorArea.removeFromTop (4);
    editor.setBounds (editorArea);
}

} // namespace mbox
