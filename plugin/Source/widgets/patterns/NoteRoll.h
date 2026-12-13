#pragma once

#include <mbox/theory/Chord.h>
#include <mbox/theory/Meter.h>
#include <mbox/theory/MotifVariations.h>
#include <mbox/theory/Scale.h>
#include <mbox/theory/Tuning.h>

#include <juce_gui_basics/juce_gui_basics.h>

#include <functional>
#include <vector>

namespace mbox::patterns
{

/** A chord shown in the lane under a NoteRoll, in absolute ticks. */
struct RollChord
{
    int start = 0, end = 0;
    juce::String symbol, degree;
    theory::Chord chord;
};

/**
    Piano roll of one monophonic line, in ticks (theory::kTicksPerQuarter per
    quarter note), in the style of the harmonisation roll: keyboard on the
    left, bar numbers on top, the chords in a lane underneath (optional),
    chord tones of each chord tinted, notes of the key on lighter rows.
    Works in any tuning (one row per step).

    Mouse:
    - click in the grid: writes a note (the line is monophonic: the new note
      replaces what it overlaps); drag in the empty grid: selects the notes
      in the rectangle (Shift adds to the selection);
    - drag a note: moves it with the other selected notes; drag its right
      edge: changes its length; click it without moving: deletes it;
      Shift + click: adds it to / removes it from the selection;
    - right-click: menu of the note or of the selection (owner items first);
    - while a paste preview is set: the pasted notes follow the mouse, a click
      pastes them there, right-click or Escape cancels;
    - wheel: pitches; Shift + wheel: time; Ctrl + wheel: zoom.

    Keys: Delete removes the selection, Ctrl+A selects all, up / down move it
    by a degree of the key (Shift: a step of the tuning, Ctrl: an octave).
*/
class NoteRoll final : public juce::Component
{
public:
    NoteRoll();

    void setTuning (const theory::Tuning&);
    void setKey (const theory::Scale&);
    void setMeter (int barTicks, int beatTicks);

    /** The notes of the line (absolute ticks, sorted). Keeps the selection when it still fits. */
    void setNotes (const theory::Motif&);
    const theory::Motif& getNotes() const noexcept { return notes; }

    /** Notes of the other line, drawn in grey under the notes. */
    void setGhostNotes (const theory::Motif&);

    void setChords (std::vector<RollChord>);
    void setShowsChordLane (bool);

    /** End of the room for notes (end of the progression, length of a pattern): hatched after it. 0 = no end. */
    void setLimit (int endTick);

    /** Length of the notes written by a click, and the grid notes snap to. */
    void setNoteLength (int ticks);

    /** Colour of the notes when there is no chord under them (pattern editor). */
    void setNoteColour (juce::Colour c) { noteColour = c; repaint(); }

    void setEmptyText (const juce::String& text) { emptyText = text; repaint(); }
    void setPlayhead (int tick);

    /** Shows the bar / beat from `tick` (scrolls if needed). */
    void scrollToTick (int tick);

    /** Centres the pitches on the notes (or around middle C). */
    void fitPitchRange();

    /** Paste mode: the notes the callback returns for a place (tick, note under the mouse) follow the mouse. nullptr ends it. */
    void setPastePreview (std::function<theory::Motif (int tick, int note)>);
    bool isPasting() const noexcept { return pastePreview != nullptr; }

    // Selection (indices into getNotes())
    const std::vector<int>& getSelection() const noexcept { return selection; }
    void setSelection (std::vector<int>);
    void selectAll();
    theory::Motif selectedNotes() const;

    std::function<void (theory::Motif)> onEdited;          // the whole line after an edit
    std::function<void (int note)> onNotePreview;          // a note written / moved / clicked on the keyboard
    std::function<void (int tick, int note)> onPaste;      // click in paste mode
    std::function<void()> onPasteCancelled;
    std::function<void()> onSelectionChanged;
    /** Right-click in the grid: the owner adds its items at the top of the menu (e.g. "Créer un bloc"). */
    std::function<void (juce::PopupMenu&)> onContextMenu;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int kKeyboardWidth = 46, kRulerHeight = 18, kChordLaneHeight = 40;

private:
    enum class DragMode { none, move, resize, select, write };

    juce::Rectangle<int> gridArea() const;
    juce::Rectangle<int> chordLaneArea() const;
    juce::Rectangle<int> keyboardArea() const;

    double rowHeight() const;
    double tickWidth() const { return pixelsPerQuarter / theory::kTicksPerQuarter; }
    float yOfNote (int note) const;
    int noteAtY (float y) const;
    float xOfTick (double tick) const;
    double tickAtX (float x) const;
    int snapTick (double tick) const;
    int snapStep() const;

    int noteIndexAt (juce::Point<float>) const;
    bool onRightEdge (int index, juce::Point<float>) const;
    bool isNatural (int note) const;
    const RollChord* chordAt (int tick) const;
    juce::Colour colourFor (const theory::MotifNote&) const;
    juce::Rectangle<float> noteBounds (const theory::MotifNote&) const;

    void clampScroll();
    void edit (theory::Motif newNotes, const theory::Motif& toSelect = {});
    void deleteSelection();
    void transposeSelection (int direction, const juce::ModifierKeys&);
    void showMenu (int index);
    void updatePastePreview (juce::Point<float>);

    theory::Tuning tuning;
    theory::Scale key { theory::PitchClass (0), theory::scales::major };
    int barTicks = 4 * theory::kTicksPerQuarter, beatTicks = theory::kTicksPerQuarter;
    theory::Motif notes, ghosts;
    std::vector<RollChord> chords;
    bool showChordLane = true;
    int limit = 0;
    int noteLength = theory::kTicksPerQuarter;
    juce::Colour noteColour { 0xff4fc3f7 };
    juce::String emptyText;
    int playhead = -1;
    std::vector<int> selection;

    std::function<theory::Motif (int, int)> pastePreview;
    theory::Motif previewNotes;

    // View
    double pixelsPerQuarter = 34.0;
    double scrollTicks = 0.0;
    double topNote = 84.0;
    bool rangeFitted = false;
    int lastGridHeight = 0;

    // Mouse
    DragMode dragMode = DragMode::none;
    int dragIndex = -1;
    bool dragged = false;
    juce::Point<float> dragStart, dragNow;
    theory::Motif dragOrigin;           // the notes when the drag started
    std::vector<int> dragSelection;     // selection when the drag started
    theory::Motif dragShown;            // the notes as they are drawn during a drag

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NoteRoll)
};

} // namespace mbox::patterns
