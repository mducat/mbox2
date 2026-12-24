#pragma once

#include "SoundSupport.h"
#include "MidiDragButton.h"
#include "Toolbar.h"
#include "Widget.h"
#include "patterns/NoteRoll.h"

#include <mbox/theory/MelodyPattern.h>

namespace mbox
{

/**
    "Blocs mélodiques": write the melody or the bass of the composition in a
    piano roll (the chords of the progression underneath, as in the
    harmonisation tab), and build a library of reusable blocks of notes
    (theory::MelodyPattern) to paste on either line.

    - The roll edits the line written by hand on the composition's melody or
      bass staff (a generated line becomes a written one when edited), with
      the other line in grey.
    - A block is made from the selected notes ("Créer un bloc", or right-click)
      or from scratch ("Nouveau"), and edited in the small roll of the library.
    - A click on a block arms it: the notes follow the mouse over the roll, a
      click pastes them there (several times in a row; Escape or right-click
      to stop). A block follows the chord it is pasted on, the key, or keeps
      its intervals or its pitches; "Ajuster aux accords" moves the notes on
      the beats to chord tones.
    - "Vers le DAW": dragged to a track of the DAW, the line or the selected
      block becomes a MIDI clip there (MidiDragButton).

    Every edit, paste and change of the library is one step of the global
    undo history. Everything is counted in steps of the current tuning.
*/
class MelodyPatternWidget final : public Widget,
                                  private juce::ListBoxModel,
                                  private juce::Timer
{
public:
    explicit MelodyPatternWidget (AppState&);
    ~MelodyPatternWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void appStateChanged (AppState&, int changes) override;

    // The line
    bool editingBass() const noexcept { return bassButton.getToggleState(); }
    WrittenVoice voice() const noexcept { return editingBass() ? WrittenVoice::bass : WrittenVoice::melody; }
    void refreshLine();
    void refreshChords();
    void writeLine (const theory::Motif& notes, const char* what);
    int noteLengthTicks() const;

    // Blocks
    std::vector<theory::PatternChord> patternChords() const;
    theory::PatternPlacement placementAt (int tick, int anchorNote) const;
    theory::Motif placedAt (int tick, int anchorNote) const;
    const theory::MelodyPattern* currentPattern() const;
    void selectPattern (int index, bool arm);
    void arm (bool shouldArm);
    void pasteAt (int tick, int anchorNote);
    void pasteAtEnd();
    void createFromSelection();
    void newPattern();
    void duplicatePattern();
    void deletePattern();
    void renamePattern (const juce::String& name);
    void setPatternLength (int beats);
    void editPatternNotes (const theory::Motif& notes);
    void refreshEditor();
    void updateInfo();

    std::optional<MidiDragContent> dragContent (const theory::Motif& notes, const juce::String& name) const;

    // Sound
    void playMotif (const theory::Motif& notes, bool withChords);
    void startPlayback();
    void stopPlayback();
    void timerCallback() override;
    double secondsPerTick() const;

    // ListBoxModel
    int getNumRows() override;
    void paintListBoxItem (int row, juce::Graphics&, int width, int height, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int lastRowSelected) override;

    // Toolbar
    ToolGroup lineGroup { "Ligne" }, writeGroup { juce::String::fromUTF8 ("Écrire") }, playGroup { juce::String::fromUTF8 ("Écoute") },
              blockGroup { "Blocs" };
    ToolButton melodyButton { Icon::melody, juce::String::fromUTF8 ("Mélodie"), true };
    ToolButton bassButton { Icon::octaveDown, "Basse", true };
    ToolButton ghostToggle { Icon::layers, "Autre ligne", true };
    juce::Label durationLabel, tempoLabel, pasteLabel, info;
    juce::ComboBox durationBox, transpositionBox;
    ToolButton clearButton { Icon::eraser, "Effacer" };
    MidiDragButton dragLineButton { Icon::dragOut, "Vers le DAW" }; // drag and drop of the line
    ToolButton playButton { Icon::play, "Play" };
    juce::Slider tempoSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    ToolButton loopToggle { Icon::loop, "Boucle", true };
    SoundSelector soundBox;
    ToolButton createButton { Icon::plus, juce::String::fromUTF8 ("Créer un bloc") };
    ToolButton fitToggle { Icon::chordNotes, "Ajuster aux accords", true };
    ToolButton pasteEndButton { Icon::insert, juce::String::fromUTF8 ("Coller à la fin") };

    patterns::NoteRoll roll;

    // Library
    juce::Label libraryTitle, editorTitle, lengthLabel;
    juce::ListBox library { "Blocs" };
    ToolButton newButton { Icon::plus, "Nouveau" };
    ToolButton duplicateButton { Icon::layers, "Dupliquer" };
    ToolButton deleteButton { Icon::trash, "Supprimer" };
    juce::TextEditor nameEditor;
    juce::ComboBox lengthBox;
    ToolButton playBlockButton { Icon::play, juce::String::fromUTF8 ("Écouter") };
    MidiDragButton dragBlockButton { Icon::dragOut, "Vers le DAW" }; // drag and drop of the selected block
    patterns::NoteRoll editor;

    int current = -1;     // selected block
    bool armed = false;   // pasting the selected block
    std::vector<int> starts; // chord starts (+ end) of the progression, in ticks
    juce::String notice;  // last message of an action (shown in the info line)

    bool playing = false;
    double playStartMs = 0.0, playLengthSeconds = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyPatternWidget)
};

} // namespace mbox
