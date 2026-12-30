#pragma once

#include "Localisation.h"
#include "TimbreSettings.h"

#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>

#include <mbox/rhythm/Rhythm.h>
#include <mbox/theory/ProjectPlan.h>
#include <mbox/theory/Theory.h>

#include <functional>
#include <map>
#include <memory>
#include <optional>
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
    int ticks = 0;            // duration in ticks (theory::kTicksPerQuarter per quarter note); 0 = one bar of the time signature
    std::vector<int> omitted; // chord tones the user left out (steps above the root, current tuning), to put them back (theory::chordTones)
    std::vector<int> frets;   // shape picked for the tablature (a fret per string from the lowest, -1 = muted), empty = automatic; ignored when it no longer fits (instrument::chosenShapeFits)

    /** How it is played by the accompaniment theory::AccompanimentStyle::written: empty = silent, nullopt = struck once and held. */
    std::optional<std::vector<theory::ChordStroke>> strokes {};

    /** Struck in its own way whatever the accompaniment: rolled, or in a tremolo that replaces its rhythm. */
    theory::ChordGesture gesture = theory::ChordGesture::together;

    static constexpr int kTicksPerQuarter = theory::kTicksPerQuarter;
    static constexpr int kMinTicks = kTicksPerQuarter / 2;  // an eighth note
    static constexpr int kMaxTicks = 12 * kTicksPerQuarter; // two bars of 12/8

    /** Duration in quarter-note beats (1.5 = dotted quarter). */
    double beats() const noexcept { return static_cast<double> (ticks) / kTicksPerQuarter; }

    friend bool operator== (const ProgressionChord& a, const ProgressionChord& b)
    {
        return a.chord == b.chord && a.notes == b.notes && a.degree == b.degree && a.symbol == b.symbol
            && a.ticks == b.ticks && a.omitted == b.omitted && a.frets == b.frets && a.strokes == b.strokes && a.gesture == b.gesture;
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
    chords are inserted, moved or deleted. Times are in ticks
    (theory::kTicksPerQuarter per quarter note, so triplets are whole numbers)
    from the start of that chord; a note never lasts past its chord: a note
    held over the next chord is two notes joined by a tie.
*/
struct WrittenNote
{
    int note = 60;      // note number of the current tuning (MIDI in 12-TET)
    int chordIndex = 0;
    int start = 0;      // ticks from the start of the chord
    int length = 12;    // ticks
    bool tie = false;   // tied to the next note of the line (same pitch, starting where this one ends): heard as one note

    static constexpr int kTicksPerBeat = theory::kTicksPerQuarter; // per quarter note

    int end() const noexcept { return start + length; }

    friend bool operator== (const WrittenNote&, const WrittenNote&) = default;
};

/** How the plugin's playback follows the DAW (see sound::HostPlayback). */
struct HostSync
{
    enum class Source
    {
        off,         // nothing follows the DAW
        composition, // the composition, as its "Play" performs it
        rhythm       // the voices of the "Rythmes" tab, in a loop
    };

    Source source = Source::off;
    double origin = 0.0;              // position of the DAW where the piece starts, in quarter notes
    bool loop = false;                // composition: repeated until the DAW stops
    bool rhythmFollowsChords = true;  // rhythm: laid over the chords of the progression

    friend bool operator== (const HostSync&, const HostSync&) = default;
};

/**
    Adaptive intonation of the composition's playback (theory::ji::adaptProgression):
    every chord is retuned towards pure ratios while it sounds.
*/
struct AdaptiveIntonation
{
    bool enabled = false;
    double amount = 1.0; // 0 = as tuned, 1 = pure
    int primeLimit = 5;  // 5 (pure thirds) or 7 (harmonic sevenths too)
    theory::ji::Anchor anchor = theory::ji::Anchor::steady;

    /** What is heard of it. */
    double heardAmount() const noexcept { return enabled ? amount : 0.0; }

    friend bool operator== (const AdaptiveIntonation&, const AdaptiveIntonation&) = default;
};

/** The two lines that can be written by hand on the composition. */
enum class WrittenVoice
{
    melody, // above the chords (the staff of the counter-melody)
    bass    // under the chords (the staff of the bass line)
};

/**
    What a space of the project holds: the piece as a whole, or one of its
    sections, written apart. Notes and pitch classes are in the project's tuning.
*/
struct SpaceContent
{
    theory::Scale key { theory::PitchClass (0), theory::scales::major };
    theory::TimeSignature timeSignature;
    std::vector<ProgressionChord> progression;
    int selectedIndex = -1;
    GeneratedLineSettings bassLine, counterLine;
    std::vector<WrittenNote> writtenMelody, writtenBass;
    std::vector<theory::MelodyNote> melody;
    theory::TensionCurve tensionCurve;
    double tensionSensoryWeight = 0.5;
    theory::AccompanimentStyle accompaniment = theory::AccompanimentStyle::block;
    std::vector<theory::FormSection> sections;
    int phraseBars = 4;
    rhythm::Section rhythmSection = rhythm::defaultSection();
    theory::NoteNaming naming = theory::noteNaming(); // the chord symbols are written in it
    std::optional<double> tempo {}; // of a section, in quarter notes per minute; nullopt: the project's (always so for the piece)

    int totalTicks() const noexcept;
    /** Length in bars of its own time signature. */
    double bars() const noexcept;
};

/** A section of the project: a small composition of its own ("Couplet", "Idée 3"). */
struct ProjectSection
{
    int id = 0;
    std::string name; // UTF-8
    std::shared_ptr<const SpaceContent> content; // stale while its space is the current one: see AppState::getSpaceContent
};

/**
    The project: its name, the sections written in their own space, and the
    plan that gathers them into the piece (theory::ProjectPlan).
*/
struct Project
{
    std::string name; // UTF-8, empty until it is named
    std::vector<ProjectSection> sections;
    theory::ProjectPlan plan;
    std::shared_ptr<const SpaceContent> piece = std::make_shared<SpaceContent>(); // stale while the piece is the current space
    int currentSpace = 0; // kPiece or the id of a section
    int nextId = 1;       // of a section or a node of the plan
    double tempo = kDefaultTempo; // quarter notes per minute: the piece's, and that of the sections without their own

    static constexpr int kPiece = 0;
    static constexpr double kDefaultTempo = 90.0;

    const ProjectSection* findSection (int id) const noexcept;
};

/**
    State shared by every widget of the editor. It lives in the processor (so
    it survives closing the editor and is saved with the project) and is only
    touched from the message thread.

    It shows one space of the project at a time (see Project): the whole
    piece, or a section written apart. The key, the time signature, the
    progression, the lines, the form... below are those of the current space,
    so every tab works on it; the tuning and the melodic blocks are shared.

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
        meterChanged       = 1 << 9,  // time signature
        accompanimentChanged = 1 << 10, // pattern the progression is played with
        formChanged        = 1 << 11, // sections of the form (A, B, pont...) or the phrase length
        rhythmChanged      = 1 << 12, // rhythm section of the "Rythmes" tab
        exploredChanged    = 1 << 13, // scale opened in the scale explorer from a chord (chord-scale)
        historyChanged     = 1 << 14, // what undo / redo would do (see canUndo)
        patternsChanged    = 1 << 15, // library of melodic blocks (MelodyPatternWidget)
        hostSyncChanged    = 1 << 16, // how the playback follows the DAW
        intonationChanged  = 1 << 17, // adaptive intonation of the playback
        shapesChanged      = 1 << 18, // how the shapes of the tablature are chosen
        projectChanged     = 1 << 19, // name, sections, plan of the piece or current space
        tempoChanged       = 1 << 20, // tempo of the project or of the current section
        allChanged         = 0x1fffff,

        /** Everything a space holds: what changes when another one is opened. */
        spaceChanged       = keyChanged | progressionChanged | selectionChanged | linesChanged | melodyChanged | tensionChanged
                           | meterChanged | accompanimentChanged | formChanged | rhythmChanged | projectChanged
                           | tempoChanged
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

    // -- Project: sections and plan of the piece --------------------------------

    /**
        The sections are linked: the plan places them in the piece (the same
        one as often as wanted), and a section edited in its own space changes
        everywhere it is placed. The other way too: chords or notes edited in
        the piece, over a placed section, are written back to that section
        once the step of the history ends. When two placements of a section
        were given different contents by one action, the second becomes a
        section of its own ("Couplet (variante)").

        The piece keeps its own key, time signature, accompaniment and rhythms
        (taken from the first section placed in an empty piece). A generated
        bass or melody of a section comes as the notes it has in the section.
    */
    const Project& getProject() const noexcept { return project; }

    void setProjectName (const std::string& name);

    int getCurrentSpace() const noexcept { return project.currentSpace; }
    bool isInPiece() const noexcept { return project.currentSpace == Project::kPiece; }

    /** Name of a space: the section's, or "Morceau complet". */
    std::string getSpaceName (int space) const;

    /** What a space holds now, the current one included. */
    std::shared_ptr<const SpaceContent> getSpaceContent (int space) const;

    /** Opens a space (Project::kPiece or a section): every tab shows it. Not a step of the history. */
    void openSpace (int space);

    /** Adds an empty section, in the key and time signature of the current space; returns its id. */
    int addSection (const std::string& name);
    /** Adds a section already written, in the current tuning; returns its id. */
    int addSection (const std::string& name, SpaceContent content);
    void renameSection (int section, const std::string& name);
    /** Copies a section under another name; returns the id of the copy. */
    int duplicateSection (int section);
    /** Deletes a section, and its placements in the piece. */
    void removeSection (int section);
    int countPlacements (int section) const;
    /** A name no section has yet: "Couplet", "Couplet 2"... */
    std::string freeSectionName (const std::string& wanted) const;

    /** Places a section in the piece before plan[beforeIndex] (-1: at the end), at `depth`; returns the id of the node. */
    int placeSection (int section, int beforeIndex = -1, int depth = 0);
    int addPlanGroup (const std::string& name, int beforeIndex = -1, int depth = 0);
    /** An empty passage of the piece: the next chords inserted there belong to it. */
    int addPlanPassage (const std::string& name, int beforeIndex = -1, int depth = 0);
    /** Renames a group or a passage; the section, for a placed section. */
    void renamePlanNode (int node, const std::string& name);
    void movePlanNode (int node, int beforeIndex, int depth);
    /** Copies a node after itself, with what it holds. Placed sections stay linked to their section. */
    void duplicatePlanNode (int node);
    /** Takes a node out of the piece, with what it holds. The sections themselves stay in the project. */
    void removePlanNode (int node);
    /** Removes a group and keeps what it holds. */
    void ungroupPlanNode (int node);
    /** Gives a placement a section of its own, a copy of the one it was linked to. */
    void unlinkPlanNode (int node);
    /**
        Turns a passage into a section, or into one per section of its form:
        parts with the same label and the same notes become one section placed
        several times, and so do repeats.
    */
    void passageToSections (int node);

    // -- Key -----------------------------------------------------------------

    const theory::Scale& getKey() const noexcept { return key; }

    /** Sets the key; the tonic is converted to the current tuning if needed. */
    void setKey (theory::PitchClass tonic, const theory::ScaleType& type);
    void setKey (const theory::Scale& newKey) { setKey (newKey.tonic(), newKey.type()); }

    // -- Time signature --------------------------------------------------------

    const theory::TimeSignature& getTimeSignature() const noexcept { return timeSignature; }

    /**
        Changes the time signature. Chords lasting a whole number of bars keep
        that number of bars (a 4/4 bar becomes a 3/4 bar: the waltz), so their
        notes written by hand are cut if the chord gets shorter. Other chords
        keep their duration. Listeners get meterChanged | progressionChanged.
    */
    void setTimeSignature (theory::TimeSignature meter);

    // -- Tempo -------------------------------------------------------------------

    /**
        Tempos are in quarter notes per minute, whatever the time signature.
        The project has one, heard in the piece and in its sections; a section
        can have its own instead, kept wherever it is placed in the piece.
        Synchronised with the DAW, the DAW's tempo replaces them all.
    */
    double getTempo() const noexcept { return ownTempo.value_or (project.tempo); }

    /** Sets the project's tempo in the piece; in a section, gives the section its own. */
    void setTempo (double quartersPerMinute);

    /** False when the current section has its own tempo. */
    bool followsProjectTempo() const noexcept { return ! ownTempo.has_value(); }

    /** Back to the project's tempo, or a tempo of its own (the one heard now). Nothing to choose in the piece. */
    void setFollowsProjectTempo (bool);

    /** Tempo of every chord of the progression: in the piece, that of the section it belongs to. */
    std::vector<double> chordTempos() const;

    static constexpr double kMinTempo = 10.0, kMaxTempo = 600.0;

    // -- Explored scale ------------------------------------------------------

    /**
        A scale opened in "Modes et gammes" without changing the key: the
        chord-scale of a chord of the composition (G Mixolydian over G7 in C).
        nullopt: the explorer shows the key. Not saved with the project;
        cleared when the tuning changes.
    */
    const std::optional<theory::Scale>& getExploredScale() const noexcept { return exploredScale; }

    /** Where the explored scale comes from: "G7 (V7 -> C)". */
    const std::string& getExploredCaption() const noexcept { return exploredCaption; }

    void setExploredScale (std::optional<theory::Scale> scale, std::string caption = {});

    // -- Progression ---------------------------------------------------------

    const std::vector<ProgressionChord>& getProgression() const noexcept { return progression; }

    /** Adds a chord at the end and returns its index. Empty notes -> root-position voicing around middle C. */
    int appendChord (ProgressionChord chord);
    /** Adds chords at the end, in one change (e.g. a whole imported piece). */
    void appendChords (std::vector<ProgressionChord> chords);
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

    /** Start of every chord in ticks from the beginning, plus the end of the last one (size + 1 values). */
    std::vector<int> chordStartTicks() const;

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
        their chord and where the next note starts, a tie is kept only towards
        a next note of the same pitch starting where the note ends. Listeners
        get linesChanged.
    */
    void setWrittenLine (WrittenVoice voice, std::vector<WrittenNote> notes);

    // -- Tension curve ----------------------------------------------------------

    /** Target tension drawn on the composition (one value 0..1 per beat, empty = none). */
    const theory::TensionCurve& getTensionCurve() const noexcept { return tensionCurve; }
    void setTensionCurve (theory::TensionCurve curve);

    /** Share of roughness in the measured tension (0 = tonal function only, 1 = roughness only). */
    double getTensionSensoryWeight() const noexcept { return tensionSensoryWeight; }
    void setTensionSensoryWeight (double weight);

    // -- Dissonance curve ---------------------------------------------------------

    /**
        Timbres studied in the "Dissonance" tab, saved with the project. Only
        that tab reads them: changing them notifies nobody and is not a step
        of the history (loading a project notifies allChanged).
    */
    const TimbreSettings& getTimbreSettings() const noexcept { return timbreSettings; }
    void setTimbreSettings (TimbreSettings settings) { timbreSettings = std::move (settings); }

    // -- Accompaniment ----------------------------------------------------------

    /** How the composition plays (and exports) its chords: block chords, arpeggios, Alberti bass, strumming... */
    theory::AccompanimentStyle getAccompaniment() const noexcept { return accompaniment; }
    void setAccompaniment (theory::AccompanimentStyle style);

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

    // -- Rhythm section ----------------------------------------------------------

    /**
        Voices of the "Rythmes" tab (meter, tempo, swing, one pattern per voice).
        Fixed notes follow the tuning; the meter always has the composition's
        time signature (setRhythm keeps only its grouping, setTimeSignature
        moves the section to the new signature).
    */
    const rhythm::Section& getRhythm() const noexcept { return rhythmSection; }
    void setRhythm (rhythm::Section section);

    // -- Melodic blocks ----------------------------------------------------------

    /**
        Library of reusable blocks of notes (theory::MelodyPattern), made in the
        "Blocs mélodiques" tab and pasted on the melody or the bass. Their notes
        follow the tuning; saved with the project and part of the history.
    */
    const std::vector<theory::MelodyPattern>& getPatterns() const noexcept { return patterns; }

    /** Replaces the library; `what` names the step for the history ("créer un bloc"). */
    void setPatterns (std::vector<theory::MelodyPattern> newPatterns, const char* what = nullptr);

    // -- Synchronisation with the DAW ----------------------------------------------

    /** What plays along with the DAW. Saved with the project, not part of the undo history. */
    const HostSync& getHostSync() const noexcept { return hostSync; }
    void setHostSync (HostSync settings);

    // -- Adaptive intonation -----------------------------------------------------

    /** Retuning of the chords while they play. Saved with the project, not part of the undo history (a way of listening). */
    const AdaptiveIntonation& getIntonation() const noexcept { return intonation; }
    void setIntonation (AdaptiveIntonation settings);

    // -- Tablature ---------------------------------------------------------------

    /**
        Automatic shapes of the tablature: the closest to the notes on the
        staff (true), or the easiest ones (false). Saved with the project, not
        part of the undo history (a way of reading the piece).
    */
    bool getShapesFollowNotes() const noexcept { return shapesFollowNotes; }
    void setShapesFollowNotes (bool);

    // -- Note naming -----------------------------------------------------------

    /** English (C D E...) or solfege (Do Re Mi...) names, used by every widget (process-wide, see theory::NoteNaming). */
    theory::NoteNaming getNoteNaming() const noexcept { return theory::noteNaming(); }

    /** Switches the naming: stored chord symbols are converted and listeners get notationChanged. */
    void setNoteNaming (theory::NoteNaming naming);
    /** After a change of language: "Ré" is "Re" in Spanish. The projects saved keep the French spelling. */
    void respellSolfege();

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

    // -- Undo / redo -------------------------------------------------------------

    /**
        Every change to the piece (tuning, key, time signature, tempo, chords, lines
        written by hand, melody, tension curve, accompaniment, form, rhythms)
        can be undone, whichever tab made it. The selected chord, the notes
        played and the note naming are not part of the history.

        Changes made together form one step: the changes of one action, and
        every change made while a gesture lasts (isGestureInProgress, e.g. a
        mouse button held during a drag) or in a quick burst (the mouse wheel
        on a slider). Listeners get historyChanged when canUndo / canRedo or
        the descriptions change.
    */
    bool canUndo() const noexcept { return ! undoSteps.empty(); }
    bool canRedo() const noexcept { return ! redoSteps.empty(); }

    /** What undo / redo would take back, in French ("ajouter un accord"), empty if nothing. */
    std::string getUndoDescription() const;
    std::string getRedoDescription() const;

    /** Descriptions of the steps that can be undone, the most recent first. */
    std::vector<std::string> getUndoDescriptions() const;
    std::vector<std::string> getRedoDescriptions() const;

    /** Takes back the last `steps` steps (or as many as there are); returns false if there was nothing to undo. */
    bool undo (int steps = 1);
    /** Puts back the last `steps` undone steps; returns false if there was nothing to redo. */
    bool redo (int steps = 1);

    /** Ends the current step now: the next change starts a new one. */
    void closeUndoStep();

    /** Forgets every step (a project was loaded). */
    void clearUndoHistory();

    /**
        Makes every change done while it lives one step of the history, named
        `what` ("écrire le choral"), e.g. an action that calls several setters:

            const AppState::NamedUndoStep step (state, "ins\xc3\xa9rer une modulation");
            state.clearProgression();
            state.appendChords (chords);

        The step before it is closed first, and the step ends with it. Nested
        scopes join the outermost one.
    */
    class NamedUndoStep
    {
    public:
        NamedUndoStep (AppState&, std::string what);
        ~NamedUndoStep();
    private:
        AppState& state;
        JUCE_DECLARE_NON_COPYABLE (NamedUndoStep)
    };

    /** Optional: true while a gesture is going on (a mouse button held), so that its changes make one step. */
    std::function<bool()> isGestureInProgress;

    /** Changes that are recorded in the history. */
    static constexpr int undoableChanges = tuningChanged | keyChanged | progressionChanged | linesChanged | melodyChanged
                                         | tensionChanged | meterChanged | accompanimentChanged | formChanged | rhythmChanged
                                         | patternsChanged | projectChanged | tempoChanged;

    static constexpr std::size_t maxUndoSteps = 200;

    // -- Persistence ---------------------------------------------------------

    juce::ValueTree toValueTree() const;
    void restoreFromValueTree (const juce::ValueTree& tree);

private:
    /** Everything the history restores. */
    struct Document
    {
        theory::Tuning tuning;
        SpaceContent content; // of the current space
        std::vector<theory::MelodyPattern> patterns;
        Project project;
    };

    struct UndoStep
    {
        Document document;   // the piece before the step (undo stack) or after it (redo stack)
        int changes = 0;     // Change bits of the step
        std::string what;    // description ("ajouter un accord"), empty = made from the changes
    };

    /** `what`: description of the change for the history (first one of a step wins). */
    void notify (int changes, const char* what = nullptr);
    Document capture() const;
    void apply (const Document&); // without notifying
    SpaceContent captureContent() const;
    void applyContent (const SpaceContent&); // without notifying
    juce::ValueTree contentToTree (const juce::Identifier& type) const;
    void contentFromTree (const juce::ValueTree&);

    // AppStateProject.cpp
    /** Chords and notes of a leaf of the plan, timed from its start. */
    struct Slice
    {
        std::vector<ProgressionChord> progression;
        std::vector<WrittenNote> melody, bass;
        std::vector<theory::FormSection> form;
    };
    static Slice sliceOf (const SpaceContent& piece, int first, int count);
    Slice sectionSlice (const SpaceContent& section) const;
    std::map<int, Slice> passageSlices() const; // by node id
    SpaceContent assemblePiece (const std::map<int, Slice>& passages, const theory::ProjectPlan& oldPlan);
    void editPlan (const char* what, const std::function<void (std::map<int, Slice>& passages)>& edit);
    void followPlan (const std::function<void (theory::ProjectPlan&)>& edit); // after an edit of the chords
    void fitPlanToPiece();
    void storeCurrentSpace();
    int syncProject (const UndoStep&); // returns what changed
    void writeBackToSections (const UndoStep&);
    void convertStoredSpaces (const std::function<void (SpaceContent&)>&);
    ProjectSection* sectionWithId (int id) noexcept;
    juce::ValueTree projectToTree() const;
    void projectFromTree (const juce::ValueTree&);
    void restoreStep (std::vector<UndoStep>& from, std::vector<UndoStep>& to);
    void stepTimerTick();
    static std::string describe (const UndoStep&);
    ProgressionChord normalised (ProgressionChord c) const;
    static std::vector<WrittenNote> cleanedUp (std::vector<WrittenNote> notes, const std::vector<ProgressionChord>& progression);
    void cleanUpWrittenLines();
    void remapWrittenLines (const std::function<int (int)>& newChordIndex);
    static rhythm::Section withSignature (rhythm::Section, const theory::TimeSignature&);
    bool remapSections (const std::function<int (int)>& newFirstChord); // true if they changed

    theory::Tuning tuning;
    theory::Scale key;
    theory::TimeSignature timeSignature;
    std::optional<theory::Scale> exploredScale;
    std::string exploredCaption;
    std::vector<ProgressionChord> progression;
    int selectedIndex = -1;
    GeneratedLineSettings bassLine, counterLine;
    std::vector<WrittenNote> writtenMelody, writtenBass;
    std::vector<int> heldNotes, manualNotes;
    std::vector<theory::MelodyNote> melody;
    theory::TensionCurve tensionCurve;
    double tensionSensoryWeight = 0.5;
    theory::AccompanimentStyle accompaniment = theory::AccompanimentStyle::block;
    std::vector<theory::FormSection> sections;
    int phraseBars = 4;
    rhythm::Section rhythmSection = rhythm::defaultSection();
    std::optional<double> ownTempo; // of the current section
    std::vector<theory::MelodyPattern> patterns;
    Project project;
    HostSync hostSync;
    TimbreSettings timbreSettings;
    AdaptiveIntonation intonation;
    bool shapesFollowNotes = false;

    std::vector<UndoStep> undoSteps, redoSteps; // most recent last
    std::optional<Document> committed;          // the piece when the last step closed
    bool stepOpen = false, restoring = false;
    std::string namedStep; // name of the step of the NamedUndoStep alive (empty if none)
    int namedStepDepth = 0;
    juce::TimedCallback stepTimer { [this] { stepTimerTick(); } };

    juce::ListenerList<Listener> listeners;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AppState)
};

} // namespace mbox
