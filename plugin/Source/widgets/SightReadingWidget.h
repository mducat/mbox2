#pragma once

#include "PianoView.h"
#include "SoundSupport.h"
#include "Widget.h"
#include "reading/ReadingScoreView.h"

#include <mbox/theory/SightReading.h>

#include <array>
#include <map>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace mbox
{

/**
    Sight reading ("Lecture"): short scores to play on the MIDI keyboard, or on
    the keyboard drawn at the bottom.

    Left: what is read (notes, intervals, chords, rhythm, melody), the level
    and the clef. Each choice explains itself in its tooltip.

    Notes, intervals and chords are read at one's own pace: the score waits for
    the right keys. Rhythm and melody are played with the metronome, after one
    bar of count-in, and every note is judged in time and in pitch.

    The scores are written for a 12-key keyboard; in another tuning the keys
    sound at the closest step, like everywhere else in the application.
*/
class SightReadingWidget final : public Widget,
                                 private juce::Timer
{
public:
    explicit SightReadingWidget (AppState&);
    ~SightReadingWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void visibilityChanged() override;
    void parentHierarchyChanged() override;

private:
    /** One line of the menu on the left; one choice is on in each group. */
    class ChoiceButton final : public juce::Button
    {
    public:
        ChoiceButton (const juce::String& name, const juce::String& tip, int radioGroup);
        void paintButton (juce::Graphics&, bool highlighted, bool down) override;
    };

    enum KeyChoice { keyOfLevel = 1, keyOfApp = 2 };
    enum HelpChoice { helpNever = 1, helpAfterMistake = 2, helpAlways = 3 };

    void appStateChanged (AppState&, int changes) override;
    void timerCallback() override;

    theory::reading::Settings currentSettings() const;
    bool isTimed() const { return theory::reading::isTimed (exercise); }
    theory::ear::Stats& currentStats();

    void settingsChanged();
    void newScore();
    void restart();
    void updateControls();
    void updateTooltips();

    void startTimedRun();
    void stopTimedRun();
    void finishTimedRun();
    void listen();

    void readMidiInput();
    void keyStruck (int midiNote, double timeMs);
    void playKey (int midiNote);
    int noteOfKey (int midiNote) const; // in the current tuning

    double msPerTick() const;
    double tickAt (double timeMs) const; // 0 = first beat after the count-in
    void refreshLooks();
    void refreshPiano();

    juce::String keyName() const;
    juce::String headline() const;
    juce::String sessionText();

    // -- State -----------------------------------------------------------------
    std::mt19937 rng { std::random_device {}() };
    theory::reading::Exercise exercise = theory::reading::Exercise::notes;
    theory::reading::Clef clef = theory::reading::Clef::treble;
    int level = 1;

    theory::reading::Score score;
    std::optional<theory::reading::StepRun> stepRun;
    std::optional<theory::reading::TimedRun> timedRun;
    bool timedRunning = false;
    bool anythingPlayed = false; // in the current run
    double startMs = 0.0;        // timed: first beat of the count-in; own pace: first key struck
    double nextScoreMs = 0.0;    // automatic next score, 0 = none planned
    std::uint32_t midiCursor = 0;
    juce::String feedback;
    juce::Colour feedbackColour;
    std::map<std::pair<int, int>, theory::ear::Stats> stats; // (exercise, clef)
    std::map<int, double> clickedKeys;                       // key of the drawn keyboard -> lit until (ms)
    std::array<std::uint64_t, 2> shownHeld {};

    // -- Components --------------------------------------------------------------
    std::vector<std::unique_ptr<ChoiceButton>> exerciseButtons, levelButtons, clefButtons;
    std::vector<std::pair<juce::String, juce::Rectangle<int>>> captions;
    juce::TextButton startButton,
                     listenButton { juce::String::fromUTF8 ("Écouter") },
                     nextButton { "Nouvelle" },
                     resetButton { juce::String::fromUTF8 ("Remettre à zéro") };
    juce::ToggleButton autoNextToggle { "Suivante auto" };
    juce::ToggleButton octaveToggle { "Octave exacte" };
    juce::ComboBox keyBox, helpBox;
    juce::Slider tempoSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    SoundSelector soundBox;
    ReadingScoreView scoreView;
    PianoView piano;

    juce::Rectangle<int> menuArea, scoreArea, headerArea, feedbackArea, sessionArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SightReadingWidget)
};

} // namespace mbox
