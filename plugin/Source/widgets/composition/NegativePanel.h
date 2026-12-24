#pragma once

#include "../../state/AppState.h"
#include "../Toolbar.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/theory/NegativeHarmony.h>

#include <functional>
#include <set>
#include <vector>

namespace mbox::composition
{

/**
    "Harmonie négative": the progression reflected around the axis between the
    tonic and the fifth (theory::negativeChord), so major and minor swap and
    G7 -> C becomes Fm6 -> Cm.

    The boxes choose the axis (the key of the piece, or the local key of each
    chord when the progression modulates) and what is reflected (the whole
    progression, the section of the selected chord, or that chord alone). The
    list shows each chord before and after; its box leaves a chord as it is,
    to borrow only a few reflected chords, and a click plays the chord before
    then after. "Avant" and "Après" play the whole passage. With "Mélodie et
    basse", the lines written by hand are turned upside down with the chords.
    "Écrire" replaces the chords (one undo step); reflecting again gives the
    original notes back.

    The owner calls refresh() when the progression, the selection, the key,
    the tuning, the written lines, the form or the note naming change.
*/
class NegativePanel final : public juce::Component,
                            public juce::SettableTooltipClient,
                            private juce::Timer
{
public:
    explicit NegativePanel (AppState&);

    void refresh();

    /** Called before a preview is played (e.g. to stop the progression playback). */
    std::function<void()> onWillPlay;
    /** Length of a quarter note in seconds (the composition's tempo). */
    std::function<double()> secondsPerBeat;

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
    struct Row
    {
        int chord = 0;                  // index in the progression
        theory::Key key;                // key of its axis
        theory::PitchClass tonic;       // the same tonic in the current tuning
        theory::NegativeChord negative;
        std::vector<int> notes;         // voicing of the reflected chord
        bool reflected = true;          // false: left as it is
    };

    enum class Version { none, before, after };

    void compute();
    std::pair<int, int> range() const; // first and last chord reflected, -1, -1 for none
    bool lineWritten (WrittenVoice) const;
    bool reflectsLines() const;
    std::vector<WrittenNote> reflectedLine (WrittenVoice) const;
    void playRow (int row);
    void playPassage (Version);
    void stopPreview();
    void timerCallback() override;
    void write();
    int rowAt (juce::Point<int>) const;
    juce::Rectangle<int> rowBounds (int row) const;
    void setHovered (int row);
    void updateControls();

    AppState& state;
    juce::Label axisLabel, scopeLabel;
    juce::ComboBox axisBox, scopeBox;
    juce::ToggleButton linesToggle;
    ToolButton beforeButton { Icon::play, "Avant" }, afterButton { Icon::play, juce::String::fromUTF8 ("Apr\xc3\xa8s") };
    ToolButton writeButton { Icon::insert, juce::String::fromUTF8 ("\xc3\x89" "crire") };

    theory::Key home;
    std::vector<Row> rows;
    std::set<int> leftAlone;                 // chords unticked in the list
    std::vector<std::vector<int>> seenNotes; // voicings the ticks were made on
    int hovered = -1;

    Version playing = Version::none;
    double playStartMs = 0.0, playSeconds = 0.0;
    std::vector<double> rowEnds; // end of each row in the passage played, in seconds
    int playingRow = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NegativePanel)
};

} // namespace mbox::composition
