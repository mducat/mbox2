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

    From the composition ("Gammes"), a chord-scale can be opened here without
    touching the key (AppState::getExploredScale): the header then says which
    chord it comes from, the list and the modes change that scale, "Revenir
    à la tonalité" goes back to the key and "En faire la tonalité" keeps it.
*/
class ScaleExplorerWidget final : public Widget
{
public:
    explicit ScaleExplorerWidget (AppState&);
    ~ScaleExplorerWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;
private:
    class ScaleList;
    class Content;

    void paintContent (juce::Graphics&);
    void contentMouseUp (const juce::MouseEvent&);
    void contentMouseMove (const juce::MouseEvent&);
    void contentMouseExit();

    /**
        Lays out the right-hand side in `area` (content coordinates). With
        measureOnly, sets nothing and returns the height it needs at that width.
    */
    int layoutRight (juce::Rectangle<int> area, bool measureOnly);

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

    int noteNumber (int degree) const;

    /** Mode chips (index in rotations, bounds) flowing in `bounds`, and the rows they need at a width. */
    std::vector<std::pair<int, juce::Rectangle<float>>> modeChips (juce::Rectangle<int> bounds) const;
    int modeRows (int width) const; // middle octave note of a degree

    // Analysis of the current key (rebuilt on key / tuning / naming changes)
    std::vector<theory::modes::Degree> degrees;
    std::vector<std::string> names;
    std::vector<int> pattern, characteristic;
    std::vector<theory::modes::Rotation> rotations; // modes on the same tonic, brightest first
    std::vector<theory::modes::DegreeChord> chords;
    juce::String title, subtitle, description, relative;

    // Layout (coordinates of the scrolling content)
    juce::Rectangle<int> headerArea, descriptionArea, circleArea, infoArea, modesArea, chordsArea;
    std::vector<Hit> hits;
    int hovered = -1; // index in hits
    int titleReserve = 450; // header width kept for the buttons right of the title

    std::unique_ptr<ScaleList> list;
    juce::Viewport listViewport;
    std::unique_ptr<Content> content;   // declared before the controls it holds
    juce::Viewport contentViewport;
    juce::TextButton playButton, triadsButton, seventhsButton;
    juce::TextButton backButton, keyButton; // shown while a chord-scale is explored
    SoundSelector soundBox;
    int chordSize = 3;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ScaleExplorerWidget)
};

} // namespace mbox
