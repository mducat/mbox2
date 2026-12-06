#pragma once

#include "NeoRiemannianSupport.h"
#include "Widget.h"

#include <optional>
#include <vector>

namespace mbox
{

/**
    Tonnetz of the current tuning, with the neo-Riemannian transformations.

    Pitch classes sit on a triangular lattice: perfect fifths to the right,
    major thirds up and to the right (so minor thirds down and to the right).
    Each triangle is a triad, major pointing up and minor pointing down, and
    the P, L, R transformations flip a triangle over one of its three edges.
    The lattice is drawn from the division's own fifth and major third, so it
    also works in 19-, 31-TET... (the plane then repeats with another period).

    - The current triad (the sounding notes, else the selected progression
      chord) is lit, its P, L, R neighbours are marked with their letter.
    - Buttons P, L, R, N, S, H apply a transformation: only the voice that
      moves changes, so the voicing stays put. With "Enchaîner dans la
      progression" the result is inserted after the selected chord instead.
    - The progression is drawn as a path across the lattice, each step labelled
      with its shortest P/L/R word; the side panel lists the same analysis.

    Mouse: click a triangle = play that triad (click again to stop),
    shift-click = insert it in the progression.
*/
class TonnetzWidget final : public Widget
{
public:
    explicit TonnetzWidget (AppState&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void appStateChanged (AppState&, int changes) override;

    struct Cell
    {
        theory::neo::Triad triad;
        theory::neo::TonnetzCoord root;
        std::array<juce::Point<float>, 3> corners;
        juce::Point<float> centre() const { return (corners[0] + corners[1] + corners[2]) / 3.0f; }
    };

    /** Lattice node (i, j) on screen. */
    juce::Point<float> nodePosition (theory::neo::TonnetzCoord) const;

    /** Every triangle overlapping the lattice area. */
    std::vector<Cell> visibleCells() const;

    void applyWord (const juce::String& word);
    void addCurrentToProgression();
    void insertInProgression (const theory::neo::Triad&, std::vector<int> notes);
    void play (const std::vector<int>& notes);

    juce::Rectangle<int> latticeArea, panelArea, helpArea;
    float cellSize = 64.0f;

    std::array<juce::TextButton, 6> opButtons;
    juce::TextButton addButton { juce::String::fromUTF8 ("Ajouter à la progression") };
    juce::ToggleButton chainToggle { juce::String::fromUTF8 ("Enchaîner dans la progression") };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonnetzWidget)
};

} // namespace mbox
