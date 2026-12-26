#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/Form.h>

#include <functional>
#include <memory>
#include <vector>

namespace mbox::composition
{

/** Colour of a section mark, by its label (A blue, B green, pont yellow...), shared by the panel and the score. */
juce::Colour sectionColour (const std::string& label);

/**
    Panel of the form of the piece (composition tab, "Forme"): the sections
    of the progression and their analysis (theory::analyseForm).

    The controls act on the section of the selected chord:
      - "Nouvelle section" starts a section on the selected chord, labelled
        from the box (A, B, A', pont, couplet, refrain...); the box renames
        the current section;
      - "Joué" plays it 1 to 4 times (repeat signs on the score, and the
        playback repeats it);
      - "Dupliquer" copies its chords (and the notes written over them) to
        the end of the piece as a new section with the same label: the way
        to build an AABA from an A;
      - "Retirer" removes the boundary (the chords stay);
      - "Phrases" sets the expected phrase length, 4 or 8 bars.

    Under them, the form as a whole ("forme AABA (chanson), 32 mesures"),
    then one entry per section: its bars, keys, phrases with their cadences
    (periods: antecedent / consequent), how it ends and what it repeats.
    Clicking an entry selects the first chord of the section.
*/
class FormPanel final : public juce::Component
{
public:
    explicit FormPanel (AppState&);
    ~FormPanel() override;

    /** Analysis to show (computed by the composition widget with the functional analysis). */
    void setAnalysis (theory::FormAnalysis analysis);

    /** Updates the controls for the selected chord and the current sections. */
    void updateControls();

    /** Called before the progression is changed (to stop the playback). */
    std::function<void()> onWillEdit;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class List;

    int currentSection() const; // section of the selected chord, -1 for none
    void startSection();
    void renameSection();
    void setRepeats (int repeats);
    void duplicateSection();
    void removeSection();

    AppState& state;
    theory::FormAnalysis analysis;

    juce::ComboBox labelBox;
    juce::TextButton startButton { loc ("Nouvelle section") };
    juce::Label repeatLabel, phraseLabel;
    juce::ComboBox repeatBox, phraseBox;
    juce::TextButton duplicateButton { loc ("Dupliquer") };
    juce::TextButton removeButton { loc ("Retirer") };

    juce::Viewport viewport;
    std::unique_ptr<List> list;
};

} // namespace mbox::composition
