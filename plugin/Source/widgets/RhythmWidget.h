#pragma once

#include "HostSyncButton.h"
#include "Widget.h"
#include "rhythm/VoiceLane.h"

#include <mbox/rhythm/Rhythm.h>

#include <memory>
#include <vector>

namespace mbox
{

/**
    "Rythmes" tab: several rhythmic lines stacked over the same bar, one per
    instrument or voice, like a step sequencer.

    - Each voice has its own number of steps, so polyrhythms (3 against 4,
      5 against 4...) are just voices of 12 and 16 steps (or 5 and 4).
    - Sound of a voice: a synthesised percussion, or a pitched voice in the
      current tuning: a fixed note, the root of the chord sounding, or the
      whole chord ("Suivre la progression" walks through the composition's
      chords, one bar after the other).
    - Generators for the selected voice: Euclidean rhythm E(k, n) with
      rotation, timelines (claves, bells), syncopation by anticipation,
      off-beats, rotation; and grooves that fill every voice at once.
    - Meter (4/4, 6/8, 7/8 2+2+3...), tempo, swing (8ths or 16ths).
    - Under the voices, a reading of the selected one: inter-onset intervals,
      Euclidean / timeline recognised, syncopation (Longuet-Higgins & Lee).

    The section is part of AppState (saved with the project). Playback is
    scheduled ahead on the audio clock, so it keeps time whatever the UI does.
    "DAW" makes the voices follow the DAW's transport instead (HostSyncButton).
*/
class RhythmWidget final : public Widget,
                           private juce::Timer
{
public:
    explicit RhythmWidget (AppState&);
    ~RhythmWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void appStateChanged (AppState&, int changes) override;
    void timerCallback() override;

    void refresh();
    void syncLanes();
    void updateGenerator();
    void setSection (rhythm::Section s);
    void editSelected (const std::function<void (rhythm::Voice&)>& edit);

    // Playback
    void start();
    void stop();
    void showStopped(); // the transport as before "Lecture"
    void showPlayhead();
    void updateHostSync();
    void followHost();
    double sampleToQuarter (std::int64_t sample) const;
    std::int64_t quarterToSample (double q) const;
    void schedule (double fromQ, double toQ);
    void trigger (const rhythm::Voice& v, double q, float velocity, double stepQuarterNotes);
    void preview (int voiceIndex);
    double loopQuarterNotes() const;
    double tempoBpm() const; // quarter notes per minute, the DAW's while following it
    juce::String noteLabel (const rhythm::Voice& v) const;

    int selected = 0;

    // Transport
    bool playing = false;
    std::int64_t anchorSample = 0;
    double anchorQ = 0.0, scheduledUntil = 0.0, playheadQ = -1.0, tempoInUse = 100.0, sampleRate = 48000.0;

    // Top bar
    juce::TextButton playButton { juce::String::fromUTF8 ("\xe2\x96\xb6 Lecture") };
    juce::Slider tempoSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::ComboBox meterBox, swingUnitBox, grooveBox;
    juce::Slider swingSlider { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::ToggleButton followButton { "Suivre la progression" };
    juce::ToggleButton compositionButton { juce::String::fromUTF8 ("Jouer avec la composition") };
    juce::TextButton addButton { "+ Voix" };
    HostSyncButton hostSyncButton { state, HostSync::Source::rhythm };
    juce::Label hostTempoLabel;
    juce::Label tempoLabel, meterLabel, swingLabel, chordLabel;

    // Lanes
    juce::Component lanesHolder;
    juce::Viewport lanesView;
    std::vector<std::unique_ptr<VoiceLane>> lanes;

    // Generator (selected voice)
    juce::Label genTitle, stepsLabel, pulsesLabel, rotationLabel, syncLabel, noteLabelTitle, analysis;
    juce::Slider stepsSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::Slider pulsesSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::Slider rotationSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::Slider syncAmount { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    juce::Slider noteSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::TextButton euclidButton { "Euclidien" }, syncButton { "Syncoper" }, offbeatButton { "Contretemps" },
        leftButton { juce::String::fromUTF8 ("\xe2\x97\x80") }, rightButton { juce::String::fromUTF8 ("\xe2\x96\xb6") },
        clearButton { "Effacer" }, fillButton { "Toutes" };
    juce::ComboBox timelineBox;
    juce::Rectangle<int> topArea, generatorArea;

    bool updating = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RhythmWidget)
};

} // namespace mbox
