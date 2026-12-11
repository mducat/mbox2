#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/Tension.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/** The progression as played (chords + notes of the current tuning), for theory::progressionTension. */
std::vector<theory::PlayedChord> voicedProgression (const AppState&);

/** The state key as a functional key (major / minor, 12-TET tonic). */
theory::Key functionalKey (const theory::Scale&);

/** Timbre of the shared "Son" choice (piano when muted) and the state's roughness weight. */
theory::TensionSettings tensionSettings (const juce::Component& anyWidget, const AppState&);

/** Beat where each chord of the progression starts (one more entry: the end). */
std::vector<double> chordStartBeats (const AppState&); // in quarter notes

/**
    "Tension" strip of the composition: how tense each chord of the
    progression is, and the arc the composer wants.

    Each chord is a column as long as it lasts, as high as its tension
    (theory::progressionTension), coloured by its tonal function: the darker
    lower part is the roughness share (spectrum of the chords as voiced and
    played, piano or guitar of "Son", in the real tuning), the upper part the
    tonal share (function, sevenths, inversions, borrowed / applied chords,
    distance from the home key). The white line joins them.

    The yellow line is the target curve: drag on the strip to draw it, or pick
    a shape (arc, rise, release, two waves). With a curve, "Prochain accord"
    ranks its suggestions by how close they come to the curve where the chord
    will be inserted (dashed slot), and "Compléter" writes chords after the end
    of the progression until the curve is covered, following it.

    The slider sets what tension is made of, from the function only to the
    roughness only. Hovering a column explains its value; clicking a chord's
    name selects it.
*/
class TensionPanel final : public juce::Component,
                           public juce::SettableTooltipClient
{
public:
    explicit TensionPanel (AppState&);

    /** Recomputes the tension of the progression (the owner calls it when the state changes). */
    void refresh();

    /** Called before chords are appended by "Compléter" (e.g. to stop the playback). */
    std::function<void()> onWillEdit;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plotArea() const;
    juce::Rectangle<float> labelArea() const;
    int totalBeats() const;
    float xOfBeat (double beat) const;
    double beatAt (float x) const;
    float yOf (double tension) const;
    double tensionAt (float y) const;
    int chordAt (juce::Point<float>) const;
    void drawTo (juce::Point<float>);
    void applyShape (int id);
    void complete();
    void updateButtons();
    void checkTimbre();

    AppState& state;
    std::vector<theory::ChordTension> tensions;
    std::vector<double> starts; // beat (quarter note) of each chord, + the end
    analysis::Timbre timbre = analysis::Timbre::piano;
    int hovered = -1;
    std::optional<juce::Point<float>> lastDraw;

    juce::ComboBox shapeBox;
    juce::Slider weightSlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Label weightLeft, weightRight;
    juce::TextButton completeButton { juce::String::fromUTF8 ("Compléter") };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TensionPanel)
};

} // namespace mbox::composition
