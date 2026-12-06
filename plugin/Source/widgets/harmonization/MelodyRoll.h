#pragma once

#include <mbox/theory/Reharmonization.h>
#include <mbox/theory/Tuning.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace mbox::harmonization
{

/**
    Piano roll of the melody to harmonise, with the chords of the chosen
    harmonisation in a lane underneath.

    - Click in the grid: writes a note there (the melody is monophonic, the
      note replaces what it overlaps); drag a note to move it; click a note
      without moving it to delete it; right-click a note for its duration.
    - Click a key of the keyboard on the left: appends that note at the end.
    - Chord lane: click a chord for the next alternative, right-click for the
      list of alternatives.
    - Mouse wheel: scroll the pitches; Shift + wheel: scroll in time;
      Ctrl + wheel: zoom in time.

    Melody notes are coloured by how they sit on the chord above them: chord
    tone (blue), foreign note (red). Chord tones of each chord are tinted in
    the background.
*/
class MelodyRoll final : public juce::Component
{
public:
    MelodyRoll();

    void setTuning (const theory::Tuning& t);
    void setMelody (const std::vector<theory::MelodyNote>& notes);
    void setChords (const std::vector<theory::HarmonizedChord>& chords);
    void setNoteBeats (double beats) noexcept { noteBeats = beats; }
    void setPlayhead (double beat);

    /** Shows the end of the melody (after a note was appended). */
    void scrollToEnd();

    std::function<void (std::vector<theory::MelodyNote>)> onMelodyEdited;
    std::function<void (int note)> onKeyClicked;      // keyboard column
    std::function<void (int note)> onNotePreview;     // a note written / moved in the grid
    std::function<void (int chordIndex)> onChordClicked;
    std::function<void (int chordIndex)> onChordMenuRequested;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static constexpr int kKeyboardWidth = 46, kRulerHeight = 18, kChordLaneHeight = 44;

private:
    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> chordLaneArea() const;
    juce::Rectangle<int> keyboardArea() const;

    double rowHeight() const;
    float yOfNote (int note) const;
    int noteAtY (float y) const;
    float xOfBeat (double beat) const;
    double beatAtX (float x) const;
    double snap (double beat) const;

    int noteIndexAt (juce::Point<float>) const;
    int chordIndexAt (juce::Point<float>) const;
    bool isNatural (int note) const;
    juce::Colour colourForNote (const theory::MelodyNote&) const;

    void fitPitchRange();
    void clampScroll();
    void showNoteMenu (int index);
    void edit (std::vector<theory::MelodyNote> notes);

    /** Writes `note` into `notes`, removing / trimming what it overlaps. */
    static void insertMonophonic (std::vector<theory::MelodyNote>& notes, theory::MelodyNote note);

    theory::Tuning tuning;
    std::vector<theory::MelodyNote> melody;
    std::vector<theory::HarmonizedChord> chords;
    double noteBeats = 1.0;
    double playhead = -1.0;

    // View
    double beatWidth = 44.0;   // pixels per beat
    double scrollBeats = 0.0;  // first visible beat
    double topNote = 84.0;     // note number at the top of the grid (fractional while scrolling)
    bool rangeFitted = false;
    int lastGridHeight = 0;

    // Mouse
    int dragIndex = -1;
    bool dragged = false;
    theory::MelodyNote dragOrigin;
    juce::Point<float> dragStart;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MelodyRoll)
};

} // namespace mbox::harmonization
