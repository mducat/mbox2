#pragma once

#include "../../state/AppState.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/FourPartWriting.h>

#include <functional>
#include <optional>
#include <vector>

namespace mbox::composition
{

/**
    "Choral": the progression written for four voices, soprano, alto, tenor
    and bass, in the chorale style of classical harmony
    (theory::fourPartAlternatives).

    Every chord keeps its bass (so its inversion) and its extensions when
    there is room; the doublings, the omitted fifth, the ranges of the voices,
    the spacing, and above all the voice leading from chord to chord are
    chosen at once to avoid the faults that "Fautes" reports (parallel fifths
    and octaves, unresolved leading tone or seventh...).

    The boxes above the cards choose the soprano ("Libre", or "Mélodie": the
    notes of the melody staff are kept on top and the three other voices are
    written under them), the start (octave, third or fifth position) and the
    spacing (close / open position). The cards are the best realisations:
    their name, how many faults the check still finds, how much the voices
    move, and the four lines drawn across the chords (hover: the doublings of
    every chord). A click plays one; "Écrire" writes its voicings into the
    progression (and turns "Fautes" on to show the check), "Rétablir" puts
    back the voicings that were there before. With "Mélodie", the chords get
    the alto, tenor and bass only: the melody staff is the soprano, and the
    check reads the four voices together.

    The owner calls refresh() when the progression, the key, the tuning, the
    written lines or the note naming change.
*/
class FourPartPanel final : public juce::Component,
                            public juce::SettableTooltipClient
{
public:
    explicit FourPartPanel (AppState&);

    void refresh();

    /** Called before a realisation is played (e.g. to stop the progression playback). */
    std::function<void()> onWillPlay;
    /** Length of a beat in seconds (the composition's tempo). */
    std::function<double()> secondsPerBeat;
    /** Melody note over each chord (first note of the melody staff in that chord, current tuning), nothing where there is none. */
    std::function<std::vector<std::optional<int>>()> melodyNotes;
    /** Called once voicings were written into the progression. */
    std::function<void()> onWritten;

    /** Height that shows everything in this width (the panel is a section of a side menu that scrolls). */
    int heightForWidth (int width) const;

    /** Called when that height may have changed. */
    std::function<void()> onHeightChanged;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Card
    {
        theory::FourPartRealisation realisation;
        juce::Rectangle<int> bounds, playBounds, writeBounds;
    };

    void compute();
    void layoutCards();
    void play (int index);
    void write (int index);
    void restore();
    void setHovered (int index);
    int cardAt (juce::Point<int>) const;
    bool usesMelody() const;
    bool backupMatches() const;
    juce::String tooltipFor (int index) const;
    /** Notes written into chord k for a realisation: without the soprano where the melody staff carries it. */
    std::vector<int> chordNotes (const theory::FourPartRealisation&, std::size_t k) const;

    AppState& state;
    std::vector<Card> cards;
    int hovered = -1, heard = -1, written = -1;
    juce::String message; // why there is nothing to show
    std::vector<bool> sopranoOnMelody; // per chord: the soprano is the melody note (not written into the chord)

    // Voicings before the last "Écrire", to put them back.
    std::vector<theory::Chord> backupChords;
    std::vector<std::vector<int>> backupNotes;
    std::vector<std::vector<int>> writtenNotes; // what "Écrire" wrote, to know whether it is still there

    juce::Label sopranoLabel, startLabel, spacingLabel;
    juce::ComboBox sopranoBox, startBox, spacingBox;
    juce::TextButton restoreButton { juce::String::fromUTF8 ("R\xc3\xa9tablir") };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FourPartPanel)
};

} // namespace mbox::composition
