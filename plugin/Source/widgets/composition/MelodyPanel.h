#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/MelodyGenerator.h>
#include <mbox/theory/MotifVariations.h>

#include <functional>
#include <vector>

namespace mbox::composition
{

/**
    "Mélodie" (tab under the score): generates melodies over the chords of the
    composition (theory::generateMelody) and writes the chosen one on the
    melody staff, as a line written by hand (so it can be edited note by note).

    Settings above the cards: the contour (arc, rise, fall, valley, waves,
    free), the density (long notes ... running eighths and sixteenths), the
    leaps (stepwise ... arpeggios and wide leaps), the register, "Tension"
    (the register, the density and the dissonance follow the target curve of
    the "Tension" strip, or, without a curve, the measured tension of the
    chords), "Motif" (the rhythm and the shape of the first bars come back in
    each phrase), and where to write: the whole grid, from the selected chord
    to the end, or only the chords without a melody yet.

    Four proposals are shown as small piano rolls over the chords (chord
    changes as lines, the tension target in yellow). A click plays one with
    the chords, a double click or "Écrire" writes it; "↻" asks for four others.
*/
class MelodyPanel final : public juce::Component
{
public:
    explicit MelodyPanel (AppState&);

    /** Recomputes the proposals (chords, key, tuning, meter or curve changed). */
    void refresh();

    /** Plays notes (absolute ticks, note numbers of the current tuning), with the chords under them. */
    std::function<void (const theory::Motif&, bool withChords)> onPlay;

    /** Called before the melody is written (stop the playback). */
    std::function<void()> onWillWrite;

    /** Called before the panel plays something. */
    std::function<void()> onWillPlay;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    enum class Scope { all = 1, fromSelected, empty };

    struct Proposal
    {
        std::vector<theory::GeneratedMelodyNote> notes; // chordIndex into the whole progression
        theory::MelodyStats stats;
        int variant = 0;
    };

    class Cards final : public juce::Component
    {
    public:
        explicit Cards (MelodyPanel& p) : panel (p) {}
        void paint (juce::Graphics&) override;
        void mouseMove (const juce::MouseEvent&) override;
        void mouseExit (const juce::MouseEvent&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        int cardAt (juce::Point<int>) const;
        MelodyPanel& panel;
    };

    theory::MelodySettings currentSettings() const;
    std::pair<int, int> chordRange() const; // first, last chord the melody is written over
    theory::TensionCurve tensionTarget() const;
    theory::Motif absolute (const Proposal&) const;
    std::vector<int> chordStarts() const; // ticks, size + 1
    bool writesOnlyEmptyChords() const { return scopeBox.getSelectedId() == static_cast<int> (Scope::empty); }
    bool chordHasMelody (int chord) const;

    void layoutCards();
    void play (int index);
    void write (int index);
    void setHovered (int index);
    void updateButtons();

    AppState& state;
    std::vector<Proposal> proposals;
    theory::TensionCurve shownTension; // the target used, for the cards
    std::vector<juce::Rectangle<int>> cardBounds;
    juce::Rectangle<int> textArea;
    int hovered = -1, chosen = -1;
    int variantBase = 0;

    juce::Label contourLabel, densityLabel, leapsLabel, scopeLabel;
    juce::ComboBox contourBox, registerBox, scopeBox;
    juce::Slider densitySlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::Slider leapsSlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };
    juce::ToggleButton tensionToggle { "Tension" };
    juce::ToggleButton motifToggle { "Motif" };
    juce::TextButton againButton { juce::String::fromUTF8 ("\xe2\x86\xbb") };
    juce::TextButton writeButton { juce::String::fromUTF8 ("\xc3\x89" "crire") };

    juce::Viewport viewport;
    Cards cardsView { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyPanel)
};

} // namespace mbox::composition
