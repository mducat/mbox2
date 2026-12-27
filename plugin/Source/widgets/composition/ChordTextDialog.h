#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/ChordSymbol.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace mbox::composition
{

/** Where typed chords go in the progression. */
enum class ChordTextPlacement
{
    append,        // at the end
    afterSelected, // after the selected chord
    replace        // in place of the whole progression
};

/** Fills a box with the three places, and selects one that is possible in the current progression. */
void fillPlacementBox (juce::ComboBox&, const AppState&, ChordTextPlacement initial);
ChordTextPlacement placementOf (const juce::ComboBox&);

/** Roman numeral of a chord in the key of the piece (`slash`: its bass when it is not the root); empty when it has none. */
std::string degreeInKey (const AppState&, const theory::Chord&, std::optional<theory::PitchClass> slash);

/** The numeral once the chord has its seventh: "V" -> "V7", "I" -> "IM7"; figures already there stay. */
std::string numeralWithSeventh (std::string numeral, const theory::Chord& before, const theory::Chord& after);

/** The numeral of a chord whose quality has been changed on the same root: an applied chord (V/ii) stays one when it receives a seventh. */
std::string degreeAfterChange (const AppState&, const ProgressionChord& before, const ProgressionChord& after);

/** Writes chords into the progression and selects the last one. Returns their number. */
int insertChords (AppState&, std::vector<ProgressionChord>, ChordTextPlacement);

/**
    The chords read from text (theory::parseChordProgression) as chords of the
    progression, voiced as insertTypedChords() does. `previous`: the voicing
    before them (empty: the first chord sits around G4).
*/
std::vector<ProgressionChord> voiceTypedChords (const AppState& state, const theory::ParsedProgression& parsed, std::vector<int> previous);

/**
    Writes the chords read from text (theory::parseChordProgression) into the
    progression: each chord voiced over its bass (slash bass or root, octave 3)
    with close upper voices moving the least from the chord before, in the
    current tuning (12-TET spelling realised with the closest steps), with its
    Roman numeral in the key and the symbol as typed. Returns the number of
    chords written; the last one is selected.
*/
int insertTypedChords (AppState& state, const theory::ParsedProgression& parsed, ChordTextPlacement placement);

/**
    "Saisir des accords…": a text box where a progression is typed as chord
    symbols ("Ebm7 Em7 GbM7 Bb7sus4"), with bar lines for several chords per
    bar, a live reading of what is understood (and of what is not), the place
    where the chords go, and "Insérer".

    Shown by CompositionWidget as a tab of the "Saisir…" window (ChordEntryTabs).
*/
class ChordTextDialog final : public juce::Component
{
public:
    ChordTextDialog (AppState&, juce::String initialText, ChordTextPlacement initialPlacement);

    /** Called after an insertion, with the text typed (to offer it again) and a summary for the status line. */
    std::function<void (const juce::String& text, ChordTextPlacement placement, const juce::String& summary)> onInserted;

    /** Called before inserting (e.g. to stop the playback). */
    std::function<void()> beforeInsert;

    void resized() override;
    void paint (juce::Graphics&) override;

    void focusEditor();

private:
    void updatePreview();
    void insert();
    void close();

    AppState& state;
    theory::ParsedProgression parsed;

    juce::Label help, preview;
    juce::TextEditor editor;
    juce::ComboBox placementBox;
    juce::TextButton insertButton { loc ("Insérer") }, cancelButton { loc ("Annuler") };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordTextDialog)
};

} // namespace mbox::composition
