#include "ToneRowWidget.h"

namespace mbox
{

using theory::RowForm;
using theory::RowFormId;
using theory::ToneRow;

namespace
{
    constexpr int kPanelWidth = 300;
    constexpr double kNoteSeconds = 0.32;

    const juce::Colour primeColour     { 0xff4fc3f7 };
    const juce::Colour inversionColour { 0xffba68c8 };

    juce::Colour colourOf (RowForm f)
    {
        return f == RowForm::prime || f == RowForm::retrograde ? primeColour : inversionColour;
    }

    juce::String u8 (const char* text) { return juce::String::fromUTF8 (text); }

    /** Note name of a step; in 12-TET the usual atonal spelling C C# D Eb E F F# G Ab A Bb B. */
    juce::String noteName (int step, int divisions)
    {
        const bool flat = divisions == 12 && (step == 3 || step == 8 || step == 10);
        return u8 (theory::PitchClass (step, divisions).name (flat).c_str());
    }

    ToneRow defaultRow (int divisions)
    {
        if (divisions == 12)
            return ToneRow (theory::famousRows().front().steps, 12);
        return *ToneRow::random (divisions, static_cast<unsigned> (divisions));
    }
} // namespace

juce::Rectangle<float> ToneRowWidget::Geometry::cellAt (int r, int c) const
{
    return { grid.getX() + static_cast<float> (c) * cell, grid.getY() + static_cast<float> (r) * cell, cell, cell };
}

ToneRowWidget::ToneRowWidget (AppState& s) : Widget (s)
{
    rowLabel.setColour (juce::Label::textColourId, colours::text);
    addAndMakeVisible (rowLabel);

    rowEditor.setTooltip (u8 ("Numéros de pas (0 11 7 8...), ou noms de notes (Do Si Sol Sol#..., C B G G#...). "
                              "En 12-TET, t = 10 et e = 11. Entrée pour valider."));
    rowEditor.onReturnKey = [this] { applyText(); };
    rowEditor.onFocusLost = [this] { applyText(); };
    addAndMakeVisible (rowEditor);

    examples.setTextWhenNothingSelected (u8 ("Séries célèbres"));
    examples.setTooltip (u8 ("Séries de douze sons du répertoire (en 12-TET)"));
    int id = 1;
    for (const auto& named : theory::famousRows())
        examples.addItem (u8 (std::string (named.name).c_str()), id++);
    examples.onChange = [this]
    {
        const int index = examples.getSelectedId() - 1;
        if (index >= 0 && index < static_cast<int> (theory::famousRows().size()))
            setRow (ToneRow (theory::famousRows()[static_cast<std::size_t> (index)].steps, 12));
        examples.setSelectedId (0, juce::dontSendNotification);
    };
    addAndMakeVisible (examples);

    randomButton.setTooltip (u8 ("Une série aléatoire de tous les pas du tempérament"));
    randomButton.onClick = [this] { randomRow (false); };
    addAndMakeVisible (randomButton);

    allIntervalButton.setTooltip (u8 ("Une série dont les intervalles successifs sont tous différents "
                                      "(possible seulement quand N est pair)"));
    allIntervalButton.onClick = [this] { randomRow (true); };
    addAndMakeVisible (allIntervalButton);

    namesToggle.setTooltip (u8 ("Affiche les noms des notes au lieu des numéros de pas, quand la case est assez grande"));
    namesToggle.onClick = [this] { rowEditor.setText (rowText (row), false); repaint(); };
    addAndMakeVisible (namesToggle);

    relativeToggle.setTooltip (u8 ("Indices relatifs (usage européen) : la série écrite est P0. "
                                   "Sinon indices absolus : P n commence sur le pas n (0 = do)."));
    relativeToggle.onClick = [this] { repaint(); };
    addAndMakeVisible (relativeToggle);

    addAndMakeVisible (sound);

    playButton.setTooltip (u8 ("Joue la forme sélectionnée (la série si rien n'est sélectionné)"));
    playButton.onClick = [this] { playRow (selected ? row.form (*selected) : row); };
    addAndMakeVisible (playButton);

    melodyButton.setTooltip (u8 ("Ajoute la forme sélectionnée à la fin de la mélodie de l'onglet Harmonisation, en croches"));
    melodyButton.onClick = [this] { addToMelody(); };
    addAndMakeVisible (melodyButton);

    showButton.setTooltip (u8 ("Allume les notes de la forme sélectionnée sur le piano et la guitare"));
    showButton.onClick = [this] { showOnInstruments(); };
    addAndMakeVisible (showButton);

    setRow (defaultRow (state.getDivisions()));
}

// -- Row ------------------------------------------------------------------------

void ToneRowWidget::setRow (ToneRow newRow, bool updateText)
{
    row = std::move (newRow);
    matrix = theory::rowMatrix (row);
    rowsByDivisions[row.divisions()] = row;
    selected.reset();
    selectedStep.reset();
    hovered.reset();
    error.clear();
    if (updateText)
        rowEditor.setText (rowText (row), false);
    updateButtons();
    repaint();
}

void ToneRowWidget::applyText()
{
    const auto text = rowEditor.getText();
    if (text.trim() == rowText (row).trim())
        return;

    auto parsed = ToneRow::parse (text.toStdString(), state.getDivisions());
    if (! parsed)
    {
        error = u8 ("Série illisible : écrire des numéros de pas (0 à ") + juce::String (state.getDivisions() - 1)
              + u8 (") ou des noms de notes, séparés par des espaces.");
        repaint();
        return;
    }
    if (parsed->size() < 2)
    {
        error = u8 ("Il faut au moins deux notes.");
        repaint();
        return;
    }

    // A matrix needs distinct pitch classes: repeated notes are dropped (and reported).
    const auto repeated = parsed->repeated();
    setRow (parsed->withoutRepeats(), ! repeated.empty());
    if (! repeated.empty())
    {
        juce::StringArray names;
        for (const int s : repeated)
            names.add (stepText (s));
        error = u8 ("Notes répétées retirées : ") + names.joinIntoString (", ");
        repaint();
    }
}

void ToneRowWidget::randomRow (bool allInterval)
{
    const int n = state.getDivisions();
    for (int attempt = 0; attempt < 4; ++attempt)
    {
        if (auto r = ToneRow::random (n, seed++ * 7919u + static_cast<unsigned> (n), allInterval); r && *r != row)
        {
            setRow (std::move (*r));
            return;
        }
    }
}

void ToneRowWidget::updateButtons()
{
    const int n = state.getDivisions();
    allIntervalButton.setEnabled (n % 2 == 0);
    examples.setEnabled (n == 12);
    melodyButton.setEnabled (! row.empty());
    showButton.setEnabled (! row.empty());
    playButton.setEnabled (! row.empty());
}

void ToneRowWidget::appStateChanged (AppState&, int changes)
{
    if ((changes & AppState::tuningChanged) != 0 && state.getDivisions() != row.divisions())
    {
        const int n = state.getDivisions();
        const auto kept = rowsByDivisions.find (n);
        setRow (kept != rowsByDivisions.end() ? kept->second : defaultRow (n));
        return;
    }
    if ((changes & AppState::notationChanged) != 0 && namesToggle.getToggleState())
        rowEditor.setText (rowText (row), false);
    repaint();
}

// -- Text -----------------------------------------------------------------------

juce::String ToneRowWidget::stepText (int step) const
{
    if (namesToggle.getToggleState())
        return noteName (step, row.divisions());
    return juce::String (step);
}

juce::String ToneRowWidget::rowText (const ToneRow& r, const juce::String& separator) const
{
    juce::StringArray parts;
    for (const int s : r.steps())
        parts.add (stepText (s));
    return parts.joinIntoString (separator);
}

juce::String ToneRowWidget::formLabel (RowFormId id) const
{
    return u8 (row.label (id, relativeToggle.getToggleState()).c_str());
}

juce::String ToneRowWidget::formList (const std::vector<RowFormId>& ids) const
{
    juce::StringArray parts;
    for (const auto id : ids)
        parts.add (formLabel (id));
    return parts.joinIntoString (", ");
}

// -- Sound and output -------------------------------------------------------------

std::vector<int> ToneRowWidget::notesOf (const ToneRow& r) const
{
    const auto& tuning = state.getTuning();
    const int n = r.divisions();
    const int low = tuning.noteOf (theory::PitchClass (0, n), 3) + n / 2; // ~ F#3
    const int high = low + 2 * n;                                        // ~ F#5

    std::vector<int> notes;
    for (const int s : r.steps())
    {
        int note = tuning.noteOf (theory::PitchClass (s, n), 4);
        if (! notes.empty())
        {
            // The octave closest to the previous note, inside the range.
            const int previous = notes.back();
            while (note - previous > n / 2) note -= n;
            while (previous - note > n / 2) note += n;
        }
        while (note < low) note += n;
        while (note >= high) note -= n;
        notes.push_back (note);
    }
    return notes;
}

void ToneRowWidget::playRow (const ToneRow& r)
{
    stopAllNotes (*this);
    const auto notes = notesOf (r);
    for (std::size_t i = 0; i < notes.size(); ++i)
        playNotes (*this, state, { notes[i] }, std::nullopt, 0.75f, kNoteSeconds * static_cast<double> (i), kNoteSeconds * 1.1);
}

void ToneRowWidget::addToMelody()
{
    const auto r = selected ? row.form (*selected) : row;
    auto melody = state.getMelody();
    double start = 0.0;
    for (const auto& m : melody)
        start = std::max (start, std::ceil (m.end()));

    for (const int note : notesOf (r))
    {
        melody.push_back ({ note, start, 0.5 });
        start += 0.5;
    }
    state.setMelody (std::move (melody));
}

void ToneRowWidget::showOnInstruments()
{
    state.setManualNotes (notesOf (selected ? row.form (*selected) : row));
}

void ToneRowWidget::selectForm (RowFormId id)
{
    if (selected && *selected == id)
    {
        selected.reset();
        repaint();
        return;
    }
    selected = id;
    selectedStep.reset();
    repaint();
    playRow (row.form (id));
}

// -- Layout ---------------------------------------------------------------------

void ToneRowWidget::resized()
{
    auto area = getLocalBounds().reduced (10);

    auto top = area.removeFromTop (26);
    rowLabel.setBounds (top.removeFromLeft (52));
    allIntervalButton.setBounds (top.removeFromRight (120));
    top.removeFromRight (4);
    randomButton.setBounds (top.removeFromRight (84));
    top.removeFromRight (4);
    examples.setBounds (top.removeFromRight (190));
    top.removeFromRight (8);
    rowEditor.setBounds (top);

    area.removeFromTop (6);
    auto options = area.removeFromTop (24);
    namesToggle.setBounds (options.removeFromLeft (150));
    relativeToggle.setBounds (options.removeFromLeft (150));
    sound.setBounds (options.removeFromRight (110));
    area.removeFromTop (6);

    panelArea = area.removeFromRight (juce::jmin (kPanelWidth, area.getWidth() / 3));
    area.removeFromRight (10);
    matrixArea = area;

    auto panel = panelArea.reduced (10);
    showButton.setBounds (panel.removeFromBottom (26));
    panel.removeFromBottom (4);
    auto buttons = panel.removeFromBottom (26);
    playButton.setBounds (buttons.removeFromLeft (70));
    buttons.removeFromLeft (4);
    melodyButton.setBounds (buttons);
    panel.removeFromBottom (8);
    panelTextArea = panel;
}

ToneRowWidget::Geometry ToneRowWidget::geometry() const
{
    Geometry g;
    g.size = matrix.size();
    if (g.size == 0)
        return g;

    const auto area = matrixArea.toFloat();
    g.cell = std::floor (juce::jmin (area.getWidth(), area.getHeight()) / static_cast<float> (g.size + 2));
    const float side = g.cell * static_cast<float> (g.size);
    g.grid = juce::Rectangle<float> (side, side).withCentre (area.getCentre());
    return g;
}

std::optional<juce::Point<int>> ToneRowWidget::cellUnder (juce::Point<float> p) const
{
    const auto g = geometry();
    if (g.size == 0 || g.cell <= 0.0f)
        return std::nullopt;

    const int c = static_cast<int> (std::floor ((p.x - g.grid.getX()) / g.cell));
    const int r = static_cast<int> (std::floor ((p.y - g.grid.getY()) / g.cell));
    if (r < -1 || r > g.size || c < -1 || c > g.size)
        return std::nullopt;

    const bool onRowLabel = (c == -1 || c == g.size) && r >= 0 && r < g.size;
    const bool onColumnLabel = (r == -1 || r == g.size) && c >= 0 && c < g.size;
    const bool onCell = r >= 0 && r < g.size && c >= 0 && c < g.size;
    if (! (onRowLabel || onColumnLabel || onCell))
        return std::nullopt;
    return juce::Point<int> (c, r);
}

// -- Mouse ----------------------------------------------------------------------

void ToneRowWidget::mouseMove (const juce::MouseEvent& e)
{
    const auto hit = cellUnder (e.position);
    if (hit != hovered)
    {
        hovered = hit;
        repaint (matrixArea);
    }
}

void ToneRowWidget::mouseExit (const juce::MouseEvent&)
{
    if (hovered)
    {
        hovered.reset();
        repaint (matrixArea);
    }
}

void ToneRowWidget::mouseDown (const juce::MouseEvent& e)
{
    const auto hit = cellUnder (e.position);
    if (! hit)
        return;

    const int s = matrix.size();
    const int c = hit->x, r = hit->y;

    if (c == -1)      { selectForm ({ RowForm::prime, matrix.at (r, 0) }); return; }
    if (c == s)       { selectForm ({ RowForm::retrograde, matrix.at (r, 0) }); return; }
    if (r == -1)      { selectForm ({ RowForm::inversion, matrix.at (0, c) }); return; }
    if (r == s)       { selectForm ({ RowForm::retrogradeInversion, matrix.at (0, c) }); return; }

    const int step = matrix.at (r, c);
    selectedStep = selectedStep == step ? std::nullopt : std::optional<int> (step);
    repaint();
    if (selectedStep)
    {
        stopAllNotes (*this);
        playNotes (*this, state, { state.getTuning().noteOf (theory::PitchClass (step, row.divisions()), 4) },
                   std::nullopt, 0.75f, 0.0, 0.8);
    }
}

// -- Painting -------------------------------------------------------------------

void ToneRowWidget::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);

    const auto geo = geometry();
    if (geo.size > 0 && geo.cell >= 4.0f)
        paintMatrix (g, geo);

    paintPanel (g);
}

void ToneRowWidget::paintMatrix (juce::Graphics& g, const Geometry& geo) const
{
    const int s = geo.size;
    const float cell = geo.cell;

    // Which lines are lit: the hovered one(s) and the selected form.
    int hoverRow = -2, hoverCol = -2;
    if (hovered)
    {
        hoverRow = hovered->y;
        hoverCol = hovered->x;
    }
    int selectedRow = -1, selectedCol = -1;
    if (selected)
    {
        const int line = matrix.lineOf (*selected);
        if (selected->form == RowForm::prime || selected->form == RowForm::retrograde)
            selectedRow = line;
        else
            selectedCol = line;
    }

    // Order of the notes along the selected form (1 = first), to number them.
    auto orderInSelection = [&] (int r, int c) -> int
    {
        if (! selected)
            return 0;
        if (r == selectedRow)
            return selected->form == RowForm::prime ? c + 1 : s - c;
        if (c == selectedCol)
            return selected->form == RowForm::inversion ? r + 1 : s - r;
        return 0;
    };

    // Text: names only when they fit.
    const bool names = namesToggle.getToggleState() && cell >= 30.0f;
    const float fontSize = juce::jlimit (7.0f, 16.0f, cell * (names ? 0.34f : 0.45f));

    g.setColour (colours::panel);
    g.fillRect (geo.grid);

    for (int r = 0; r < s; ++r)
    {
        for (int c = 0; c < s; ++c)
        {
            const auto box = geo.cellAt (r, c);
            const int step = matrix.at (r, c);
            const int order = orderInSelection (r, c);

            juce::Colour fill = colours::panel;
            if (r == c)
                fill = colours::dim.withAlpha (0.55f); // the diagonal: always the row's first note
            if (r == hoverRow || c == hoverCol)
                fill = fill.brighter (0.12f);
            if (order > 0)
                fill = colourOf (selected->form).withAlpha (0.55f);
            if (selectedStep && step == *selectedStep)
                fill = colours::secondary.withAlpha (order > 0 ? 0.9f : 0.75f);

            g.setColour (fill);
            g.fillRect (box.reduced (0.5f));

            const bool strong = order > 0 || (selectedStep && step == *selectedStep);
            g.setColour (strong ? juce::Colours::white : colours::text.withAlpha (0.85f));
            g.setFont (juce::FontOptions (fontSize, strong ? juce::Font::bold : juce::Font::plain));
            g.drawFittedText (names ? noteName (step, row.divisions()) : juce::String (step),
                              box.toNearestInt(), juce::Justification::centred, 1, 0.5f);

            if (order > 0 && cell >= 22.0f)
            {
                g.setColour (juce::Colours::white.withAlpha (0.6f));
                g.setFont (juce::FontOptions (juce::jmax (6.5f, cell * 0.22f)));
                g.drawText (juce::String (order), box.reduced (2.0f), juce::Justification::topLeft);
            }
        }
    }

    // Labels: P on the left, R on the right, I on top, RI below.
    const float labelFont = juce::jlimit (7.0f, 14.0f, cell * 0.36f);
    auto drawLabel = [&] (juce::Rectangle<float> box, RowFormId id, bool lit)
    {
        const auto colour = colourOf (id.form);
        g.setColour (lit ? colour : colour.withAlpha (0.12f));
        g.fillRoundedRectangle (box.reduced (1.0f), 3.0f);
        g.setColour (lit ? colours::background : colour);
        g.setFont (juce::FontOptions (labelFont, juce::Font::bold));
        g.drawFittedText (formLabel (id), box.toNearestInt(), juce::Justification::centred, 1, 0.5f);
    };

    for (int k = 0; k < s; ++k)
    {
        const int pIndex = matrix.at (k, 0), iIndex = matrix.at (0, k);
        const bool rowLit = selected && selectedRow == k;
        const bool colLit = selected && selectedCol == k;
        drawLabel (geo.cellAt (k, -1), { RowForm::prime, pIndex },
                   (rowLit && selected->form == RowForm::prime) || hoverRow == k);
        drawLabel (geo.cellAt (k, s), { RowForm::retrograde, pIndex },
                   (rowLit && selected->form == RowForm::retrograde) || hoverRow == k);
        drawLabel (geo.cellAt (-1, k), { RowForm::inversion, iIndex },
                   (colLit && selected->form == RowForm::inversion) || hoverCol == k);
        drawLabel (geo.cellAt (s, k), { RowForm::retrogradeInversion, iIndex },
                   (colLit && selected->form == RowForm::retrogradeInversion) || hoverCol == k);
    }

    // Direction of reading of the selected form.
    if (selected && (selectedRow >= 0 || selectedCol >= 0))
    {
        const bool backwards = selected->form == RowForm::retrograde || selected->form == RowForm::retrogradeInversion;
        juce::Rectangle<float> line = selectedRow >= 0 ? geo.cellAt (selectedRow, 0).withWidth (cell * static_cast<float> (s))
                                                       : geo.cellAt (0, selectedCol).withHeight (cell * static_cast<float> (s));
        g.setColour (colourOf (selected->form));
        g.drawRect (line, 2.0f);

        juce::Point<float> from, to;
        if (selectedRow >= 0)
        {
            from = { line.getX() + cell * 0.2f, line.getBottom() - 3.0f };
            to = { line.getRight() - cell * 0.2f, line.getBottom() - 3.0f };
        }
        else
        {
            from = { line.getRight() - 3.0f, line.getY() + cell * 0.2f };
            to = { line.getRight() - 3.0f, line.getBottom() - cell * 0.2f };
        }
        if (backwards)
            std::swap (from, to);
        if (cell >= 14.0f)
        {
            juce::Path arrow;
            arrow.addArrow ({ from, to }, 1.2f, 6.0f, 6.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillPath (arrow);
        }
    }

    // Name of the hovered note.
    if (hovered && hovered->x >= 0 && hovered->x < s && hovered->y >= 0 && hovered->y < s)
    {
        const int step = matrix.at (hovered->y, hovered->x);
        const auto text = noteName (step, row.divisions()) + "  (" + juce::String (step) + ")";
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (13.0f));
        g.drawText (text, matrixArea.withTop (matrixArea.getBottom() - 16), juce::Justification::bottomLeft);
    }
}

void ToneRowWidget::paintPanel (juce::Graphics& g) const
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (panelArea.toFloat(), 6.0f);

    auto area = panelTextArea;
    const auto legend = area.removeFromBottom (34);
    const int n = row.divisions();

    auto heading = [&] (const juce::String& text)
    {
        area.removeFromTop (4);
        g.setColour (colours::textDim);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (text, area.removeFromTop (16), juce::Justification::left);
    };
    auto paragraph = [&] (const juce::String& text, juce::Colour colour, float size = 13.5f, int maxLines = 4)
    {
        g.setColour (colour);
        g.setFont (juce::FontOptions (size));
        const int lines = juce::jmin (maxLines, 1 + static_cast<int> (juce::GlyphArrangement::getStringWidth (juce::Font (juce::FontOptions (size)), text)
                                                                    / juce::jmax (1.0f, static_cast<float> (area.getWidth()))));
        const int height = static_cast<int> (std::ceil (size * 1.25f)) * lines;
        g.drawFittedText (text, area.removeFromTop (height), juce::Justification::topLeft, lines, 0.9f);
        area.removeFromTop (2);
    };

    // Selected form (or the row).
    juce::String title = u8 ("Série");
    if (n == 12)
        for (const auto& named : theory::famousRows())
            if (ToneRow (named.steps, 12) == row)
                title << " : " << u8 (std::string (named.name).c_str());
    heading (selected ? u8 ("Forme ") + formLabel (*selected) : title);
    const auto shown = selected ? row.form (*selected) : row;
    paragraph (rowText (shown, "  "), selected ? colourOf (selected->form) : colours::text, 15.0f, 3);
    if (! selected)
        paragraph (u8 ("Cliquer une étiquette P, R, I ou RI pour choisir une forme."), colours::textDim, 12.0f, 2);

    // Row analysis.
    heading (u8 ("Analyse (") + juce::String (n) + "-TET)");
    if (row.isComplete())
        paragraph (u8 ("Série complète : les ") + juce::String (n) + u8 (" sons, chacun une fois."), colours::text);
    else
        paragraph (juce::String (row.size()) + " sons sur " + juce::String (n) + u8 (" (série partielle). Absents : ")
                       + rowText (ToneRow (row.missing(), n), " "),
                   colours::secondary);

    juce::StringArray ivs;
    for (const int iv : row.intervals())
        ivs.add (juce::String (iv));
    paragraph (u8 ("Intervalles : ") + ivs.joinIntoString (" "), colours::text);

    if (row.isAllInterval())
        paragraph (u8 ("Série tous-intervalles : chaque intervalle apparaît une fois."), colours::accent);

    auto symmetries = row.symmetries();
    symmetries.erase (std::remove (symmetries.begin(), symmetries.end(), RowFormId { RowForm::prime, row.empty() ? 0 : row[0] }),
                      symmetries.end());
    if (! symmetries.empty())
        paragraph (u8 ("Symétrique : la série est aussi ") + formList (symmetries)
                       + u8 (", la matrice n'a que ") + juce::String (4 * n / (static_cast<int> (symmetries.size()) + 1))
                       + u8 (" formes distinctes."),
                   colours::accent);

    if (n % 2 == 0 && row.isComplete())
    {
        const auto comb = row.combinatorialForms();
        if (comb.empty())
            paragraph (u8 ("Pas de combinatorialité hexacordale."), colours::textDim);
        else
            paragraph (u8 ("Combinatoire (hexacordes complémentaires) avec ") + formList (comb), colours::text);
    }

    if (error.isNotEmpty())
    {
        area.removeFromTop (6);
        paragraph (error, juce::Colour (0xffef5350), 13.0f, 4);
    }

    // Legend at the bottom of the text area.
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (colours::textDim);
    g.drawFittedText (u8 ("P n : commence sur n, R n : rétrograde de P n, I n : renversement, RI n : rétrograde de I n."),
                      legend, juce::Justification::bottomLeft, 3, 0.9f);
}

} // namespace mbox
