#pragma once

#include "ScoreModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/instrument/GuitarVoicing.h>
#include <mbox/theory/Theory.h>

#include <functional>
#include <optional>

namespace mbox::composition
{

/**
    Engraves a chord sequence: grand staff (one chord per slot, written with
    the note value of its duration, chord symbols above and roman numerals
    below, optionally with the functional analysis under them: key changes,
    cadences and ii-V-I brackets) and an optional guitar tablature underneath. Bar lines fall every
    4 beats (4/4). The component sizes its own width to the content.

    Generated lines get staves of their own, in colour: the counter-melody a
    treble staff above the grand staff, the bass line a bass staff under it.
    A slot widens when a line has several notes in it.
*/
class ScoreComponent final : public juce::Component
{
public:
    ScoreComponent();

    void setInput (const ScoreInput& input);
    void setShowTablature (bool shouldShow);
    void setTuning (const instrument::TuningPreset& preset);

    /** true: re-voice the chords with smooth voice leading; false: write the progression's own voicings. */
    void setVoiceLeading (bool shouldVoiceLead);

    void setSelectedIndex (int index);

    /**
        A voice-leading issue drawn on the staff: a ring around each involved
        note of chord `chord` and, for a transition, of chord `chord + 1`,
        joined by a line. Voices are numbered from the bass (0) up.
    */
    struct IssueMark
    {
        int chord = 0;
        bool transition = true;
        std::vector<int> voices;
        juce::Colour colour;
        bool emphasised = false;
    };

    void setIssueMarks (std::vector<IssueMark> marks);

    /** The notes written for each chord as MIDI notes, ascending (with voice leading on, the voicer's). */
    std::vector<std::vector<int>> writtenNotes() const;

    /** Staff space in pixels (distance between two staff lines). */
    void setStaffSpace (float pixels);

    /** Height needed for the current settings, at the current staff space. */
    int preferredHeight() const;
    int preferredWidth() const;

    /** Called when the user clicks a bar (index into the sequence). */
    std::function<void (int)> onChordClicked;

    /** Called on a right click on a chord (instead of onChordClicked), to show its context menu. */
    std::function<void (int)> onChordMenuRequested;

    /** Called when Delete / Backspace is pressed while a chord is selected. */
    std::function<void (int)> onDeleteRequested;

    /** Called when 1-4 or 8 is pressed while a chord is selected: new duration in beats. */
    std::function<void (int index, int beats)> onBeatsRequested;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    struct EngravedLineNote
    {
        theory::SpelledNote note;
        int beat = 0, beats = 4;
        bool chordTone = true;
    };

    struct EngravedChord
    {
        std::vector<theory::SpelledPitchClass> tones;
        std::vector<theory::SpelledNote> trebleNotes, bassNotes;
        std::optional<instrument::GuitarVoicing> fingering;
        juce::String symbol;
        juce::String roman;
        juce::Colour romanColour;  // transparent: default
        juce::String analysisNote;
        std::vector<EngravedLineNote> counterNotes, bassLineNotes;
        int beats = 4;
        float x = 0.0f, width = 0.0f; // slot, in staff spaces from the first bar
        bool barLineAfter = false;    // a bar line closes this slot (every 4 beats, and at the end)
    };

    struct Metrics
    {
        float sp, systemTop, counterTop, trebleTop, bassTop, bassLineTop, systemBottom, romanBaseline, noteBaseline, bracketTop, bracketRowHeight, tabTop, tabLineGap, height;
        bool hasCounter, hasBassLine;
        float staffLeft, clefX, keySigX, firstBarX, right;

        float slotX (const EngravedChord& e) const noexcept     { return firstBarX + e.x * sp; }
        float slotWidth (const EngravedChord& e) const noexcept { return e.width * sp; }
    };

    void rebuild();
    Metrics metrics() const;
    int barAt (juce::Point<float> p) const;

    void drawStaffLines (juce::Graphics&, const Metrics&, float top, int numLines, float gap) const;
    void drawKeySignature (juce::Graphics&, const Metrics&, float staffBottom, int stepOffset) const;
    void drawNotes (juce::Graphics&, const Metrics&, float x, float staffBottom, int bottomLineIndex,
                    const std::vector<theory::SpelledNote>& notes, int beats, juce::Colour ink) const;
    void drawLine (juce::Graphics&, const Metrics&, const EngravedChord&, bool counter) const;
    void rebuildFretboard();
    void drawTablature (juce::Graphics&, const Metrics&) const;
    void drawBrackets (juce::Graphics&, const Metrics&) const;
    std::optional<juce::Point<float>> noteCentre (const Metrics&, int chord, int voice) const;
    void drawIssueMarks (juce::Graphics&, const Metrics&) const;

    ScoreInput input;
    const instrument::TuningPreset* tuningPreset = nullptr;
    bool voiceLeading = false;
    std::vector<EngravedChord> engraved;
    std::vector<int> bracketRows; // row of each input.brackets entry (overlapping brackets stack)
    int numBracketRows = 0;
    std::vector<IssueMark> issueMarks;
    float contentWidth = 0.0f; // sum of the slot widths, in staff spaces
    instrument::Fretboard fretboard;
    bool showTab = true;
    float staffSpace = 9.0f;
    int hoveredBar = -1;
    int selectedBar = -1;
};

} // namespace mbox::composition
