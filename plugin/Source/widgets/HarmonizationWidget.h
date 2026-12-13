#pragma once

#include "SoundSupport.h"
#include "Toolbar.h"
#include "Widget.h"
#include "harmonization/MelodyRoll.h"

#include <mbox/theory/Reharmonization.h>

namespace mbox
{

/**
    Harmonisation widget: write a melody (piano roll, step input from the MIDI
    keyboard or the keyboard of the roll, or the melody of the audio analysis)
    and get several harmonisations in the current key, one per style
    (classical, functional, secondary dominants, modal mixture, jazz) plus
    variants. Each one can be heard with the melody, its chords changed one by
    one (click a chord: next alternative, right-click: list), and inserted in
    the progression (Composition tab) with voicings under the melody.

    The melody is kept in AppState (saved with the project); the music is in
    core (mbox::theory::harmonizeMelody).
*/
class HarmonizationWidget final : public Widget,
                                  private juce::ListBoxModel,
                                  private juce::Timer
{
public:
    explicit HarmonizationWidget (AppState&);
    ~HarmonizationWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void appStateChanged (AppState&, int changes) override;

    // Melody
    void setMelody (std::vector<theory::MelodyNote> notes);
    void appendNote (int note);
    void removeLastNote();
    void detectKey();
    void handleHeldNotes();

    // Harmonisations
    theory::Key currentKey() const;
    theory::HarmonizerOptions options() const;
    void recompute();
    void selectProposal (int index);
    const theory::Harmonization* current() const;
    void cycleChord (int index);
    void showChordMenu (int index);
    void setChord (int index, const theory::HarmonizedChord& chord);
    void updateLabels();

    // Output
    void showInsertMenu();
    void insert (bool replace);
    void startPlayback();
    void stopPlayback();
    void timerCallback() override;
    double secondsPerBeat() const;

    // ListBoxModel
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;

    juce::Label title, keyLabel, durationLabel, rhythmLabel, tempoLabel, info;
    juce::ComboBox durationBox, rhythmBox;
    ToolGroup keyGroup { juce::String::fromUTF8 ("Tonalité") }, inputGroup { juce::String::fromUTF8 ("Saisie de la mélodie") },
              rhythmGroup { "Harmonisation" }, playGroup { juce::String::fromUTF8 ("Écoute") };
    ToolButton detectKeyButton { Icon::detect, juce::String::fromUTF8 ("Détecter") };
    ToolButton stepInputToggle { Icon::midiIn, juce::String::fromUTF8 ("Saisie MIDI"), true };
    ToolButton undoButton { Icon::backspace, juce::String::fromUTF8 ("Retirer la dernière note") };
    ToolButton clearButton { Icon::eraser, "Effacer" };
    SoundSelector soundBox;

    ToolButton playButton { Icon::play, "Play" };
    juce::Slider tempoSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    ToolButton melodyToggle { Icon::melody, juce::String::fromUTF8 ("Mélodie"), true };
    ToolButton chordsToggle { Icon::chords, "Accords", true };
    ToolButton loopToggle { Icon::loop, "Boucle", true };
    ToolButton insertButton { Icon::insert, juce::String::fromUTF8 ("Insérer dans la progression…") };

    harmonization::MelodyRoll roll;
    juce::ListBox proposals { "Harmonisations" };

    std::vector<theory::Harmonization> results;
    std::vector<theory::Harmonization> edited; // results with the user's chord changes
    int selected = 0;

    std::vector<int> previousHeld;

    bool playing = false;
    double playStartMs = 0.0, playLengthSeconds = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonizationWidget)
};

} // namespace mbox
