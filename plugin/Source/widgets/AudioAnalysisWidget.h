#pragma once

#include "SoundSupport.h"
#include "Widget.h"
#include "audio/AnalysisTimeline.h"

#include "../sound/AudioFilePlayer.h"
#include "../state/AudioAnalysisSession.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <memory>

namespace mbox
{

/**
    "Analyse audio" widget: loads a recording (WAV, AIFF, FLAC, OGG, MP3;
    button or drag and drop), analyses it in the background in the current
    tuning (mbox::analysis::analyseRecording) and shows the result on a
    timeline: chords with their Roman numerals, beat chroma, melody and bass.

    - "Play" plays the recording on the plugin output; "Original", "Accords",
      "Mélodie", "Basse" choose what is heard (the transcription is played
      with the shared piano / guitar sound, in the real tuning).
    - "Importer dans la composition" writes the chords to the progression
      (replace or append), each with its duration in beats and a voicing over
      the detected bass, optionally switching to the detected key.
    - "Exporter MIDI" saves chords, melody and bass as a 3-track MIDI file
      aligned on the detected beats (N-TET notes rounded to 12-TET).

    The recording and its transcription live in the processor
    (AudioAnalysisSession), so they survive closing the plugin window.
*/
class AudioAnalysisWidget final : public Widget,
                                  public juce::FileDragAndDropTarget,
                                  private juce::Timer
{
public:
    explicit AudioAnalysisWidget (AppState&);
    ~AudioAnalysisWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void parentHierarchyChanged() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int x, int y) override;

    /** Called on the message thread by the background job. */
    void recordingLoaded (juce::File file, std::shared_ptr<const std::vector<float>> samples, double sampleRate, juce::String error);
    void analysisFinished (analysis::Transcription result, int generation);

private:
    class Job;

    void appStateChanged (AppState&, int changes) override;
    void timerCallback() override;

    AudioAnalysisSession* session() const;
    sound::AudioFilePlayer* player() const;

    void chooseFile();
    void loadFile (const juce::File&);
    void startAnalysis();
    void cancelJob();
    void refreshFromSession();
    void updateControls();
    juce::String keyName() const;

    // Playback
    void togglePlayback();
    void startPlayback (double fromSeconds);
    void stopPlayback();
    void seek (double seconds);
    void scheduleTranscription (double position);
    void resetSchedule (double position);

    // Import / export
    std::vector<int> voicingFor (std::size_t chordIndex, const std::vector<int>& previous) const;
    void showImportMenu();
    void importChords (bool replace, bool applyKey);
    void importMelody();
    void applyDetectedKey();
    void exportMidi();
    void playChord (int index);

    juce::Label title, fileLabel, statusLabel, notice;
    juce::TextButton openButton { juce::String::fromUTF8 ("Ouvrir un fichier…") };
    juce::TextButton analyseButton { "Analyser" };
    juce::TextButton cancelButton { "Annuler" };
    double progressValue = 0.0;
    juce::ProgressBar progressBar { progressValue };

    juce::TextButton playButton { "Play" };
    juce::ToggleButton originalToggle { "Original" }, chordsToggle { "Accords" },
                       melodyToggle { juce::String::fromUTF8 ("Mélodie") }, bassToggle { "Basse" };
    SoundSelector soundBox;

    juce::TextButton importButton { juce::String::fromUTF8 ("Importer dans la composition…") };
    juce::TextButton keyButton;
    juce::TextButton exportButton { juce::String::fromUTF8 ("Exporter MIDI…") };
    juce::ToggleButton seventhsToggle { juce::String::fromUTF8 ("Septièmes") };
    juce::ToggleButton noteModelToggle { juce::String::fromUTF8 ("Réseau de notes") };
    juce::ToggleButton chromaToggle { "Chroma" };

    audio::AnalysisTimeline timeline;

    MusicBox2Processor* processor = nullptr; // set once the widget is in the editor (the processor outlives it)
    std::unique_ptr<Job> job;
    std::atomic<float> jobProgress { 0.0f };
    analysis::TranscriptionOptions jobOptions; // options of the running job
    int generation = 0;
    bool loading = false, analysing = false, dragOver = false;
    bool applyKeyOnImport = true;
    std::unique_ptr<juce::FileChooser> chooser;

    // Transcription playback (scheduled a little ahead of the recording).
    std::size_t nextChord = 0, nextMelody = 0, nextBass = 0;
    std::vector<std::vector<int>> chordVoicings;
    bool playing = false;
    double lastPosition = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AudioAnalysisWidget)
};

} // namespace mbox
