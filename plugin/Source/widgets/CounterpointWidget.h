#pragma once

#include "SoundSupport.h"
#include "Widget.h"

#include <mbox/theory/SpeciesCounterpoint.h>

#include <functional>
#include <optional>

namespace mbox
{

/**
    Engraves a two-voice species exercise: the cantus firmus in whole notes
    and the counterpoint on their own staves (treble or bass clef, chosen from
    each voice's range), the intervals as figures between the staves (8 6 3...,
    the dissonances in orange), ties over the bar lines, the opening rest.

    Clicking on the counterpoint staff past its last note writes the next
    note (pitch from the height); a click on a note selects it and a vertical
    drag moves it. With `editCantus`, the same is done on the cantus staff.
    Faults are drawn as rings around the notes involved; the hint shows, at
    the place of the next note, the pitches that make no error.
*/
class CounterpointScore final : public juce::Component
{
public:
    struct Model
    {
        const theory::CounterpointExercise* exercise = nullptr;
        const std::vector<theory::CpNote>* line = nullptr;
        const std::vector<theory::CpIssue>* issues = nullptr;
        int selectedIssue = -1;            // ringed
        int selectedNote = -1;             // counterpoint note
        int selectedCantus = -1;           // cantus note (cantus editing)
        bool editCantus = false;
        int nextTick = 0;                  // where the next note goes
        int nextLength = 0;                // its length in ticks, 0: the line is complete
        std::vector<theory::CpPitch> hints;
        double playTick = -1.0;            // playback cursor, ticks (-1: none)
    };

    void setModel (Model m);
    int preferredWidth (int minimum) const;

    /** x of a tick (start of a note) in the component, in pixels. */
    int xOfTick (int tick) const;

    std::function<void (theory::CpPitch)> onAppend;
    std::function<void (int)> onSelect;                         // -1: nothing
    std::function<void (int, theory::CpPitch, bool done)> onPitch;
    std::function<void (theory::CpPitch)> onCantusAppend;
    std::function<void (int)> onCantusSelect;
    std::function<void (int, theory::CpPitch, bool done)> onCantusPitch;
    std::function<bool (const juce::KeyPress&)> onKey;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    struct Staff
    {
        float top = 0.0f;      // top line
        bool treble = true;
        int bottomDiatonic() const noexcept { return treble ? 30 : 18; } // E4 / G2
    };
    struct Layout
    {
        float sp = 9.0f;
        float firstBarX = 0.0f, barWidth = 0.0f;
        Staff upper, lower;
        bool cpOnTop = true;
        float figuresY = 0.0f;
        int bars = 0;
    };

    Layout layout() const;
    float yOf (const Staff&, int diatonic, float sp) const;
    int diatonicAt (const Staff&, float y, float sp) const;
    float xOfTick (const Layout&, double tick) const;
    const Staff& cpStaff (const Layout& l) const   { return l.cpOnTop ? l.upper : l.lower; }
    const Staff& cfStaff (const Layout& l) const   { return l.cpOnTop ? l.lower : l.upper; }
    bool overStaff (const Staff&, float y, float sp) const;

    int cpNoteAt (juce::Point<float>) const;
    int cantusNoteAt (juce::Point<float>) const;

    void drawStaff (juce::Graphics&, const Layout&, const Staff&) const;
    void drawNote (juce::Graphics&, const Layout&, const Staff&, theory::CpPitch, float x, int ticks, juce::Colour,
                   bool accidental, bool natural) const;

    Model model;
    std::optional<juce::Point<float>> hover;
    struct Drag { bool cantus; int index; int startDiatonic; float startY; int diatonic; };
    std::optional<Drag> drag;
};

/**
    Species counterpoint (Fux), as a guided exercise: a cantus firmus (one of
    Fux's six, or written by hand), a species (1 to 5) and a position (above
    or under the cantus). The user writes the counterpoint note by note on
    the staff; "Vérifier" checks it (theory::checkCounterpoint) and lists the
    faults with their explanation, ringed on the staff, with a mark out of
    20; "Indice" shows the notes that can come next without a fault;
    "Solution" writes a correct counterpoint (another one at each click).
    Everything is heard and measured in the current tuning (N-TET): the
    exercise stays modal and diatonic, only the sizes of the intervals change.
*/
class CounterpointWidget final : public Widget,
                                 private juce::Timer
{
public:
    explicit CounterpointWidget (AppState&);
    ~CounterpointWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void appStateChanged (AppState&, int changes) override;
    void timerCallback() override;

    void loadCantus (int index);
    void setSpecies (theory::Species);
    void lineChanged (bool keepIssues = false);
    void recheck (bool complete);
    void refreshScore();
    int nextLength() const;
    int startTick() const;

    void append (theory::CpPitch);
    void removeLast();
    void setNotePitch (int index, theory::CpPitch, bool done);
    void alter (int delta);
    bool handleKey (const juce::KeyPress&);
    void solution();
    void play();
    void stop();
    void hear (theory::CpPitch, const theory::CpPitch* against = nullptr);

    void paintPanel (juce::Graphics&) const;
    juce::String noteDetail() const;

    theory::CounterpointExercise exercise;
    std::vector<theory::CpNote> line;
    std::vector<theory::CpIssue> issues;
    bool checked = false;         // issues come from a full check ("Vérifier"), not the live one
    bool solutionShown = false;
    int selectedIssue = -1;
    int selectedNote = -1;
    int selectedCantus = -1;
    int variant = 0;
    int panelScroll = 0;
    double playStart = -1.0;      // Time::getMillisecondCounterHiRes at the start of the playback
    double secondsPerTick = 0.21;
    std::vector<juce::Rectangle<int>> issueRows; // clickable rows of the panel

    juce::Rectangle<int> panelArea;

    juce::ComboBox cantusBox, speciesBox, positionBox, valueBox;
    juce::ToggleButton restToggle { juce::String::fromUTF8 ("Silence au début") };
    juce::ToggleButton liveToggle { juce::String::fromUTF8 ("Correction en direct") };
    juce::ToggleButton hintToggle { juce::String::fromUTF8 ("Indice") };
    juce::ToggleButton editCantusToggle { juce::String::fromUTF8 ("Modifier le cantus") };
    juce::TextButton checkButton { juce::String::fromUTF8 ("Vérifier") };
    juce::TextButton solutionButton { juce::String::fromUTF8 ("Solution") };
    juce::TextButton undoButton { juce::String::fromUTF8 ("Effacer la dernière") };
    juce::TextButton clearButton { juce::String::fromUTF8 ("Tout effacer") };
    juce::TextButton playButton { juce::String::fromUTF8 ("Jouer") };
    SoundSelector sound;

    juce::Viewport viewport;
    CounterpointScore score;

    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CounterpointWidget)
};

} // namespace mbox
