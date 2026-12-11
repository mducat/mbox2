#pragma once

#include "SoundSupport.h"
#include "Widget.h"

#include <mbox/theory/ToneRow.h>

#include <map>
#include <optional>

namespace mbox
{

/**
    Serial ("dodecaphonic") matrix of the current tuning.

    The row is typed as step numbers or note names (or drawn at random,
    all-interval or not, or picked among famous 12-tone rows). The matrix
    shows its 4 * N forms: P on the left of each row, R on its right, I on
    top of each column, RI below. The row may be shorter than N notes (the
    matrix is then size x size).

    - Click a P / R / I / RI label: selects that form (highlighted, listed in
      the side panel) and plays it. "Ajouter à la mélodie" appends it to the
      melody of the harmonisation tab; "Afficher sur les instruments" lights
      its notes on the piano / guitar.
    - Click a cell: highlights every occurrence of that pitch class and plays it.
    - The side panel analyses the row: completeness, successive intervals,
      all-interval, symmetries (the forms equal to the row) and hexachordal
      combinatoriality.
*/
class ToneRowWidget final : public Widget
{
public:
    explicit ToneRowWidget (AppState&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void appStateChanged (AppState&, int changes) override;

    struct Geometry
    {
        juce::Rectangle<float> grid; // the size x size cells, without the labels
        float cell = 0.0f;
        int size = 0;
        juce::Rectangle<float> cellAt (int r, int c) const; // r, c in -1..size (labels at -1 and size)
    };

    /** Matrix cell (or label) under a point: (row, column), each -1..size; nullopt outside. */
    std::optional<juce::Point<int>> cellUnder (juce::Point<float>) const;
    Geometry geometry() const;

    void setRow (theory::ToneRow, bool updateText = true);
    void applyText();
    void randomRow (bool allInterval);
    void selectForm (theory::RowFormId);
    void updateButtons();

    juce::String stepText (int step) const;
    juce::String rowText (const theory::ToneRow&, const juce::String& separator = " ") const;
    juce::String formLabel (theory::RowFormId) const;
    juce::String formList (const std::vector<theory::RowFormId>&) const;

    std::vector<int> notesOf (const theory::ToneRow&) const; // note numbers, close to each other around middle C
    void playRow (const theory::ToneRow&);
    void addToMelody();
    void showOnInstruments();

    void paintMatrix (juce::Graphics&, const Geometry&) const;
    void paintPanel (juce::Graphics&) const;

    theory::ToneRow row;
    theory::RowMatrix matrix;
    std::map<int, theory::ToneRow> rowsByDivisions; // the row kept for each tuning size
    std::optional<theory::RowFormId> selected;
    std::optional<int> selectedStep;
    std::optional<juce::Point<int>> hovered;
    juce::String error;
    unsigned seed = 1;

    juce::Rectangle<int> matrixArea, panelArea, panelTextArea;

    juce::Label rowLabel { {}, juce::String::fromUTF8 ("Série :") };
    juce::TextEditor rowEditor;
    juce::ComboBox examples;
    juce::TextButton randomButton { juce::String::fromUTF8 ("Aléatoire") };
    juce::TextButton allIntervalButton { juce::String::fromUTF8 ("Tous-intervalles") };
    juce::ToggleButton namesToggle { juce::String::fromUTF8 ("Noms des notes") };
    juce::ToggleButton relativeToggle { juce::String::fromUTF8 ("P0 = la série") };
    SoundSelector sound;

    juce::TextButton playButton { juce::String::fromUTF8 ("Jouer") };
    juce::TextButton melodyButton { juce::String::fromUTF8 ("Ajouter à la mélodie") };
    juce::TextButton showButton { juce::String::fromUTF8 ("Afficher sur les instruments") };

    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToneRowWidget)
};

} // namespace mbox
