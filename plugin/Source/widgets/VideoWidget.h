#pragma once

#include "Widget.h"
#include "video/MotifPreview.h"
#include "video/ParameterList.h"

#include "../video/VideoStudio.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <memory>

class MusicBox2Processor;

namespace mbox
{

/**
    "Vidéo" tab: shapes drawn by the spectral analysis of a sound, exported as
    MP4 files (mbox::video).

    - The sound: a file (button or drag and drop), the recording of the "Analyse
      audio" tab, or the composition as "Play" performs it.
    - The library of motifs at the bottom, every thumbnail alive; the chosen one
      large in the preview, in the shape of the video to come, with the sound.
      Until a sound is chosen, a few chords show what the motifs do.
    - The settings on the right: those of every motif and those of the chosen one
      ("Motif"), then the effects applied to the finished picture ("Effets").
    - "Lancer un rendu…" adds the video to a queue that works in the background:
      several renders can wait, and the tab and the window can be closed.

    The sound, the settings and the queue live in the processor (VideoStudio).
*/
class VideoWidget final : public Widget,
                          public juce::FileDragAndDropTarget,
                          private juce::ChangeListener,
                          private juce::Timer
{
public:
    explicit VideoWidget (AppState&);
    ~VideoWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    /** Called on the message thread by the background job. */
    void soundReady (std::shared_ptr<const video::VideoSound>, juce::String error, bool isDemo);

private:
    class Job;
    class QueueList;

    void appStateChanged (AppState&, int changes) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override;
    void timerCallback() override;

    video::VideoStudio* studio() const;
    std::shared_ptr<const video::VideoSound> shownSound() const; // the chosen sound, else the demo

    void showSoundMenu();
    void chooseFile();
    void loadFile (const juce::File&);
    void loadAnalysedRecording();
    void loadComposition();
    void prepareDemo();
    void startJob (std::unique_ptr<Job>);
    void stopJob();

    void togglePlayback();
    void startPlayback (double from);
    void stopPlayback();
    double currentTime();

    void chooseRender();
    void settingsChanged();
    void refreshControls();
    void refreshMotif();   // the controls that depend on the motif chosen
    void refreshEffects();
    void showPage (bool effects);
    void layoutPages();
    void updatePreview (bool thumbnails = true);

    juce::Label title, soundLabel, notice, timeLabel;
    juce::TextButton soundButton { juce::String::fromUTF8 ("Choisir un son…") };
    juce::TextButton playButton { "Play" };
    juce::Slider positionSlider { juce::Slider::LinearHorizontal, juce::Slider::NoTextBox };

    juce::Label tempoLabel, paletteLabel, reactionLabel, haloLabel, speedLabel, formatLabel, queueLabel;
    juce::Slider tempoSlider, reactionSlider, haloSlider, speedSlider;
    juce::ToggleButton namesToggle { "Noms des notes" };
    juce::ComboBox paletteBox, formatBox, rateBox;
    juce::TextButton motifTab { "Motif" }, effectsTab { "Effets" };
    juce::TextButton resetButton { juce::String::fromUTF8 ("Réglages par défaut") };
    juce::Label presetLabel;
    juce::ComboBox presetBox;
    ParameterList ownList, effectList;
    juce::Component motifPage, effectsPage; // of the settings, one or the other in the view
    juce::Viewport settingsView;
    juce::TextButton renderButton { juce::String::fromUTF8 ("Lancer un rendu…") };
    juce::TextButton clearButton { "Vider la liste" };
    juce::Viewport queueView;
    std::unique_ptr<QueueList> queueList;

    MotifPreview preview;
    MotifLibrary library;
    MotifPainter painter; // last: its thread stops before what it draws for goes away

    MusicBox2Processor* processor = nullptr; // set once the widget is in the editor (the processor outlives it)
    std::shared_ptr<const video::VideoSound> demo;
    std::unique_ptr<Job> job;
    std::atomic<float> jobProgress { 0.0f };
    int lastGeneration = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::File lastFolder;

    bool playing = false, dragOver = false, anyRender = false;
    double startedAt = 0.0, startedFrom = 0.0, position = 0.0; // seconds

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VideoWidget)
};

} // namespace mbox
