#pragma once

#include "SoundSupport.h"
#include "Widget.h"

#include <mbox/theory/JustIntonation.h>

#include <optional>
#include <vector>

namespace mbox
{

/**
    "Tempéraments": how far each N-TET is from just intonation, and the
    lattice of just ratios. Two views, chosen at the top left, both on the
    prime limit chosen next to them (3, 5, 7, 11 or 13-limit):

    Comparer
      - table: the limit's just intervals (5/4, 7/4, 11/8...) in rows, the
        current tuning and the usual N-TET in columns, each cell the error in
        cents (coloured from green to red). Click a cell to hear the just
        interval, then the tempered one; click a column header to see it in
        the panel;
      - panel: step size, mean / max errors, best and worst interval,
        consistency (odd limit up to which the best approximations add up) and
        the commas the tuning tempers out, with what vanishes (81/80: four
        fifths make a major third, meantone...). "Utiliser" switches the
        editor to that tuning;
      - chart: mean error of every N-TET from 5 to 72, in percent of a step;
        the notable ones (12, 19, 22, 31, 41, 53, 72...) stand out. Click a bar
        to add that tuning to the table, double-click to use it.

    Treillis juste
      - the 5-limit plane of just pitches around the key's tonic (fifths
        across, major thirds up), 7, 11 and 13 as side steps; each node
        spelled from the tonic with comma marks (E⁻ = 5/4) and its ratio;
      - the analysed chord (selected chord, sounding notes, or the whole
        progression) placed on it in its simplest just reading: a compact
        shape, its ratios (4:5:6:7, or 1/6 : 1/5 : 1/4 for a utonal chord) and
        the gap between each tempered note and its just pitch;
      - with "Progression", each chord follows the previous one keeping common
        tones, so the drift shows: I vi ii V I comes back a syntonic comma
        lower. "Écouter juste" plays it with the drift.
      Click a node to add / remove that note (sounding notes).
*/
class TemperamentWidget final : public Widget
{
public:
    explicit TemperamentWidget (AppState&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    enum Source
    {
        sourceSelectedChord = 1,
        sourceActive = 2,
        sourceProgression = 3,
        sourceKey = 4
    };

    void appStateChanged (AppState&, int changes) override;
    int primeLimit() const;
    bool latticeMode() const { return latticeButton.getToggleState(); }
    void setMode (bool lattice);

    // -- Comparer ------------------------------------------------------------
    void rebuildComparison();
    void paintTable (juce::Graphics&);
    void paintDetails (juce::Graphics&);
    void paintChart (juce::Graphics&);
    int rowHeight() const;
    int visibleRows() const;
    juce::Rectangle<int> cellBounds (int row, int column) const; // row -1 = header
    int columnAt (int x) const;
    int rowAt (int y) const;
    int chartDivisionAt (juce::Point<int>) const;
    void playInterval (const theory::ji::Approximation&, const theory::Tuning&);

    std::vector<theory::Tuning> columns;
    std::vector<theory::ji::TemperamentReport> reports;
    std::vector<double> chartErrors; // mean relative error of N-TET, N = kChartMin..kChartMax
    std::vector<int> notable;
    int extraDivisions = 0;   // added from the chart (0 = none)
    int selectedColumn = 0;
    int selectedRow = -1;
    int hoverRow = -1, hoverColumn = -1, hoverDivisions = 0;
    int scrollRow = 0;

    juce::Rectangle<int> tableArea, detailArea, chartArea;

    // -- Treillis ------------------------------------------------------------
    struct PlacedChord
    {
        theory::ji::JustChord chord;
        theory::ji::LatticePoint root; // from the tonic
        std::string label;
        double driftCents = 0.0;
        int progressionIndex = -1;
        std::vector<theory::ji::LatticePoint> points() const;
    };

    struct Node
    {
        theory::ji::LatticePoint point;
        juce::Point<float> centre;
        bool ghost = false; // 7 / 11 / 13 neighbour, shown faintly
    };

    void rebuildLattice();
    void layoutLattice();
    void paintLattice (juce::Graphics&);
    void paintChordPanel (juce::Graphics&);
    void paintDriftStrip (juce::Graphics&);
    juce::Point<float> project (const theory::ji::LatticePoint&) const;
    int tonicFifths() const;
    int tonicNote() const;
    int nearestNote (const theory::ji::LatticePoint&) const; // around the tonic, octave 4
    juce::String spelled (const theory::ji::LatticePoint&) const;
    const PlacedChord* focusChord() const;
    const Node* nodeAt (juce::Point<float>) const;
    void playJust (bool justIntonation);

    std::vector<PlacedChord> placed;
    int focusIndex = -1;  // index in `placed`
    std::vector<Node> nodes;
    juce::Point<float> latticeOrigin;
    float unit = 60.0f;
    std::optional<theory::ji::LatticePoint> hoverPoint;
    juce::String driftSummary;
    std::vector<juce::Rectangle<int>> driftBoxes;

    juce::Rectangle<int> latticeArea, chordPanelArea, driftArea;

    // -- Shared --------------------------------------------------------------
    juce::TextButton compareButton { juce::String::fromUTF8 ("Comparer") },
                     latticeButton { juce::String::fromUTF8 ("Treillis juste") },
                     justButton { juce::String::fromUTF8 ("Écouter juste") },
                     temperedButton { juce::String::fromUTF8 ("Écouter tempéré") },
                     bothButton { juce::String::fromUTF8 ("Juste puis tempéré") },
                     useButton { juce::String::fromUTF8 ("Utiliser") };
    juce::ComboBox limitBox, sourceBox;
    SoundSelector soundBox;
    juce::String statusText;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TemperamentWidget)
};

} // namespace mbox
