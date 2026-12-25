#pragma once

#include "../../state/AppState.h"
#include "ChordTextDialog.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/Modulation.h>

#include <functional>

namespace mbox::composition
{

/**
    Writes a modulation plan into the progression (see ChordTextPlacement):
    each chord voiced for keyboard (theory::voicePlan, notes spelled on the
    tuning's chain of fifths), with its numeral ("vi=ii" for the pivot) and
    its symbol, `ticks` long (0 = one bar). An enharmonic pivot whose two
    spellings differ in the tuning (19-TET, 31-TET...) is written twice, half
    as long each: as the old key spells it, then as the new key does.
    The departure tonic is left out when the chord before the insertion
    point is already that chord. Returns the number of chords written; the
    last one is selected.
*/
int insertModulationPlan (AppState& state, const theory::ModulationPlan& plan, ChordTextPlacement placement, int ticks);

/** Key heard at the insertion point: analyses the progression up to it (theory::analyseKeys), else the app key. */
theory::Key keyAtInsertionPoint (const AppState& state, ChordTextPlacement placement);

/**
    "Moduler…": plans a modulation from one key to another
    (theory::modulationPlans) and writes it into the composition.

    - "De": the key at the insertion point (analysed from the progression),
      "vers": any of the 24 keys, the closely related ones first.
    - Left: the plans, best first (common chord, borrowed or applied pivot,
      enharmonic respelling, chromatic slide, chromatic mediant, chain of
      dominants, detour through a related key, direct modulation).
    - Right: the chosen plan as chord chips under the keys they belong to
      (the pivot sits under both), its explanation and, in N-TET, what
      happens to the enharmonic pivot. A chip plays its chord.
    - "Écouter" plays the plan, "Insérer" writes it at the end, after the
      selected chord or in place of the progression, one chord per bar or
      two.
*/
class ModulationDialog final : public juce::Component,
                               private AppState::Listener
{
public:
    ModulationDialog (AppState&, std::optional<theory::Key> target, ChordTextPlacement initialPlacement, int initialRhythm);
    ~ModulationDialog() override;

    /** Called after an insertion: the target key, the placement and rhythm chosen (to offer them again), a summary for the status line. */
    std::function<void (const theory::Key& target, ChordTextPlacement, int rhythm, const juce::String& summary)> onInserted;

    /** Called before inserting or playing (e.g. to stop the playback). */
    std::function<void()> beforeInsert;

    void resized() override;
    void paint (juce::Graphics&) override;

    /** Opens the dialog in its own window, centred on `parent`. */
    static juce::Component::SafePointer<juce::DialogWindow> launch (juce::Component& parent, std::unique_ptr<ModulationDialog> dialog);

    class PlanList;
    class PlanView;

private:
    void appStateChanged (AppState&, int changes) override;
    void fillKeyBoxes();
    void fillTargetBox();
    void updatePlans();
    void selectPlan (int index);
    void play();
    void playStep (int step);
    void insert();
    void close();
    ChordTextPlacement placement() const;
    int ticksPerChord() const;
    std::optional<theory::Key> chosenKey (const juce::ComboBox&) const;
    void selectKey (juce::ComboBox&, const theory::Key&);

    AppState& state;
    juce::Component::SafePointer<juce::Component> soundSource; // in the editor: this window is outside of it, and has no sound of its own
    std::vector<theory::ModulationPlan> plans;
    std::vector<theory::VoicedStep> voiced; // the selected plan, voiced in the current tuning
    int selected = -1;

    juce::Label fromLabel, toLabel, explanation, tuningNote;
    juce::ComboBox fromBox, toBox, placementBox, rhythmBox;
    std::unique_ptr<PlanList> list;
    std::unique_ptr<PlanView> view;
    juce::TextButton playButton { juce::String::fromUTF8 ("Écouter") },
                     insertButton { juce::String::fromUTF8 ("Insérer") },
                     closeButton { "Fermer" };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModulationDialog)
};

} // namespace mbox::composition
