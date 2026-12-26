#include "TabEntryPane.h"

#include "../SoundSupport.h"
#include "../Widget.h"

#include <mbox/instrument/ChordFretting.h>

#include <algorithm>

namespace mbox::composition
{

namespace
{
    juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }
    juce::String u8 (const std::string& text) { return juce::String::fromUTF8 (text.c_str()); }

    instrument::Fretboard boardFor (const instrument::TuningPreset& preset, const AppState& state)
    {
        return instrument::Fretboard::fromPreset (preset, 22, state.getDivisions()); // the neck of the score
    }

    bool prefersFlats (const AppState& state)
    {
        return theory::SpelledKey::fromScale (state.getKey()).tonic.alter < 0;
    }

    std::optional<instrument::ShapeChord> readChord (const AppState& state, const instrument::Fretboard& board, const notation::TabChord& chord)
    {
        const auto written = chord.name.empty() ? std::nullopt : theory::parseChordSymbol (chord.name);
        return instrument::chordOfShape (board, chord.frets, prefersFlats (state), written);
    }

    /** "1 mes.", "2 temps", "1,5 temps". */
    juce::String durationText (int ticks, const theory::TimeSignature& meter)
    {
        const int bar = meter.barTicks();
        if (ticks <= 0)
            ticks = bar;
        if (ticks % bar == 0)
            return loc ("{0} mes.", juce::String (ticks / bar));
        const double beats = static_cast<double> (ticks) / meter.beatTicks();
        const int whole = juce::roundToInt (beats);
        return loc ("{0} temps", std::abs (beats - whole) < 1e-9 ? juce::String (whole) : juce::String (beats, 2).trimCharactersAtEnd ("0").replaceCharacter ('.', i18n::decimalSeparator()));
    }
} // namespace

std::vector<ProgressionChord> tabProgression (const AppState& state, const instrument::Fretboard& board, const std::vector<notation::TabChord>& chords)
{
    std::vector<ProgressionChord> result;
    for (const auto& c : chords)
        if (auto read = readChord (state, board, c))
        {
            const auto bass = theory::PitchClass::fromNote (read->notes.front(), board.stepsPerOctave());
            const auto degree = degreeInKey (state, read->chord, bass == read->chord.root() ? std::nullopt : std::optional (bass));
            result.push_back ({ read->chord, std::move (read->notes), degree, std::move (read->symbol), c.ticks, std::move (read->omitted), c.frets });
        }
    return result;
}

// ---------------------------------------------------------------------------
TabGrid::TabGrid()
{
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (true);
}

void TabGrid::setBoard (const instrument::Fretboard& b, std::vector<std::string> stringNames)
{
    board = b;
    strings = std::move (stringNames);
    selectedString = juce::jlimit (0, juce::jmax (0, board.numStrings() - 1), selectedString);
    typing = false;
    setSize (idealWidth(), idealHeight());
    repaint();
}

void TabGrid::setMeter (const theory::TimeSignature& m)
{
    meter = m;
    repaint();
}

void TabGrid::setContent (const std::vector<notation::TabChord>* content, std::vector<juce::String> chordNames)
{
    chords = content;
    names = std::move (chordNames);
    selectedChord = juce::jlimit (0, juce::jmax (0, numChords() - 1), selectedChord);
    setSize (idealWidth(), idealHeight());
    repaint();
}

void TabGrid::select (int chord, std::optional<int> string)
{
    typing = false;
    selectedChord = juce::jlimit (0, juce::jmax (0, numChords() - 1), chord);
    selectedString = juce::jlimit (0, juce::jmax (0, board.numStrings() - 1), string.value_or (selectedString));
    if (auto* view = findParentComponentOfClass<juce::Viewport>())
    {
        const auto column = columnBounds (selectedChord);
        const int left = view->getViewPositionX(), width = view->getMaximumVisibleWidth();
        if (column.getX() - kMargin < left)
            view->setViewPosition (column.getX() - kMargin, 0);
        else if (column.getRight() + kColumn / 2 > left + width)
            view->setViewPosition (column.getRight() + kColumn / 2 - width, 0);
    }
    repaint();
    if (onSelectionChanged)
        onSelectionChanged();
}

int TabGrid::idealWidth() const { return kMargin + (numChords() + 1) * kColumn; } // and the "+" column
int TabGrid::idealHeight() const { return kHeader + board.numStrings() * kRow + kFooter; }

juce::Rectangle<int> TabGrid::columnBounds (int chord) const
{
    return { kMargin + chord * kColumn, 0, kColumn, idealHeight() };
}

void TabGrid::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    const int numStrings = board.numStrings();
    const auto lineY = [&] (int string) { return static_cast<float> (kHeader + rowOf (string) * kRow) + 0.5f * static_cast<float> (kRow); };
    const float top = lineY (numStrings - 1), bottom = lineY (0);
    const float right = static_cast<float> (kMargin + numChords() * kColumn);

    g.setColour (colours::dim);
    for (int s = 0; s < numStrings; ++s)
        g.drawHorizontalLine (juce::roundToInt (lineY (s)), static_cast<float> (kMargin), right);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.setColour (colours::textDim);
    for (int s = 0; s < numStrings && s < static_cast<int> (strings.size()); ++s)
        g.drawText (u8 (strings[static_cast<std::size_t> (s)]), 0, kHeader + rowOf (s) * kRow, kMargin - 8, kRow, juce::Justification::centredRight);

    int tick = 0;
    for (int i = 0; i < numChords(); ++i)
    {
        const auto& chord = (*chords)[static_cast<std::size_t> (i)];
        const auto column = columnBounds (i);
        const bool current = i == selectedChord;
        if (current)
        {
            g.setColour (colours::accent.withAlpha (0.10f));
            g.fillRect (column);
        }
        if (tick % meter.barTicks() == 0)
        {
            g.setColour (colours::textDim);
            g.drawVerticalLine (column.getX(), top, bottom);
        }
        tick += chord.ticks > 0 ? chord.ticks : meter.barTicks();

        const auto name = i < static_cast<int> (names.size()) ? names[static_cast<std::size_t> (i)] : juce::String();
        g.setFont (juce::FontOptions (13.5f, juce::Font::bold));
        g.setColour (name.isEmpty() ? colours::secondary : current ? colours::accent : colours::text);
        g.drawFittedText (name.isEmpty() ? juce::String ("?") : name, column.withHeight (kHeader).reduced (2, 0), juce::Justification::centred, 1, 0.6f);

        g.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 14.0f, juce::Font::bold));
        for (int s = 0; s < numStrings && s < static_cast<int> (chord.frets.size()); ++s)
        {
            const int fret = chord.frets[static_cast<std::size_t> (s)];
            const auto cell = juce::Rectangle<int> (column.getX(), kHeader + rowOf (s) * kRow, kColumn, kRow).withSizeKeepingCentre (30, kRow - 3);
            const bool selected = current && s == selectedString;
            g.setColour (current ? colours::background.interpolatedWith (colours::accent, 0.10f) : colours::background);
            g.fillRect (cell.reduced (5, 0));
            if (selected)
            {
                g.setColour (colours::accent.withAlpha (hasKeyboardFocus (false) ? 0.45f : 0.2f));
                g.fillRoundedRectangle (cell.toFloat(), 4.0f);
                g.setColour (colours::accent);
                g.drawRoundedRectangle (cell.toFloat().reduced (0.5f), 4.0f, 1.2f);
            }
            g.setColour (fret < 0 ? colours::textDim.withAlpha (0.7f) : colours::text);
            g.drawText (fret < 0 ? juce::String ("x") : juce::String (fret), cell, juce::Justification::centred, false);
        }

        g.setFont (juce::FontOptions (11.0f));
        g.setColour (colours::textDim);
        g.drawText (durationText (chord.ticks, meter), column.withTop (column.getBottom() - kFooter), juce::Justification::centred);
    }

    g.setColour (colours::textDim);
    g.drawVerticalLine (juce::roundToInt (right), top, bottom);
    g.setColour (colours::accent);
    drawIcon (g, Icon::plus, columnBounds (numChords()).withSizeKeepingCentre (20, 20).toFloat(), colours::accent);
}

void TabGrid::mouseMove (const juce::MouseEvent& e)
{
    const bool onPlus = columnBounds (numChords()).contains (e.getPosition());
    setMouseCursor (e.x < kMargin ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
    setTooltip (e.x < kMargin ? juce::String()
                : onPlus ? loc ("Ajouter un accord")
                : e.y < kHeader ? loc ("Écouter l'accord")
                : e.y >= idealHeight() - kFooter ? loc ("Changer la durée de l'accord")
                                                 : loc ("Tapez le numéro de la case, x pour étouffer la corde. Flèches : se déplacer. Entrée : accord suivant"));
}

void TabGrid::mouseDown (const juce::MouseEvent& e)
{
    if (e.x < kMargin)
        return;
    const int chord = (e.x - kMargin) / kColumn;
    if (chord >= numChords())
    {
        if (chord == numChords() && onAddAfter)
            onAddAfter (numChords() - 1);
        return;
    }
    if (e.y < kHeader)
    {
        select (chord);
        if (onPlay)
            onPlay (chord);
        return;
    }
    if (e.y >= idealHeight() - kFooter)
    {
        select (chord);
        if (onDuration)
            onDuration (chord, columnBounds (chord).withTop (idealHeight() - kFooter));
        return;
    }
    select (chord, board.numStrings() - 1 - (e.y - kHeader) / kRow);
}

bool TabGrid::keyPressed (const juce::KeyPress& key)
{
    if (numChords() == 0 || key.getModifiers().isCommandDown() || key.getModifiers().isAltDown())
        return false;
    const auto character = key.getTextCharacter();
    const int code = key.getKeyCode();

    int digit = -1;
    if (character >= '0' && character <= '9')
        digit = static_cast<int> (character - '0');
    else if (code >= juce::KeyPress::numberPad0 && code <= juce::KeyPress::numberPad9)
        digit = code - juce::KeyPress::numberPad0;
    if (digit >= 0)
    {
        const int before = (*chords)[static_cast<std::size_t> (selectedChord)].frets[static_cast<std::size_t> (selectedString)];
        const bool completes = typing && before > 0 && before * 10 + digit <= board.numFrets();
        if (onFretTyped)
            onFretTyped (selectedChord, selectedString, completes ? before * 10 + digit : digit);
        typing = true;
        return true;
    }
    if (character == 'x' || character == 'X' || character == '-' || code == juce::KeyPress::deleteKey || code == juce::KeyPress::backspaceKey)
    {
        typing = false;
        if (onFretTyped)
            onFretTyped (selectedChord, selectedString, -1);
        return true;
    }
    if (code == juce::KeyPress::upKey)    { select (selectedChord, selectedString + 1); return true; }
    if (code == juce::KeyPress::downKey)  { select (selectedChord, selectedString - 1); return true; }
    if (code == juce::KeyPress::leftKey)  { select (selectedChord - 1); return true; }
    if (code == juce::KeyPress::rightKey) { select (selectedChord + 1); return true; }
    if (code == juce::KeyPress::returnKey)
    {
        typing = false;
        if (onAddAfter)
            onAddAfter (selectedChord);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
TabEntryPane::TabEntryPane (AppState& s, Session session, juce::Component* source)
    : state (s), soundSource (source), tuning (session.tuning), board (boardFor (*session.tuning, s)),
      addButton (Icon::plus, loc ("Ajouter")), copyButton (Icon::layers, loc ("Dupliquer")), removeButton (Icon::trash, loc ("Supprimer")),
      playButton (Icon::sound, loc ("Écouter l'accord")), playAllButton (Icon::play, loc ("Tout")),
      convertButton (loc ("Convertir depuis 12-TET")), insertButton (loc ("Insérer")), cancelButton (loc ("Annuler"))
{
    for (const auto* preset : instrument::stringTunings::presets())
        tuningBox.addItem (loc (preset->name), tuningBox.getNumItems() + 1);
    tuningBox.setTooltip (loc ("Instrument et accordage de la tablature"));
    tuningBox.onChange = [this]
    {
        const auto all = instrument::stringTunings::presets();
        if (const int i = tuningBox.getSelectedItemIndex(); juce::isPositiveAndBelow (i, static_cast<int> (all.size())))
            setTuning (*all[static_cast<std::size_t> (i)]);
    };
    addAndMakeVisible (tuningBox);

    help.setText (loc ("Remplissez les cases, cliquez sur le manche ou collez une tablature : les trois se suivent."), juce::dontSendNotification);
    help.setFont (juce::FontOptions (12.5f));
    help.setColour (juce::Label::textColourId, colours::textDim);
    addAndMakeVisible (help);

    convertButton.setTooltip (loc ("Pour une tablature écrite pour une guitare ordinaire : place chaque case sur la frette la plus proche du tempérament courant"));
    convertButton.onClick = [this] { convertFromSemitones(); };
    addChildComponent (convertButton);
    convertButton.setVisible (state.getDivisions() != theory::kDefaultDivisions);

    grid.setMeter (state.getTimeSignature());
    grid.onSelectionChanged = [this] { refresh(); };
    grid.onFretTyped = [this] (int chord, int string, int fret) { setFret (chord, string, fret); };
    grid.onAddAfter = [this] (int chord) { addChord (chord, false); };
    grid.onPlay = [this] (int chord) { play (chord, chord); };
    grid.onDuration = [this] (int chord, juce::Rectangle<int> area) { showDurations (chord, area); };
    viewport.setViewedComponent (&grid, false);
    viewport.setScrollBarsShown (false, true);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);

    addButton.setTooltip (loc ("Ajouter un accord vide après l'accord choisi (Entrée)"));
    addButton.onClick = [this] { addChord (grid.getSelectedChord(), false); };
    copyButton.setTooltip (loc ("Répéter l'accord choisi juste après, pour en modifier une corde ou deux"));
    copyButton.onClick = [this] { addChord (grid.getSelectedChord(), true); };
    removeButton.setTooltip (loc ("Supprimer l'accord choisi"));
    removeButton.onClick = [this] { removeChord(); };
    playButton.setTooltip (loc ("Écouter l'accord choisi, à la guitare"));
    playButton.onClick = [this] { play (grid.getSelectedChord(), grid.getSelectedChord()); };
    playAllButton.setTooltip (loc ("Écouter toute la tablature"));
    playAllButton.onClick = [this] { play (0, static_cast<int> (chords.size()) - 1); };
    for (auto* b : { &addButton, &copyButton, &removeButton, &playButton, &playAllButton })
    {
        b->setWantsKeyboardFocus (false);
        b->setMouseClickGrabsKeyboardFocus (false);
        addAndMakeVisible (b);
    }

    neck.onPositionClicked = [this] (instrument::FretPosition p)
    {
        const int chord = grid.getSelectedChord();
        const bool lift = chords[static_cast<std::size_t> (chord)].frets[static_cast<std::size_t> (p.string)] == p.fret;
        grid.select (chord, p.string);
        setFret (chord, p.string, lift ? -1 : p.fret);
        grid.grabKeyboardFocus();
    };
    addAndMakeVisible (neck);

    editor.setMultiLine (true, false);
    editor.setReturnKeyStartsNewLine (true);
    editor.setScrollbarsShown (true);
    editor.setFont (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), 13.0f, juce::Font::plain));
    editor.setColour (juce::TextEditor::backgroundColourId, colours::background);
    editor.setColour (juce::TextEditor::textColourId, colours::text);
    editor.setColour (juce::TextEditor::outlineColourId, colours::dim);
    editor.setColour (juce::TextEditor::focusedOutlineColourId, colours::accent);
    editor.setTextToShowWhenEmpty (loc ("Collez une tablature, ou tapez des doigtés depuis la corde grave : x02210 320003 | Am x02210 G 320003 |"),
                                   colours::textDim.withAlpha (0.6f));
    editor.onTextChange = [this] { readText(); };
    editor.onEscapeKey = [this] { close(); };
    addAndMakeVisible (editor);

    status.setFont (juce::FontOptions (13.0f));
    status.setJustificationType (juce::Justification::topLeft);
    status.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (status);

    fillPlacementBox (placementBox, state, session.placement);
    addAndMakeVisible (placementBox);

    insertButton.setColour (juce::TextButton::buttonColourId, colours::accent.withAlpha (0.35f));
    insertButton.setTooltip (loc ("Écrit les accords dans la composition, avec ces notes et ces doigtés"));
    insertButton.onClick = [this] { insert(); };
    addAndMakeVisible (insertButton);
    cancelButton.onClick = [this] { close(); };
    addAndMakeVisible (cancelButton);

    showTuning();
    editor.setText (session.text, false);
    readText();
    setSize (860, 690);
}

std::optional<instrument::ShapeChord> TabEntryPane::chordAt (int index) const
{
    return juce::isPositiveAndBelow (index, static_cast<int> (chords.size())) ? readChord (state, board, chords[static_cast<std::size_t> (index)])
                                                                               : std::nullopt;
}

void TabEntryPane::showTuning()
{
    const auto all = instrument::stringTunings::presets();
    for (std::size_t i = 0; i < all.size(); ++i)
        if (all[i] == tuning)
            tuningBox.setSelectedItemIndex (static_cast<int> (i), juce::dontSendNotification);
    grid.setBoard (board, notation::tabStringNames (*tuning));
    neck.setFretboard (board);
}

void TabEntryPane::setTuning (const instrument::TuningPreset& preset)
{
    if (&preset == tuning)
        return;
    const auto before = board;
    tuning = &preset;
    board = boardFor (preset, state);
    tuningRead = false;

    // As many strings: the same frets, tuned otherwise. Else the same chords, with a shape of the new instrument.
    if (board.numStrings() != before.numStrings())
        for (auto& c : chords)
        {
            std::vector<int> frets (static_cast<std::size_t> (board.numStrings()), -1);
            if (const auto read = readChord (state, before, c))
                if (const auto shapes = instrument::frettedShapes (board, instrument::frettingRequest (read->chord, read->notes, read->omitted), 1); ! shapes.empty())
                {
                    frets = shapes.front().voicing.frets;
                    c.name = read->symbol;
                }
            c.frets = std::move (frets);
        }
    showTuning();
    chordsEdited();
}

void TabEntryPane::readText()
{
    auto parsed = notation::parseTab (editor.getText().toStdString(), *tuning, state.getTimeSignature(), board.numFrets());
    tuningRead = parsed.writtenFor != nullptr;
    if (parsed.writtenFor != nullptr)
    {
        tuning = parsed.writtenFor;
        board = boardFor (*tuning, state);
    }
    chords = std::move (parsed.chords);
    errors = std::move (parsed.errors);
    loneNotes = parsed.loneNotes;
    if (chords.empty())
        chords.push_back ({ std::vector<int> (static_cast<std::size_t> (board.numStrings()), -1), {}, 0 });
    if (tuningRead)
        showTuning();
    refresh();
}

void TabEntryPane::chordsEdited()
{
    errors.clear();
    loneNotes = 0;
    editor.setText (u8 (notation::writeTab (chords, *tuning, state.getTimeSignature())), false);
    refresh();
}

void TabEntryPane::refresh()
{
    std::vector<juce::String> names;
    int numRead = 0, numStarted = 0;
    for (int i = 0; i < static_cast<int> (chords.size()); ++i)
    {
        const auto read = chordAt (i);
        names.push_back (read ? u8 (read->symbol) : juce::String());
        const auto& frets = chords[static_cast<std::size_t> (i)].frets;
        numRead += read ? 1 : 0;
        numStarted += ! read && std::any_of (frets.begin(), frets.end(), [] (int f) { return f >= 0; }) ? 1 : 0;
    }
    grid.setContent (&chords, std::move (names));

    const int selected = grid.getSelectedChord();
    const auto& frets = chords[static_cast<std::size_t> (selected)].frets;
    const auto read = chordAt (selected);
    instrument_ui::Snapshot snapshot;
    snapshot.stepsPerOctave = board.stepsPerOctave();
    snapshot.stringFrets = frets;
    for (int s = 0; s < board.numStrings(); ++s)
        if (const int f = frets[static_cast<std::size_t> (s)]; f >= 0)
        {
            snapshot.manual.insert (board.pitchAt (s, f));
            snapshot.classes.insert (snapshot.classOf (board.pitchAt (s, f)));
        }
    if (read)
        snapshot.rootClass = read->chord.root().value();
    snapshot.nameOf = [n = board.stepsPerOctave(), flats = prefersFlats (state)] (int pitch)
    { return u8 (theory::PitchClass::fromNote (pitch, n).name (flats)); };
    neck.setSnapshot (snapshot);

    juce::StringArray lines;
    if (numRead > 0)
        lines.add (juce::String (numRead) + (numRead > 1 ? loc (" accords prêts à insérer") : loc (" accord prêt à insérer"))
                   + (numStarted > 0 ? loc (numStarted > 1 ? ", {0} incomplets (il faut au moins deux notes différentes)" : ", {0} incomplet (il faut au moins deux notes différentes)", numStarted) : juce::String())
                   + (tuningRead ? loc (". Accordage lu dans la tablature : {0}", loc (tuning->name)) : juce::String()) + ".");
    else
        lines.add (loc ("Écrivez au moins deux notes pour former un accord."));
    if (loneNotes > 0)
        lines.add (juce::String (loneNotes) + (loneNotes > 1 ? loc (" notes seules laissées de côté.") : loc (" note seule laissée de côté.")));
    if (! errors.empty())
    {
        juce::StringArray bad;
        for (const auto& e : errors)
            bad.add (u8 (e.token) + " (" + u8 (e.reason) + ")");
        lines.add (loc ("Non lu : {0}", bad.joinIntoString (", ")));
    }
    if (convertButton.isVisible())
        lines.add (loc ("Les cases sont les frettes d'un manche en {0}-TET.", juce::String (board.stepsPerOctave())));
    status.setText (lines.joinIntoString (" "), juce::dontSendNotification);
    status.setColour (juce::Label::textColourId, errors.empty() ? colours::text : colours::secondary);

    insertButton.setEnabled (numRead > 0);
    playAllButton.setEnabled (numRead > 0);
    playButton.setEnabled (read.has_value());
    removeButton.setEnabled (chords.size() > 1 || std::any_of (frets.begin(), frets.end(), [] (int f) { return f >= 0; }));
}

void TabEntryPane::setFret (int chord, int string, int fret)
{
    auto& c = chords[static_cast<std::size_t> (chord)];
    if (c.frets[static_cast<std::size_t> (string)] == fret)
        return;
    c.frets[static_cast<std::size_t> (string)] = fret;
    c.name.clear(); // named after its notes from now on
    chordsEdited();
}

void TabEntryPane::addChord (int after, bool copy)
{
    notation::TabChord chord { std::vector<int> (static_cast<std::size_t> (board.numStrings()), -1), {}, 0 };
    const auto& previous = chords[static_cast<std::size_t> (after)];
    chord.ticks = previous.ticks;
    if (copy)
        chord = notation::TabChord (previous);
    chords.insert (chords.begin() + after + 1, std::move (chord));
    chordsEdited();
    grid.select (after + 1);
    grid.grabKeyboardFocus();
}

void TabEntryPane::removeChord()
{
    const int index = grid.getSelectedChord();
    if (chords.size() > 1)
        chords.erase (chords.begin() + index);
    else
        chords.front() = { std::vector<int> (static_cast<std::size_t> (board.numStrings()), -1), {}, 0 };
    chordsEdited();
    grid.select (juce::jmin (index, static_cast<int> (chords.size()) - 1));
}

void TabEntryPane::showDurations (int index, juce::Rectangle<int> area)
{
    const auto& meter = state.getTimeSignature();
    const int bar = meter.barTicks();
    const int current = chords[static_cast<std::size_t> (index)].ticks > 0 ? chords[static_cast<std::size_t> (index)].ticks : bar;

    std::vector<int> values;
    for (const int ticks : { meter.beatTicks() / 2, meter.beatTicks(), meter.beatTicks() * 3 / 2 })
        if (ticks >= ProgressionChord::kMinTicks)
            values.push_back (ticks);
    for (int beats = 2; beats < meter.beatsPerBar(); ++beats)
        values.push_back (beats * meter.beatTicks());
    values.push_back (bar);
    values.push_back (2 * bar);
    values.push_back (current);
    std::sort (values.begin(), values.end());
    values.erase (std::unique (values.begin(), values.end()), values.end());

    juce::PopupMenu menu;
    for (const int ticks : values)
        menu.addItem (ticks == bar ? loc ("1 mesure") : ticks == 2 * bar ? loc ("2 mesures") : durationText (ticks, meter), true, ticks == current,
                      [safe = juce::Component::SafePointer (this), index, ticks, bar]
                      {
                          if (safe == nullptr || index >= static_cast<int> (safe->chords.size()))
                              return;
                          safe->chords[static_cast<std::size_t> (index)].ticks = ticks == bar ? 0 : ticks;
                          safe->chordsEdited();
                      });
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (grid.localAreaToGlobal (area)));
}

void TabEntryPane::play (int first, int last)
{
    if (soundSource == nullptr)
        return;
    if (beforeInsert)
        beforeInsert();
    stopAllNotes (*soundSource);
    const auto& meter = state.getTimeSignature();
    double time = 0.0;
    for (int i = first; i <= last; ++i)
        if (const auto read = chordAt (i))
        {
            const int ticks = chords[static_cast<std::size_t> (i)].ticks > 0 ? chords[static_cast<std::size_t> (i)].ticks : meter.barTicks();
            const double length = first == last ? 2.0 : 0.6 * ticks / theory::kTicksPerQuarter; // 100 bpm
            playNotes (*soundSource, state, read->notes, sound::Instrument::guitar, 0.8f, time, length);
            time += length;
        }
}

void TabEntryPane::convertFromSemitones()
{
    const int n = board.stepsPerOctave();
    for (auto& c : chords)
        for (std::size_t s = 0; s < c.frets.size(); ++s)
            if (c.frets[s] > 0)
                c.frets[s] = juce::jlimit (0, board.numFrets(), instrument::pitchFromTwelveTet (tuning->openNotes[s] + c.frets[s], n)
                                                                    - board.pitchAt (static_cast<int> (s), 0));
    chordsEdited();
}

void TabEntryPane::insert()
{
    auto progression = tabProgression (state, board, chords);
    if (progression.empty())
        return;
    if (beforeInsert)
        beforeInsert();

    const auto where = placementOf (placementBox);
    int count = 0;
    {
        const AppState::NamedUndoStep step (state, tr ("insérer une tablature"));
        count = insertChords (state, std::move (progression), where);
    }
    juce::String summary;
    summary << loc ("{0}{1} depuis la tablature", count, count > 1 ? loc (" accords insérés") : loc (" accord inséré"));
    if (onInserted)
        onInserted ({ editor.getText(), tuning, where }, summary);
    close();
}

void TabEntryPane::close()
{
    if (auto* window = findParentComponentOfClass<juce::DialogWindow>())
        window->exitModalState (0);
}

void TabEntryPane::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);
}

void TabEntryPane::resized()
{
    auto area = getLocalBounds().reduced (12);
    auto top = area.removeFromTop (28);
    tuningBox.setBounds (top.removeFromLeft (230).reduced (0, 1));
    top.removeFromLeft (8);
    if (convertButton.isVisible())
        convertButton.setBounds (top.removeFromRight (180).reduced (0, 1));
    help.setBounds (top);
    area.removeFromTop (8);

    viewport.setBounds (area.removeFromTop (grid.idealHeight() + viewport.getScrollBarThickness() + 2));
    area.removeFromTop (6);
    auto tools = area.removeFromTop (28);
    for (auto* b : { &addButton, &copyButton, &removeButton, &playButton, &playAllButton })
    {
        b->setBounds (tools.removeFromLeft (b->getIdealWidth (true)));
        tools.removeFromLeft (b == &removeButton ? 20 : 6);
    }
    area.removeFromTop (8);

    auto buttons = area.removeFromBottom (28);
    cancelButton.setBounds (buttons.removeFromRight (90));
    buttons.removeFromRight (8);
    insertButton.setBounds (buttons.removeFromRight (110));
    placementBox.setBounds (buttons.removeFromLeft (240).reduced (0, 1));
    area.removeFromBottom (8);
    status.setBounds (area.removeFromBottom (38));
    area.removeFromBottom (4);

    neck.setBounds (area.removeFromTop (juce::jlimit (90, 170, area.getHeight() / 2)));
    area.removeFromTop (8);
    editor.setBounds (area);
}

// ---------------------------------------------------------------------------
ChordEntryTabs::ChordEntryTabs (std::unique_ptr<ChordTextDialog> symbols, std::unique_ptr<TabEntryPane> tablature, bool showTablature)
    : juce::TabbedComponent (juce::TabbedButtonBar::TabsAtTop)
{
    setTabBarDepth (30);
    setOutline (0);
    setColour (backgroundColourId, colours::panel);
    addTab (loc ("Accords"), colours::panel, symbols.release(), true);
    addTab (loc ("Tablature"), colours::panel, tablature.release(), true);
    // The tabs give their contents the size of the window: the first sizes are the ideal ones.
    setCurrentTabIndex (showTablature ? 1 : 0, false);
    ready = true;
    fitToTab();
}

void ChordEntryTabs::fitToTab()
{
    auto size = getCurrentTabIndex() == 1 ? juce::Rectangle<int> (860, 720) : juce::Rectangle<int> (620, 330);
    auto* window = findParentComponentOfClass<juce::DialogWindow>();
    const auto centre = window != nullptr ? window->getScreenBounds().getCentre() : juce::Point<int>();
    const auto* display = window != nullptr ? juce::Desktop::getInstance().getDisplays().getDisplayForPoint (centre)
                                            : juce::Desktop::getInstance().getDisplays().getPrimaryDisplay();
    if (display != nullptr)
        size = size.withHeight (juce::jmin (size.getHeight(), display->userArea.getHeight() - 60)); // room for the title bar
    setSize (size.getWidth(), size.getHeight());

    // The window grows around its centre, and stays on the screen.
    if (window != nullptr && display != nullptr)
        window->setBounds (window->getBounds().withCentre (centre).constrainedWithin (display->userArea.reduced (0, 30)));
}

void ChordEntryTabs::currentTabChanged (int index, const juce::String&)
{
    if (! ready)
        return;
    fitToTab();
    if (onTabChanged)
        onTabChanged (index == 1);
}

juce::Component::SafePointer<juce::DialogWindow> ChordEntryTabs::launch (juce::Component& parent, std::unique_ptr<ChordEntryTabs> tabs)
{
    auto* content = tabs.get();
    juce::DialogWindow::LaunchOptions options;
    options.content.setOwned (tabs.release());
    options.dialogTitle = loc ("Saisir des accords");
    options.dialogBackgroundColour = colours::panel;
    options.componentToCentreAround = &parent;
    options.escapeKeyTriggersCloseButton = true;
    options.useNativeTitleBar = true;
    options.resizable = true;
    juce::Component::SafePointer<juce::DialogWindow> window (options.launchAsync());
    if (window != nullptr)
    {
        window->setResizeLimits (480, 290, 1600, 1100);
        if (auto* symbols = dynamic_cast<ChordTextDialog*> (content->getCurrentContentComponent()))
            symbols->focusEditor();
    }
    return window;
}

} // namespace mbox::composition
