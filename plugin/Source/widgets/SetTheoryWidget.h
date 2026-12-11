#pragma once

#include "Widget.h"

#include <mbox/theory/SetTheory.h>

#include <utility>
#include <vector>

namespace mbox
{

/**
    Pitch-class set analysis ("Théorie des ensembles"), in any N-TET.

    The analysed set is, by choice:
      - the sounding notes (MIDI + notes clicked on the circle);
      - the selected chord of the progression;
      - the key's scale.

    Left: the chromatic circle of the tuning, the set drawn as a polygon, its
    axes of inversional symmetry dashed. Click a step to add / remove it (this
    switches to the sounding notes).

    Right: Forte number (12-TET) or catalogue number (other tunings) and usual
    name, normal form, prime form (Rahn, and Forte when it differs), interval
    vector, invariance, complement, Z partners, subset classes and the
    magnitudes of the Fourier coefficients. Buttons replace the sounding notes
    by the prime form, the complement or a Z partner, or play the set.

    Bottom: the progression, each chord with its set class and the operation
    (Tn / TnI) leading to the next one. Click a chord to analyse it.
*/
class SetTheoryWidget final : public Widget
{
public:
    explicit SetTheoryWidget (AppState&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    enum Source
    {
        sourceActive = 1,
        sourceSelectedChord = 2,
        sourceKey = 3
    };

    void appStateChanged (AppState&, int changes) override;
    void refresh();

    /** The set to analyse, from the chosen source. */
    theory::PitchClassSet currentSet() const;

    /** Replaces the sounding notes by these steps (around middle C) and analyses them. */
    void showSet (const theory::PitchClassSet& set);

    juce::Point<float> stepPosition (int step) const;
    float nodeRadius() const;

    void paintCircle (juce::Graphics&);
    void paintPanel (juce::Graphics&);
    void paintProgression (juce::Graphics&);

    juce::String noteList (const std::vector<int>& steps) const;
    juce::String className (const theory::PitchClassSet& set) const;

    // Cached analysis of the current set.
    theory::PitchClassSet set;
    theory::sets::SetDescription description;
    std::vector<theory::PitchClassSet> zPartners;
    bool zComplete = true;
    std::vector<std::pair<int, std::vector<theory::sets::SubsetClass>>> subsetGroups; // (size, classes)
    std::vector<double> fourier;

    juce::Rectangle<int> circleArea, panelArea, progressionArea;
    std::vector<juce::Rectangle<int>> chordBoxes;

    juce::ComboBox sourceBox;
    juce::TextButton primeButton { juce::String::fromUTF8 ("Forme première") },
                     complementButton { juce::String::fromUTF8 ("Complément") },
                     zButton { juce::String::fromUTF8 ("Partenaire Z") },
                     invertButton { juce::String::fromUTF8 ("Renverser (I)") },
                     playButton { juce::String::fromUTF8 ("Jouer") },
                     clearButton { juce::String::fromUTF8 ("Effacer") };
    juce::TextEditor forteEditor;
    int zCycle = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SetTheoryWidget)
};

} // namespace mbox
