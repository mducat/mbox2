#pragma once

#include "SoundSupport.h"
#include "Widget.h"

#include <mbox/theory/Modes.h>

#include <memory>
#include <vector>

namespace mbox
{

/**
    "Modes et gammes": explores the scales and modes offered in the current
    tuning, and sets the key of the whole editor.

    - Left: every scale usable in the tuning, grouped by family (modes of the
      major, of the melodic / harmonic minor, pentatonics, symmetric scales,
      maqamat, scales native to 19-TET and 31-TET). Clicking one sets the key
      (the header's tonic stays), so the instruments, the circle of fifths and
      the tonal map follow.
    - The N-step octave as a circle: the scale is a polygon, each note shows
      its name and degree label ("b3", "#4", "½b3" for a neutral third);
      characteristic notes (what sets a mode apart from major / minor) are
      orange. Click a note to hear it.
    - Steps, cents, the parent scale ("mode II of C major").
    - The modes of the same scale on the same tonic, from brightest to
      darkest: click one to switch to it (Lydian -> Ionian -> ... -> Locrian).
    - Triads or seventh chords on each degree: click to hear one and add it
      to the progression.
*/
class ScaleExplorerWidget final : public Widget
{
public:
    explicit ScaleExplorerWidget (AppState&);
    ~ScaleExplorerWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    class ScaleList;

    struct Hit
    {
        enum Kind { note, mode, chord } kind;
        juce::Rectangle<float> bounds;
        int index;
    };

    void appStateChanged (AppState&, int changes) override;
    void rebuild();
    void layoutContent();
    void playScale();
    void click (const Hit&);
    const Hit* hitAt (juce::Point<float>) const;

    int noteNumber (int degree) const; // middle octave note of a degree

    // Analysis of the current key (rebuilt on key / tuning / naming changes)
    std::vector<theory::modes::Degree> degrees;
    std::vector<std::string> names;
    std::vector<int> pattern, characteristic;
    std::vector<theory::modes::Rotation> rotations; // modes on the same tonic, brightest first
    std::vector<theory::modes::DegreeChord> chords;
    juce::String title, subtitle, description, relative;

    // Layout (widget coordinates)
    juce::Rectangle<int> headerArea, descriptionArea, circleArea, infoArea, modesArea, chordsArea;
    std::vector<Hit> hits;
    int hovered = -1; // index in hits

    std::unique_ptr<ScaleList> list;
    juce::Viewport listViewport;
    juce::TextButton playButton, triadsButton, seventhsButton;
    SoundSelector soundBox;
    int chordSize = 3;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScaleExplorerWidget)
};

} // namespace mbox
