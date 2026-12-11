#pragma once

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include <mbox/theory/Theory.h>

#include <functional>
#include <string>
#include <vector>

namespace mbox
{

/**
    One chord of the user's progression: written by the tonal map, read by the
    notation / tablature view, highlighted by the instrument view...
*/
struct ProgressionChord
{
    theory::Chord chord;
    std::vector<int> notes;   // voicing as note numbers of the current tuning (= MIDI notes in 12-TET), ascending
    std::string degree;       // roman numeral label in the current key: "V7/V", "ii°7", "i6/4" (may be empty)
    std::string symbol;       // chord symbol: "D7", "Bdim7/Ab"... (chord.symbol() if left empty)
    int beats = kDefaultBeats; // duration in quarter-note beats (4 = one bar of 4/4)

    static constexpr int kDefaultBeats = 4;
    static constexpr int kMinBeats = 1, kMaxBeats = 8;

    friend bool operator== (const ProgressionChord& a, const ProgressionChord& b)
    {
        return a.chord == b.chord && a.notes == b.notes && a.degree == b.degree && a.symbol == b.symbol
            && a.beats == b.beats;
    }
};

/**
    Settings of a line generated over the progression by the composition
    widget (a bass line or a counter-melody, see theory::writeLine). Only the
    settings are stored: the notes are rewritten whenever the progression,
    the key or the tuning change, so the line always fits the chords.
*/
struct GeneratedLineSettings
{
    bool enabled = false;
    bool written = false; // true: the notes written by hand (AppState::getWrittenLine) instead of a generated line
    theory::LineRhythm rhythm = theory::LineRhythm::perChord;
    int variant = 0; // 0 = the best line, others = alternatives

    friend bool operator== (const GeneratedLineSettings&, const GeneratedLineSettings&) = default;
};

/**
    A note written by hand on the melody or the bass staff of the composition.
    It belongs to a chord of the progression, so it follows the chord when
    chords are inserted, moved or deleted. Times are in eighth notes (ticks)
    from the start of that chord; a note never lasts past its chord.
*/
struct WrittenNote
{
    int note = 60;      // note number of the current tuning (MIDI in 12-TET)
    int chordIndex = 0;
    int start = 0;      // ticks from the start of the chord
    int length = 2;     // ticks

    static constexpr int kTicksPerBeat = 2;

    int end() const noexcept { return start + length; }

    friend bool operator== (const WrittenNote&, const WrittenNote&) = default;
};

/** The two lines that can be written by hand on the composition. */
enum class WrittenVoice
{
    melody, // above the chords (the staff of the counter-melody)
    bass    // under the chords (the staff of the bass line)
};

/**
    State shared by every widget of the editor. It lives in the processor (so
    it survives closing the editor and is saved with the project) and is only
    touched from the message thread.

    Four pieces:
      - tuning:       current Tuning (12-TET by default). Every note number and
                      pitch class below is expressed in it.
      - key:          current key as a theory::Scale (tonic + scale type).
      - progression:  ordered list of ProgressionChord + a selected index.
      - active notes: notes currently sounding = notes held on the MIDI input
                      (set by the editor) + notes toggled by hand in widgets.

    Widgets listen with AppState::Listener; `changes` is a mask of Change bits
    so a widget can ignore what it does not display.
*/
class AppState
{
public:
    enum Change
    {
        tuningChanged      = 1 << 0,
        keyChanged         = 1 << 1,
        progressionChanged = 1 << 2,  // chords added / removed / edited
        selectionChanged   = 1 << 3,  // selected progression index
        activeNotesChanged = 1 << 4,  // held or manual notes
        notationChanged    = 1 << 5,  // note naming (C D E / Do Re Mi): every label must be rebuilt
        linesChanged       = 1 << 6,  // bass line / melody: generated line settings or notes written by hand
        melodyChanged      = 1 << 7,  // melody of the harmonisation tab
        tensionChanged     = 1 << 8,  // target tension curve or its settings
        formChanged        = 1 << 9,  // sections of the form (A, B, pont...) or the phrase length
        allChanged         = 0xffff
    };

    struct Listener
    {
        virtual ~Listener() = default;
        virtual void appStateChanged (AppState& state, int changes) = 0;
    };

    AppState();

    void addListener (Listener* l)    { listeners.add (l); }
    void removeListener (Listener* l) { listeners.remove (l); }

    // -- Tuning --------------------------------------------------------------

    const theory::Tuning& getTuning() const noexcept { return tuning; }
    int getDivisions() const noexcept { return tuning.divisions(); }

    /**
        Changes the tuning. The key, the progression and the active notes are
        converted to the closest pitches of the new tuning.
    */
    void setTuning (theory::Tuning newTuning);

    // -- Key -----------------------------------------------------------------

    const theory::Scale& getKey() const noexcept { return key; }

    /** Sets the key; the tonic is converted to the current tuning if needed. */
    void setKey (theory::PitchClass tonic, const theory::ScaleType& type);
    void setKey (const theory::Scale& newKey) { setKey (newKey.tonic(), newKey.type()); }

    // -- Progression ---------------------------------------------------------

    const std::vector<ProgressionChord>& getProgression() const noexcept { return progression; }

    /** Adds a chord at the end and returns its index. Empty notes -> root-position voicing around middle C. */
    int appendChord (ProgressionChord chord);
    void insertChord (int index, ProgressionChord chord);
    void replaceChord (int index, ProgressionChord chord);
    void removeChord (int index);
    void moveChord (int fromIndex, int toIndex);

    /**
        Replaces chords first..last (inclusive) by `chords` (a reharmonisation),
        in one change. Notes written by hand over the replaced chords keep their
        place in time and move to the new chord sounding under them (a note held
        across two new chords is split). A selection inside the range moves to
        the first new chord.
    */
    void replaceChords (int first, int last, std::vector<ProgressionChord> chords);
    void clearProgression();

    /** Index of the selected chord, -1 if none. */
    int getSelectedChordIndex() const noexcept { return selectedIndex; }
    void setSelectedChordIndex (int index);
    const ProgressionChord* getSelectedChord() const noexcept;

    // -- Melody ----------------------------------------------------------------

    /** Melody to harmonise (harmonisation tab): notes of the current tuning, sorted by start. */
    const std::vector<theory::MelodyNote>& getMelody() const noexcept { return melody; }
    void setMelody (std::vector<theory::MelodyNote> notes);
    // -- Generated lines -------------------------------------------------------

    const GeneratedLineSettings& getBassLine() const noexcept    { return bassLine; }
    const GeneratedLineSettings& getCounterLine() const noexcept { return counterLine; }
    void setBassLine (GeneratedLineSettings settings);
    void setCounterLine (GeneratedLineSettings settings);

    // -- Lines written by hand ------------------------------------------------

    /** Notes written by hand on the melody / bass staff, sorted by chord then start, never overlapping. */
    const std::vector<WrittenNote>& getWrittenLine (WrittenVoice voice) const noexcept
    {
        return voice == WrittenVoice::bass ? writtenBass : writtenMelody;
    }

    /**
        Replaces a written line. The notes are cleaned up first: notes of a
        chord that does not exist are dropped, notes are cut at the end of
        their chord and where the next note starts. Listeners get linesChanged.
    */
    void setWrittenLine (WrittenVoice voice, std::vector<WrittenNote> notes);

    // -- Tension curve ----------------------------------------------------------

    /** Target tension drawn on the composition (one value 0..1 per beat, empty = none). */
    const theory::TensionCurve& getTensionCurve() const noexcept { return tensionCurve; }
    void setTensionCurve (theory::TensionCurve curve);

    /** Share of roughness in the measured tension (0 = tonal function only, 1 = roughness only). */
    double getTensionSensoryWeight() const noexcept { return tensionSensoryWeight; }
    void setTensionSensoryWeight (double weight);

    // -- Form ------------------------------------------------------------------

    /**
        Sections of the piece (theory::FormSection), sorted by first chord.
        They follow the chords: a chord inserted at the start of a section
        joins the section before it, a removed first chord hands the start to
        the next chord, moving a chord keeps the boundaries in place.
    */
    const std::vector<theory::FormSection>& getSections() const noexcept { return sections; }
    void setSections (std::vector<theory::FormSection> newSections);

    /** Expected phrase length in bars (4 or 8), for the analysis of the phrases. */
    int getPhraseBars() const noexcept { return phraseBars; }
    void setPhraseBars (int bars);

    // -- Note naming -----------------------------------------------------------

    /** English (C D E...) or solfege (Do Re Mi...) names, used by every widget (process-wide, see theory::NoteNaming). */
    theory::NoteNaming getNoteNaming() const noexcept { return theory::noteNaming(); }

    /** Switches the naming: stored chord symbols are converted and listeners get notationChanged. */
    void setNoteNaming (theory::NoteNaming naming);

    // -- Active notes --------------------------------------------------------

    /** Notes held on the MIDI input, already converted to the current tuning. */
    const std::vector<int>& getHeldNotes() const noexcept { return heldNotes; }

    /** Called by the editor with the raw 12-TET MIDI notes held on the input. */
    void setHeldMidiNotes (const std::vector<int>& midiNotes);

    /** Notes toggled by hand in a widget (click on a key, a fret...). */
    const std::vector<int>& getManualNotes() const noexcept { return manualNotes; }
    void setManualNotes (std::vector<int> notes);
    void toggleManualNote (int note);
    void clearManualNotes();

    /** Held + manual notes, ascending, without duplicates. */
    std::vector<int> getActiveNotes() const;
    theory::PitchClassSet getActivePitchClasses() const;

    /** Readings of the active notes, the one rooted on the lowest note first (empty if none). */
    std::vector<theory::Chord> getRecognisedChords() const;

    /** Best-effort name of the active notes, even when no chord is recognised (empty if none). */
    std::string describeActiveChord() const;

    // -- Persistence ---------------------------------------------------------

    juce::ValueTree toValueTree() const;
    void restoreFromValueTree (const juce::ValueTree& tree);

private:
    void notify (int changes);
    ProgressionChord normalised (ProgressionChord c) const;
    std::vector<WrittenNote> cleanedUp (std::vector<WrittenNote> notes) const;
    void cleanUpWrittenLines();
    void remapWrittenLines (const std::function<int (int)>& newChordIndex);
    bool remapSections (const std::function<int (int)>& newFirstChord); // true if they changed

    theory::Tuning tuning;
    theory::Scale key;
    std::vector<ProgressionChord> progression;
    int selectedIndex = -1;
    GeneratedLineSettings bassLine, counterLine;
    std::vector<WrittenNote> writtenMelody, writtenBass;
    std::vector<int> heldNotes, manualNotes;
    std::vector<theory::MelodyNote> melody;
    theory::TensionCurve tensionCurve;
    double tensionSensoryWeight = 0.5;
    std::vector<theory::FormSection> sections;
    int phraseBars = 4;

    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppState)
};

} // namespace mbox
