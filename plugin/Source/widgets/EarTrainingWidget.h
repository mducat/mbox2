#pragma once

#include "SoundSupport.h"
#include "Widget.h"

#include <mbox/theory/EarTraining.h>

#include <map>
#include <random>
#include <utility>
#include <vector>

namespace mbox
{

/**
    Ear training ("Oreille"): intervals, chords, scale degrees and cadences
    to recognise by ear, in the current tuning (N-TET included: the
    "Microtonal" level asks neutral thirds, quarter tones, septimal chords...).

    Top bar: exercise, level, the exercise's options (direction of the
    intervals, arpeggiated chords / inversions, key of the app or random key),
    tempo and the shared "Son" selector.

    Left: the question (Écouter / Contexte / Réponse / Suivante) and a grid of
    answers. Click an answer (or press its number) to answer; once answered,
    clicking any answer plays it the same way, to compare it with the right one.

    Right: the score of the session (first tries only), the streak, the
    success rate of each answer and the most frequent confusions. The answers
    missed come back more often (theory::ear::Stats::weight).
*/
class EarTrainingWidget final : public Widget,
                                private juce::Timer
{
public:
    explicit EarTrainingWidget (AppState&);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    enum KeyChoice
    {
        keyOfApp = 1,
        keyRandom = 2
    };

    void appStateChanged (AppState&, int changes) override;
    void timerCallback() override;

    theory::ear::Settings currentSettings() const;
    theory::ear::Stats& currentStats();
    const theory::ear::Stats& currentStats() const;

    void rebuildLevelBox();
    void updateOptionVisibility();
    void newQuestion (bool play = true);
    void playQuestion (bool withContext = true);
    void playContext();
    void playSounds (const std::vector<theory::ear::Sound>& sounds, double offsetBeats);
    void answer (int choiceIndex);
    void reveal();

    juce::String explanation() const;
    juce::String noteName (int note) const;
    juce::String keyName() const;
    std::pair<juce::String, juce::String> intervalNames (int low, int high, int steps) const;
    juce::String prompt() const;
    double secondsPerBeat() const;

    void paintQuestion (juce::Graphics&);
    void paintAnswers (juce::Graphics&);
    void paintStats (juce::Graphics&);

    int choiceAt (juce::Point<int>) const;

    // -- State -----------------------------------------------------------------
    std::mt19937 rng { std::random_device {}() };
    theory::ear::Question question;
    bool hasQuestion = false;
    bool answered = false;   // first answer given (or revealed): the score is set, clicks now compare
    bool revealed = false;   // "Réponse" pressed: counted as a miss
    int chosen = -1;         // first answer given
    int compared = -1;       // answer played for comparison
    int hovered = -1;
    int questionNumber = 0;
    std::map<std::pair<int, int>, theory::ear::Stats> stats; // (exercise, divisions)

    // -- Layout ------------------------------------------------------------------
    juce::Rectangle<int> questionArea, answersArea, statsArea;
    std::vector<juce::Rectangle<int>> choiceBoxes;

    juce::ComboBox exerciseBox, levelBox, directionBox, chordModeBox, keyBox, tempoBox;
    juce::ToggleButton inversionsToggle { juce::String::fromUTF8 ("Renversements") };
    juce::ToggleButton autoNextToggle { juce::String::fromUTF8 ("Suivante auto") };
    juce::TextButton listenButton { juce::String::fromUTF8 ("Écouter") },
                     contextButton { juce::String::fromUTF8 ("Tonalité") },
                     revealButton { juce::String::fromUTF8 ("Réponse") },
                     nextButton { juce::String::fromUTF8 ("Suivante") },
                     resetButton { juce::String::fromUTF8 ("Remettre à zéro") };
    SoundSelector soundBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EarTrainingWidget)
};

} // namespace mbox
