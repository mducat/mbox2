#pragma once

#include "../FretboardView.h"
#include "../Toolbar.h"
#include "ChordTextDialog.h"

#include <mbox/instrument/ShapeChord.h>
#include <mbox/notation/TabReader.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace mbox::composition
{

/** The chords of a tablature as chords of the progression, played with their shapes; those without two different notes are skipped. */
std::vector<ProgressionChord> tabProgression (const AppState&, const instrument::Fretboard&, const std::vector<notation::TabChord>&);

/**
    A tablature filled in cell by cell: a line per string (the highest on top),
    a column per chord, with the name of the chord above and its duration below.

    A click selects a cell, the digits write the fret, x (or Delete) mutes the
    string, the arrows move, Enter adds a chord after the selected one. A click
    on a name plays the chord, on a duration opens the list of durations.
*/
class TabGrid final : public juce::Component,
                      public juce::SettableTooltipClient
{
public:
    TabGrid();

    void setBoard (const instrument::Fretboard&, std::vector<std::string> stringNames);
    void setMeter (const theory::TimeSignature&);

    /** `names`: the chord read from each column, empty when it is not one yet. */
    void setContent (const std::vector<notation::TabChord>*, std::vector<juce::String> names);

    int getSelectedChord() const noexcept { return selectedChord; }
    int getSelectedString() const noexcept { return selectedString; }
    /** Selects a cell; the string of the last selection is kept without `string`. */
    void select (int chord, std::optional<int> string = std::nullopt);

    int idealWidth() const;
    int idealHeight() const;
    juce::Rectangle<int> columnBounds (int chord) const;

    std::function<void()> onSelectionChanged;
    std::function<void (int chord, int string, int fret)> onFretTyped; // -1 = muted
    std::function<void (int chord)> onAddAfter;
    std::function<void (int chord)> onPlay;
    std::function<void (int chord, juce::Rectangle<int> area)> onDuration; // area in this component

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }

private:
    static constexpr int kMargin = 34, kColumn = 58, kHeader = 22, kRow = 21, kFooter = 20;

    int numChords() const { return chords == nullptr ? 0 : static_cast<int> (chords->size()); }
    int rowOf (int string) const { return board.numStrings() - 1 - string; }

    instrument::Fretboard board = instrument::Fretboard::fromPreset (instrument::stringTunings::guitarStandard);
    std::vector<std::string> strings;
    theory::TimeSignature meter;
    const std::vector<notation::TabChord>* chords = nullptr;
    std::vector<juce::String> names;
    int selectedChord = 0, selectedString = 0;
    bool typing = false; // the next digit completes the number of the selected cell

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TabGrid)
};

/**
    "Tablature", in the window of "Saisir…": chords written as on the guitar
    (or the bass, the ukulele...), in the current temperament, with three views
    of the same tablature that follow each other:
      - the cells of each chord (TabGrid);
      - the neck, where a click puts a finger of the selected chord;
      - the text (notation::parseTab), typed or pasted from the web.
    The chords are named live (instrument::chordOfShape), and inserted with the
    notes and the shapes as written.
*/
class TabEntryPane final : public juce::Component
{
public:
    /** What is kept from one opening of the window to the next. */
    struct Session
    {
        juce::String text;
        const instrument::TuningPreset* tuning = &instrument::stringTunings::guitarStandard;
        ChordTextPlacement placement = ChordTextPlacement::append;
    };

    /** `soundSource`: a component of the editor, which plays the chords (this window is outside of it). */
    TabEntryPane (AppState&, Session, juce::Component* soundSource);

    /** Called after an insertion, with a summary for the status line. */
    std::function<void (const Session&, const juce::String& summary)> onInserted;

    /** Called before inserting or playing (e.g. to stop the playback). */
    std::function<void()> beforeInsert;

    void resized() override;
    void paint (juce::Graphics&) override;

private:
    void setTuning (const instrument::TuningPreset&);
    void showTuning();
    void readText();
    void chordsEdited();   // from the cells or the neck: rewrites the text
    void refresh();        // names, neck and status
    void setFret (int chord, int string, int fret);
    void addChord (int after, bool copy);
    void removeChord();
    void showDurations (int chord, juce::Rectangle<int> area);
    void play (int first, int last);
    void convertFromSemitones();
    void insert();
    void close();
    std::optional<instrument::ShapeChord> chordAt (int index) const;

    AppState& state;
    juce::Component::SafePointer<juce::Component> soundSource;
    const instrument::TuningPreset* tuning;
    instrument::Fretboard board;
    std::vector<notation::TabChord> chords; // never empty
    std::vector<notation::TabError> errors;
    int loneNotes = 0;
    bool tuningRead = false; // the instrument was changed by the text

    juce::ComboBox tuningBox, placementBox;
    ToolButton addButton, copyButton, removeButton, playButton, playAllButton;
    juce::TextButton convertButton;
    juce::Viewport viewport;
    TabGrid grid;
    FretboardView neck;
    juce::Label help, status;
    juce::TextEditor editor;
    juce::TextButton insertButton, cancelButton;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TabEntryPane)
};

/** The window of "Saisir…": chord symbols or a tablature, a tab for each. */
class ChordEntryTabs final : public juce::TabbedComponent
{
public:
    ChordEntryTabs (std::unique_ptr<ChordTextDialog>, std::unique_ptr<TabEntryPane>, bool showTablature);

    /** Called when another tab is shown. */
    std::function<void (bool tablature)> onTabChanged;

    void currentTabChanged (int index, const juce::String& name) override;

    static juce::Component::SafePointer<juce::DialogWindow> launch (juce::Component& parent, std::unique_ptr<ChordEntryTabs>);

private:
    void fitToTab();
    bool ready = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChordEntryTabs)
};

} // namespace mbox::composition
