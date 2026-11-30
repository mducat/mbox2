#pragma once

#include <mbox/analysis/Transcription.h>
#include <mbox/theory/Tuning.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <string>
#include <vector>

namespace mbox::audio
{

/**
    Timeline of a transcription: bar ruler, chord lane, beat chroma (one row
    per step of the tuning) and a piano roll with the melody (blue) and the
    bass (orange), plus a playhead.

    Mouse: click = move the playhead there (on a chord: select it), drag =
    scroll, wheel = zoom around the pointer (horizontal wheel / Shift+wheel =
    scroll), double-click on a chord = play it.
*/
class AnalysisTimeline final : public juce::Component,
                               private juce::ScrollBar::Listener
{
public:
    AnalysisTimeline();
    ~AnalysisTimeline() override;

    /** `transcription` must outlive the timeline or be reset; labels = one per chord (symbol + numeral). */
    void setTranscription (const analysis::Transcription* transcription, const theory::Tuning& tuning,
                           std::vector<juce::String> chordLabels, double duration);

    void setPlayhead (double seconds, bool keepVisible);
    void setSelectedChord (int index);
    int getSelectedChord() const noexcept { return selectedChord; }

    /** Text shown while there is no transcription. */
    void setPlaceholder (const juce::String&);

    void setShowChroma (bool);
    void setShowMelody (bool);
    void setShowBass (bool);

    /** Fits the whole recording in the view. */
    void zoomToFit();

    std::function<void (double seconds)> onSeek;
    std::function<void (int chordIndex)> onChordClicked;
    std::function<void (int chordIndex)> onChordDoubleClicked;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    void scrollBarMoved (juce::ScrollBar*, double newRangeStart) override;
    void updateScrollBar();
    void setView (double start, double pixelsPerSecond);

    float timeToX (double seconds) const noexcept;
    double xToTime (float x) const noexcept;
    float noteToY (double note) const noexcept;

    int chordAt (juce::Point<float>) const;
    juce::String describeAt (juce::Point<float>) const;

    juce::Rectangle<int> rulerArea, chordArea, chromaArea, rollArea, gutterArea;

    const analysis::Transcription* tr = nullptr;
    theory::Tuning tuning;
    std::vector<juce::String> labels;
    double duration = 0.0;
    int lowNote = 0, highNote = 0;

    double viewStart = 0.0, pps = 60.0; // pixels per second
    double playhead = 0.0;
    int selectedChord = -1;
    bool showChroma = true, showMelody = true, showBass = true;

    juce::Point<float> downPos;
    double downViewStart = 0.0;
    bool dragging = false;
    juce::String hoverText, placeholder;

    juce::ScrollBar scrollBar { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalysisTimeline)
};

} // namespace mbox::audio
