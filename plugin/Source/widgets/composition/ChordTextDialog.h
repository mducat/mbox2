#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/ChordSymbol.h>

#include <functional>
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

    Shown in its own window by CompositionWidget (see launch()).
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

    /** Opens the dialog in its own window, centred on `parent`. */
    static juce::Component::SafePointer<juce::DialogWindow> launch (juce::Component& parent, std::unique_ptr<ChordTextDialog> dialog);

private:
    void updatePreview();
    void insert();
    void close();
    ChordTextPlacement placement() const;

    AppState& state;
    theory::ParsedProgression parsed;

    juce::Label help, preview;
    juce::TextEditor editor;
    juce::ComboBox placementBox;
    juce::TextButton insertButton { juce::String::fromUTF8 ("Insérer") }, cancelButton { "Annuler" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordTextDialog)
};

} // namespace mbox::composition
