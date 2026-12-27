#include "ChordTextDialog.h"

#include "../Widget.h"

#include <mbox/analysis/Transcription.h>

#include <cmath>

namespace mbox::composition
{

namespace
{
    std::optional<theory::Mode> modeOf (const theory::Scale& key)
    {
        const auto* type = &key.type();
        if (type == &theory::scales::major)
            return theory::Mode::Major;
        if (type == &theory::scales::naturalMinor || type == &theory::scales::harmonicMinor || type == &theory::scales::melodicMinor)
            return theory::Mode::Minor;
        return std::nullopt;
    }

    juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

    /** "2 temps", "1,5 temps", "2 mesures". */
    juce::String durationText (int ticks, const theory::TimeSignature& meter)
    {
        const int bar = meter.barTicks();
        if (ticks <= 0 || ticks == bar)
            return {};
        if (bar > 0 && ticks % bar == 0)
            return loc ("{0} mesures", juce::String (ticks / bar));
        const double beats = static_cast<double> (ticks) / meter.beatTicks();
        auto text = std::abs (beats - std::round (beats)) < 1e-9 ? juce::String (juce::roundToInt (beats))
                                                                  : juce::String (beats, 2).trimCharactersAtEnd ("0").replaceCharacter ('.', i18n::decimalSeparator());
        return loc ("{0} temps", text);
    }
} // namespace

void fillPlacementBox (juce::ComboBox& box, const AppState& state, ChordTextPlacement initial)
{
    box.addItem (loc ("À la fin de la progression"), 1);
    box.addItem (loc ("Après l'accord sélectionné"), 2);
    box.addItem (loc ("À la place de la progression"), 3);
    box.setItemEnabled (2, state.getSelectedChord() != nullptr);
    auto id = initial == ChordTextPlacement::replace ? 3 : initial == ChordTextPlacement::afterSelected ? 2 : 1;
    if ((id == 2 && state.getSelectedChord() == nullptr) || state.getProgression().empty())
        id = 1;
    box.setSelectedId (id, juce::dontSendNotification);
}

ChordTextPlacement placementOf (const juce::ComboBox& box)
{
    switch (box.getSelectedId())
    {
        case 2:  return ChordTextPlacement::afterSelected;
        case 3:  return ChordTextPlacement::replace;
        default: return ChordTextPlacement::append;
    }
}

std::string degreeInKey (const AppState& state, const theory::Chord& chord, std::optional<theory::PitchClass> slash)
{
    const auto mode = modeOf (state.getKey());
    return mode ? analysis::romanNumeral (chord, slash, state.getKey().tonic(), *mode) : std::string();
}

std::string numeralWithSeventh (std::string numeral, const theory::Chord& before, const theory::Chord& after)
{
    if (before == after || numeral.empty())
        return numeral;
    const auto end = std::min (numeral.find ('/'), numeral.size());
    if (numeral.find_first_not_of ("bB#IViv") < end)
        return numeral;
    return numeral.insert (end, &after.quality() == &theory::chords::major7 ? "M7" : "7");
}

std::string degreeAfterChange (const AppState& state, const ProgressionChord& before, const ProgressionChord& after)
{
    if (before.chord == after.chord || before.degree.empty() || after.notes.empty())
        return before.degree;

    using namespace theory;
    const auto* from = &before.chord.quality();
    const auto* to = &after.chord.quality();
    const bool gainsSeventh = (from == &chords::major && (to == &chords::dominant7 || to == &chords::major7)) || (from == &chords::minor && to == &chords::minor7);
    if (gainsSeventh)
        if (auto numeral = numeralWithSeventh (before.degree, before.chord, after.chord); numeral != before.degree)
            return numeral;

    const auto bass = PitchClass::fromNote (after.notes.front(), after.chord.divisions());
    return degreeInKey (state, after.chord, bass == after.chord.root() ? std::nullopt : std::optional (bass));
}

std::vector<ProgressionChord> voiceTypedChords (const AppState& state, const theory::ParsedProgression& parsed, std::vector<int> previous)
{
    const auto& tuning = state.getTuning();
    const int n = tuning.divisions();

    const int upperLow = tuning.noteOf (theory::PitchClass (0, n), 4);                        // C4
    const int centre = tuning.noteOf (theory::PitchClass (theory::edo::fromSemitones (7, n), n), 4); // G4

    std::vector<ProgressionChord> chords;
    for (const auto& entry : parsed.chords)
    {
        const auto& symbol = entry.symbol;
        const auto chord = symbol.chordIn (n);
        const auto bass = symbol.bassIn (n);
        const auto voicings = theory::chordSymbolVoicings (symbol, n, tuning.noteOf (bass, 3), upperLow);

        std::vector<int> notes;
        if (! voicings.empty())
        {
            int best = 0;
            if (! previous.empty())
                best = juce::jmax (0, theory::closestVoicingIndex (voicings, previous));
            else
            {
                // First chord: the upper voices around G4.
                double bestDistance = 1e9;
                for (std::size_t k = 0; k < voicings.size(); ++k)
                {
                    double sum = 0.0;
                    for (std::size_t v = 1; v < voicings[k].size(); ++v)
                        sum += voicings[k][v];
                    const double distance = std::abs (sum / juce::jmax<double> (1.0, static_cast<double> (voicings[k].size() - 1)) - centre);
                    if (distance < bestDistance)
                    {
                        bestDistance = distance;
                        best = static_cast<int> (k);
                    }
                }
            }
            notes = voicings[static_cast<std::size_t> (best)];
        }
        previous = notes;

        const std::optional<theory::PitchClass> slash = symbol.bass ? std::optional (bass) : std::nullopt;
        chords.push_back ({ chord, std::move (notes), degreeInKey (state, chord, slash), symbol.text, entry.ticks });
    }
    return chords;
}

namespace
{
    /** Where the first chord goes. */
    int indexFor (const AppState& state, ChordTextPlacement placement)
    {
        if (placement == ChordTextPlacement::replace)
            return 0;
        if (placement == ChordTextPlacement::afterSelected && state.getSelectedChord() != nullptr)
            return state.getSelectedChordIndex() + 1;
        return static_cast<int> (state.getProgression().size());
    }
} // namespace

int insertChords (AppState& state, std::vector<ProgressionChord> chords, ChordTextPlacement placement)
{
    if (chords.empty())
        return 0;

    const int index = indexFor (state, placement);
    const int count = static_cast<int> (chords.size());
    if (placement == ChordTextPlacement::replace)
    {
        state.clearProgression();
        state.appendChords (std::move (chords));
    }
    else if (index >= static_cast<int> (state.getProgression().size()))
        state.appendChords (std::move (chords));
    else
        for (int k = 0; k < count; ++k)
            state.insertChord (index + k, std::move (chords[static_cast<std::size_t> (k)]));

    state.setSelectedChordIndex (index + count - 1);
    return count;
}

int insertTypedChords (AppState& state, const theory::ParsedProgression& parsed, ChordTextPlacement placement)
{
    std::vector<int> previous;
    if (const int index = indexFor (state, placement); index > 0)
        previous = state.getProgression()[static_cast<std::size_t> (index - 1)].notes;
    return insertChords (state, voiceTypedChords (state, parsed, std::move (previous)), placement);
}

// ---------------------------------------------------------------------------
ChordTextDialog::ChordTextDialog (AppState& s, juce::String initialText, ChordTextPlacement initialPlacement)
    : state (s)
{
    help.setText (loc ("Accords séparés par des espaces, un par mesure : Ebm7 Em7 GbM7 Bb7sus4.\nBarres de mesure pour en mettre plusieurs : | Dm7 G7 "
                       "| Cmaj7 |   « / » prolonge l'accord, « % » répète la mesure.\nQualités : m, dim (°), aug (+), ø, maj7 (M7, Δ), sus2, sus4, 6, "
                       "6/9, 7, 9, 11, 13, add9, b9, #11, alt, no3… Basse : C/E. Noms anglais ou Do Ré Mi."),
                  juce::dontSendNotification);
    help.setFont (juce::FontOptions (12.5f));
    help.setColour (juce::Label::textColourId, colours::textDim);
    help.setJustificationType (juce::Justification::topLeft);
    help.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (help);

    editor.setMultiLine (true, true);
    editor.setReturnKeyStartsNewLine (false);
    editor.setFont (juce::FontOptions (17.0f));
    editor.setColour (juce::TextEditor::backgroundColourId, colours::background);
    editor.setColour (juce::TextEditor::textColourId, colours::text);
    editor.setColour (juce::TextEditor::outlineColourId, colours::dim);
    editor.setColour (juce::TextEditor::focusedOutlineColourId, colours::accent);
    editor.setTextToShowWhenEmpty (loc ("Ebm7 Em7 GbM7 Bb7sus4"), colours::textDim.withAlpha (0.6f));
    editor.setText (initialText, false);
    editor.onTextChange = [this] { updatePreview(); };
    editor.onReturnKey = [this] { insert(); };
    editor.onEscapeKey = [this] { close(); };
    addAndMakeVisible (editor);

    preview.setFont (juce::FontOptions (13.0f));
    preview.setJustificationType (juce::Justification::topLeft);
    preview.setMinimumHorizontalScale (1.0f);
    addAndMakeVisible (preview);

    fillPlacementBox (placementBox, state, initialPlacement);
    addAndMakeVisible (placementBox);

    insertButton.setColour (juce::TextButton::buttonColourId, colours::accent.withAlpha (0.35f));
    insertButton.setTooltip (loc ("Écrit les accords dans la composition (Entrée)"));
    insertButton.onClick = [this] { insert(); };
    addAndMakeVisible (insertButton);
    cancelButton.onClick = [this] { close(); };
    addAndMakeVisible (cancelButton);

    setSize (620, 300);
    updatePreview();
}

void ChordTextDialog::updatePreview()
{
    const auto& meter = state.getTimeSignature();
    parsed = theory::parseChordProgression (editor.getText().toStdString(), meter);

    juce::String text;
    if (parsed.chords.empty())
        text = parsed.errors.empty() ? loc ("Tapez une progression.") : juce::String();
    else
    {
        int ticks = 0;
        juce::StringArray names;
        for (const auto& c : parsed.chords)
        {
            auto name = juce::String::fromUTF8 (c.symbol.text.c_str());
            if (const auto d = durationText (c.ticks, meter); d.isNotEmpty())
                name << " (" << d << ")";
            names.add (name);
            ticks += c.ticks > 0 ? c.ticks : meter.barTicks();
        }
        const double bars = static_cast<double> (ticks) / juce::jmax (1, meter.barTicks());
        text << loc ("{0}{1}, {2}{3} en {4} : {5}", juce::String (static_cast<int> (parsed.chords.size())), i18n::isPlural (parsed.chords.size()) ? loc (" accords", parsed.chords.size()) : loc (" accord"), std::abs (bars - std::round (bars)) < 1e-9 ? juce::String (juce::roundToInt (bars)) : juce::String (bars, 1).replaceCharacter ('.', i18n::decimalSeparator()), bars > 1.0 ? loc (" mesures", juce::String (bars, std::abs (bars - std::round (bars)) < 1e-9 ? 0 : 1)) : loc (" mesure"), juce::String (meter.text()), names.joinIntoString (utf8 (" \xc2\xb7 ")));
    }
    if (! parsed.errors.empty())
    {
        juce::StringArray bad;
        for (const auto& e : parsed.errors)
            bad.add (juce::String::fromUTF8 (e.token.c_str()) + " (" + juce::String::fromUTF8 (e.reason.c_str()) + ")");
        if (text.isNotEmpty())
            text << "\n";
        text << loc ("Ignoré : {0}", bad.joinIntoString (", "));
    }
    preview.setText (text, juce::dontSendNotification);
    preview.setColour (juce::Label::textColourId, parsed.errors.empty() ? colours::text : colours::secondary);
    insertButton.setEnabled (! parsed.chords.empty());
}

void ChordTextDialog::insert()
{
    if (parsed.chords.empty())
        return;
    if (beforeInsert)
        beforeInsert();

    const auto where = placementOf (placementBox);
    const int count = insertTypedChords (state, parsed, where);
    juce::String summary;
    summary << count << (i18n::isPlural (count) ? loc (" accords insérés", count) : loc (" accord inséré"));
    if (! parsed.errors.empty())
        summary << loc (i18n::isPlural (parsed.errors.size()) ? " ({0} ignorés)" : " ({0} ignoré)", parsed.errors.size());
    if (onInserted)
        onInserted (editor.getText(), where, summary);
    close();
}

void ChordTextDialog::close()
{
    if (auto* window = findParentComponentOfClass<juce::DialogWindow>())
        window->exitModalState (0);
}

void ChordTextDialog::paint (juce::Graphics& g)
{
    g.fillAll (colours::panel);
}

void ChordTextDialog::resized()
{
    auto area = getLocalBounds().reduced (12);
    help.setBounds (area.removeFromTop (64));
    area.removeFromTop (6);
    auto buttons = area.removeFromBottom (28);
    cancelButton.setBounds (buttons.removeFromRight (90));
    buttons.removeFromRight (8);
    insertButton.setBounds (buttons.removeFromRight (110));
    buttons.removeFromRight (12);
    placementBox.setBounds (buttons.removeFromLeft (240).reduced (0, 1));
    area.removeFromBottom (8);
    preview.setBounds (area.removeFromBottom (54));
    area.removeFromBottom (6);
    editor.setBounds (area);
}

void ChordTextDialog::focusEditor()
{
    editor.grabKeyboardFocus();
    editor.moveCaretToEnd();
}

} // namespace mbox::composition
