#pragma once

#include "ScoreModel.h"

#include <juce_gui_basics/juce_gui_basics.h>

#include <mbox/instrument/ChordFretting.h>
#include <mbox/theory/Theory.h>

#include <array>
#include <functional>
#include <optional>

namespace mbox::composition
{

/**
    Engraves a chord sequence: grand staff (one chord per slot, written with
    the note value of its duration, chord symbols above and roman numerals
    below, optionally with the functional analysis under them: key changes,
    cadences and ii-V-I brackets) and an optional guitar tablature underneath. The time signature
    is written after the key signature and sets the bar lines, which can fall inside a chord: a
    duration that no single value writes (or that crosses a bar line) is written as tied notes.
    The component sizes its own width to the content.

    The form of the piece is drawn above the system: a coloured rehearsal
    mark at the start of each section with a line over the section, double
    bar lines between sections, repeat signs around a repeated section, and
    the phrases as brackets with their length and cadence.

    The melody (or counter-melody) and the bass line get staves of their own,
    in colour: a treble staff above the grand staff, a bass staff under it.
    A slot widens when a line has several notes in it. Notes go from the
    whole note to the sixteenth note, triplets under a "3"; ties join the
    notes held over a bar line or a chord change; silences of a line are
    written as rests.

    The line staves can be edited with the mouse: a click on an empty place
    asks to add a note there (onLineNoteAdded, pitch from the height, in the
    key), a click on a note selects it and a vertical drag moves it by steps
    of the scale (onLineNotePitch); keys pressed while a note is selected go
    to onLineNoteKey. A ghost note shows where a click would write.
*/
class ScoreComponent final : public juce::Component
{
public:
    ScoreComponent();

    void setInput (const ScoreInput& input);
    void setShowTablature (bool shouldShow);
    void setTuning (const instrument::TuningPreset& preset);

    // -- What the tablature shows (up to date even when it is hidden) ----------

    const instrument::TuningPreset& getStringTuning() const noexcept { return *tuningPreset; }
    const instrument::Fretboard& getFretboard() const noexcept { return fretboard; }
    /** Shape of a chord, nullptr if it cannot be played on this instrument. */
    const instrument::FrettedChord* shapeOf (int chord) const;
    const instrument::FrettingRequest* frettingOf (int chord) const;
    /** Name written over a chord. */
    juce::String symbolOf (int chord) const;

    /** true: re-voice the chords with smooth voice leading; false: write the progression's own voicings. */
    void setVoiceLeading (bool shouldVoiceLead);

    void setSelectedIndex (int index);

    /**
        A voice-leading issue drawn on the staff: a ring around each involved
        note of chord `chord` and, for a transition, of chord `chord + 1`,
        joined by a line. Voices are numbered from the bass (0) up.
    */
    /** A note on the score: one voice of a chord, or a note of the melody / bass line. */
    struct NoteRef
    {
        enum class Part { chord, melody, bassLine };
        Part part = Part::chord;
        int chord = 0; // Part::chord: the chord
        int index = 0; // Part::chord: voice from the bass (0) up; lines: index into ScoreInput::counterLine / bassLine
    };

    /**
        A voice-leading issue drawn on the staff: each entry of `voices` is
        one voice, given by one note or by the two notes of a motion (rings
        around the notes, joined by a line).
    */
    struct IssueMark
    {
        std::vector<std::vector<NoteRef>> voices;
        juce::Colour colour;
        bool emphasised = false;
    };

    void setIssueMarks (std::vector<IssueMark> marks);

    /**
        A Schenkerian reduction drawn over the score (theory::analyseSchenker):
        the Urlinie's notes get stems up joined by a beam, with their degree
        (^3, ^2, ^1) above; the Bassbrechung's notes stems down joined by a
        beam, with I, V, I under it; linear progressions and the initial
        ascent are slurs under the melody; ornaments are labelled under their
        note ("np", "br"...). Notes of a level above `shownLevel` are faded,
        so the reduction can be read layer by layer. Room is made above and
        under the system for the beams.
    */
    struct Reduction
    {
        struct Note
        {
            NoteRef note;
            int level = 2;      // 0 = background (Ursatz), 1 = middleground, 2 = foreground
            juce::String label; // ornament ("np", "br"...), written under the note
        };
        struct Arc
        {
            NoteRef from, to;
            juce::String label;
        };

        std::vector<Note> notes;
        std::vector<NoteRef> upperBeam;           // Urlinie, from the head tone down
        std::vector<juce::String> upperLabels;    // degree of each ("3", "2", "1"), a caret is drawn over it
        bool interrupted = false;                 // the line stops on ^2: "||" after it
        std::vector<NoteRef> lowerBeam;           // Bassbrechung
        std::vector<juce::String> lowerLabels;    // "I", "V", "I"
        std::vector<Arc> arcs;                    // linear progressions, initial ascent
        int shownLevel = 2;                       // notes of a higher level are faded
    };

    void setReduction (std::optional<Reduction> reduction);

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

    // -- Melody / bass line editing (`bass` false: the melody staff) ----------

    /** A click on an empty place of a line staff: write a note at `tick` (eighths) of `chord`, 12-TET MIDI pitch. */
    std::function<void (bool bass, int chord, int tick, int midi)> onLineNoteAdded;

    /** A click on a note of a line (index into the input line). */
    std::function<void (bool bass, int index)> onLineNoteClicked;

    /** A note dragged to another pitch: `done` false while dragging (to hear it), true on release. */
    std::function<void (bool bass, int index, int midi, bool done)> onLineNotePitch;

    /** Right click on a line staff: on a note (index >= 0) or on an empty place (index -1, at chord / tick). */
    std::function<void (bool bass, int index, int chord, int tick)> onLineMenuRequested;

    /** A key pressed while a line note is selected; returns true if used. */
    std::function<bool (bool bass, int index, const juce::KeyPress&)> onLineNoteKey;

    /** Clicks on a line staff land on multiples of this many ticks (6: eighths; 4: eighth triplets...). */
    void setGrid (int ticks);

    /** Selected note of a line (drawn highlighted), index -1 for none. */
    void setSelectedLineNote (bool bass, int index);

    /**
        Selected notes `first` to `last` of a line (a motif), `index` being the
        one the keys go to; index -1 for none.
    */
    void setSelectedLineRange (bool bass, int index, int first, int last);

    /** Shift + click on a note of a line: extend the selection to it (instead of onLineNoteClicked). */
    std::function<void (bool bass, int index)> onLineNoteShiftClicked;

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    struct EngravedLineNote
    {
        theory::SpelledNote note;
        int start = 0, length = 12; // ticks
        bool chordTone = true;
        bool tie = false;           // tied to the next note of the line
        int inputIndex = 0;         // index in the input line
        std::vector<theory::NoteValue> pieces; // the values it is written with, tied (cut at bar lines)
    };

    struct EngravedChord
    {
        std::vector<theory::SpelledPitchClass> tones;
        std::vector<theory::SpelledNote> trebleNotes, bassNotes;
        std::optional<instrument::FrettedChord> shape; // on the tablature
        juce::String symbol;
        juce::String roman;
        juce::Colour romanColour;  // transparent: default
        juce::String analysisNote;
        std::vector<EngravedLineNote> counterNotes, bassLineNotes;
        theory::ChordGesture gesture = theory::ChordGesture::together;
        int ticks = 48;
        int startTick = 0;            // from the start of the piece
        std::vector<theory::NoteValue> pieces; // the values the chord is written with, tied
        std::vector<int> innerBars;   // bar lines inside the slot, in ticks from its start
        float x = 0.0f, width = 0.0f; // slot, in staff spaces from the first bar
        bool barLineAfter = false;    // a bar line closes this slot (at the end of a bar, and at the end)
    };

    /** A symbol of the played rhythm, on the treble (0) or bass (1) staff. */
    struct EngravedSymbol
    {
        theory::StaffSymbol symbol;
        std::vector<theory::SpelledNote> notes;
        std::vector<bool> accidentals; // which notes show theirs (once in a bar)
        bool shifted = false;          // moved right of the other voice, whose heads it would hide
    };
    struct EngravedStaff
    {
        std::vector<EngravedSymbol> symbols;
        std::vector<theory::StaffRest> rests;
    };

    /** How drawNotes departs from the default of a chord alone. */
    struct NoteStyle
    {
        const std::vector<bool>* accidentals = nullptr; // which notes show theirs
        std::optional<bool> stemUp;
        std::optional<float> stemEnd; // under a beam: where the stem ends, without flags
    };

    struct Metrics
    {
        float sp, sectionTop, phraseTop, systemTop, counterTop, trebleTop, bassTop, bassLineTop, systemBottom, romanBaseline, noteBaseline, bracketTop, bracketRowHeight, tabTop, tabLineGap, height;
        bool hasCounter, hasBassLine;
        float staffLeft, clefX, keySigX, timeSigX, firstBarX, right;

        float slotX (const EngravedChord& e) const noexcept     { return firstBarX + e.x * sp; }
        float slotWidth (const EngravedChord& e) const noexcept { return e.width * sp; }
    };

    void rebuild();
    Metrics metrics() const;
    int barAt (juce::Point<float> p) const;

    void drawStaffLines (juce::Graphics&, const Metrics&, float top, int numLines, float gap) const;
    void drawKeySignature (juce::Graphics&, const Metrics&, float staffBottom, int stepOffset) const;
    void drawGesture (juce::Graphics&, const Metrics&, theory::ChordGesture, float x, const std::vector<theory::SpelledNote>& trebleNotes,
                      const std::vector<theory::SpelledNote>& bassNotes, const theory::NoteValue&, float trebleBottom, float bassBottom, juce::Colour ink,
                      std::optional<bool> stemUp = std::nullopt) const;
    void drawPlayedStaff (juce::Graphics&, const Metrics&, const EngravedStaff&, float staffBottom, int bottomLineIndex, juce::Colour ink) const;
    void drawPlayedGestures (juce::Graphics&, const Metrics&, float trebleBottom, float bassBottom, juce::Colour ink) const;
    void writePlayedRhythm();
    void spellPlayedRhythm();
    int slotAt (int tick) const;                    // the chord sounding at a tick of the piece
    float tickX (const Metrics&, int tick) const;   // where it is
    void drawNotes (juce::Graphics&, const Metrics&, float x, float staffBottom, int bottomLineIndex,
                    const std::vector<theory::SpelledNote>& notes, const theory::NoteValue& value, juce::Colour ink,
                    bool accidentals = true, const NoteStyle* style = nullptr) const;
    void drawChordStaff (juce::Graphics&, const Metrics&, const EngravedChord&, float staffBottom, int bottomLineIndex,
                         const std::vector<theory::SpelledNote>& notes, juce::Colour ink) const;
    void drawTie (juce::Graphics&, const Metrics&, float x0, float x1, float y, bool up, juce::Colour ink) const;
    void drawTimeSignature (juce::Graphics&, const Metrics&, float staffBottom) const;
    void drawLineTies (juce::Graphics&, const Metrics&, bool counter) const;
    void drawTuplets (juce::Graphics&, const Metrics&, const EngravedChord&, bool counter) const;
    void drawLine (juce::Graphics&, const Metrics&, const EngravedChord&, bool counter) const;
    void drawRests (juce::Graphics&, const Metrics&, const EngravedChord&, bool counter) const;
    void drawLineGhost (juce::Graphics&, const Metrics&) const;

    // Line staves: geometry and hit testing.
    struct LineHit
    {
        bool bass = false;
        int chord = -1, tick = 0;
        int diatonic = 0;   // staff position under the mouse (diatonic index from C0)
        int noteIndex = -1; // input index of the note under the mouse, -1 if none
    };
    std::optional<LineHit> lineHitAt (juce::Point<float> p) const;
    float lineTickX (const Metrics&, const EngravedChord&, int tick) const;
    int midiForDiatonic (int diatonic) const;
    void rebuildFretboard();
    void drawTablature (juce::Graphics&, const Metrics&) const;
    void drawBrackets (juce::Graphics&, const Metrics&) const;
    void drawForm (juce::Graphics&, const Metrics&) const;
    void drawSectionBarLines (juce::Graphics&, const Metrics&) const;
    std::optional<juce::Point<float>> noteCentre (const Metrics&, const NoteRef&) const;
    void drawIssueMarks (juce::Graphics&, const Metrics&) const;
    void drawReduction (juce::Graphics&, const Metrics&) const;
    float reductionAlpha (const NoteRef&) const;

    ScoreInput input;
    const instrument::TuningPreset* tuningPreset = nullptr;
    bool voiceLeading = false;
    std::vector<EngravedChord> engraved;
    std::optional<std::array<EngravedStaff, 2>> played; // the rhythm of the grand staff, treble then bass; none: held chords
    std::vector<int> bracketRows; // row of each input.brackets entry (overlapping brackets stack)
    int numBracketRows = 0;
    std::vector<IssueMark> issueMarks;
    std::optional<Reduction> reduction;
    float contentWidth = 0.0f; // sum of the slot widths, in staff spaces
    instrument::Fretboard fretboard;
    bool showTab = true;
    float staffSpace = 9.0f;
    int grid = 6;
    int hoveredBar = -1;
    int selectedBar = -1;

    std::optional<LineHit> ghost;                 // empty place of a line staff under the mouse
    bool selectedLineBass = false;
    int selectedLineIndex = -1;
    int selectedLineFirst = -1, selectedLineLast = -1; // a selected motif (several notes)
    struct LineDrag { bool bass; int index; int startDiatonic; int diatonic; float startY; };
    std::optional<LineDrag> drag;
};

} // namespace mbox::composition
