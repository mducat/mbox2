#pragma once

#include "../sound/AudioExporter.h"
#include "../state/CompositionLines.h"
#include "HostSyncButton.h"
#include "SectionMenu.h"
#include "SoundSupport.h"
#include <mbox/analysis/MidiImport.h>
#include "MidiDragButton.h"
#include "Toolbar.h"
#include "Widget.h"
#include "composition/FormPanel.h"
#include "composition/GridPanel.h"
#include "composition/MelodyPanel.h"
#include "composition/FourPartPanel.h"
#include "composition/IntonationPanel.h"
#include "composition/FamousPanel.h"
#include "composition/LibraryPanel.h"
#include "composition/ChordScalePanel.h"
#include "composition/ChordTonesPanel.h"
#include "composition/ChordShapesPanel.h"
#include "composition/ChordTextDialog.h"
#include "composition/TabEntryPane.h"
#include "composition/ModulationDialog.h"
#include "composition/PolychordPanel.h"
#include "composition/MotifVariationsPanel.h"
#include "composition/NextChordPanel.h"
#include "composition/NegativePanel.h"
#include "composition/ReharmPanel.h"
#include "composition/SchenkerPanel.h"
#include "composition/ScoreComponent.h"
#include "composition/TensionPanel.h"
#include "composition/VoiceLeadingPanel.h"

namespace mbox
{

/**
    Composition widget: the progression built on the tonal map, written on a
    grand staff (chord symbols above, roman numerals below) with an optional
    guitar tablature. Clicking a bar selects that chord for the other widgets.

    One bar on top (playback, and the ways of writing chords), and a menu on
    the left (SectionMenu) with everything else, one section open at a time:
    the selected chord, "Générer une grille", "Prochain accord",
    "Réharmoniser", "Harmonie négative", "Gammes", "Polyaccords", the
    melody and the bass, "Générer une mélodie", "Choral à 4 voix", and what the
    score shows ("Affichage et analyses"). Under the score, only the results
    of the analyses switched on there.

    The selected chord can be deleted ("Supprimer", Delete / Backspace, or the
    right-click menu) and its duration changed ("Durée", keys 1-4 and 8, or the
    right-click menu): a number of beats of the time signature, one or two
    bars. The time signature (box next to the tempo: 3/4, 6/8, 7/8...) sets
    the bar lines; a chord over a bar line is written with tied notes.

    The arrows next to "Voicing" cycle the selected chord through alternative
    voicings over the same bass (close, drop 2, drop 3, in several registers),
    write it back to the progression and play it.

    "Analyse" (on by default) replaces the numerals with the functional
    analysis of the whole progression (theory::analyseFunctions): every chord
    in its local key, with its inversion, coloured by function like the tonal
    map (tonic blue, subdominant green, dominant orange; grey when no key
    explains it), the key changes and pivots, the cadences, and ii-V-I
    brackets (also the ii-V of another degree: "ii-V -> vi"). Off: the
    numerals the chords were added with.

    "Générer une grille" (composition::GridPanel) proposes whole progressions
    in a style (jazz, pop, modal, baroque; theory::generateStyleProgressions):
    a click plays one, "Écrire" puts it in the composition with its sections.

    "Prochain accord" suggests the chord to insert after the selected
    one, ranked (cadences, secondary dominants, tritone substitutions, pivot
    chords): a click plays it after the current chord, "+" inserts it.
    "Réharmoniser" proposes substitutions for the selected chord,
    "Harmonie négative" (composition::NegativePanel) reflects the progression
    around the tonic - fifth axis, chord by chord or whole, and
    "Gammes" (composition::ChordScalePanel) the scales to play over each
    chord, with their tensions and avoid notes, to open in "Modes et gammes".
    "Progressions célèbres" (composition::FamousPanel) is a library of
    famous progressions (anatole, Pachelbel, blues, rhythm changes...) to hear
    and insert in any key, and lists the ones recognised in the piece; a MIDI
    import names them too.
    "Bibliothèque de morceaux" (composition::LibraryPanel) opens short pieces
    (public domain themes, and original examples of styles) with their melody,
    chords, bass and tempo, each in a new section of the project.
    "Polyaccords" (composition::PolychordPanel) stacks a triad on the selected
    chord: upper structures (E over G7 = G13(b9)) or polychords (F#|C).
    "Choral" (composition::FourPartPanel) writes the whole progression for
    four voices (soprano, alto, tenor, bass) in the classical chorale style,
    without the faults that "Fautes" looks for, the soprano free or kept on
    the melody: a click plays a realisation, "Écrire" puts its voicings in
    the progression.

    "Fautes" checks the voice leading of what is written (theory::checkVoiceLeading):
    parallel fifths / octaves, hidden fifths / octaves, overlaps, unresolved
    leading tone or seventh, doubled leading tone, spacing, large leaps. The
    involved notes are circled on the staff (red: fault, orange: warning) and
    a line under the score sums them up; "Tout voir" lists and explains each
    one, and clicking one selects its chord.

    "Tension" shows the tension strip (composition::TensionPanel) under the
    score: the tension of every chord (roughness of its spectrum as
    played, in the real tuning, mixed with its tonal function) and the target
    curve drawn by the composer; the suggestions then follow the curve, and
    "Compléter" writes the rest of the progression along it.

    "Play" plays the progression (each chord for its duration at the chosen
    tempo) with the piano or guitar of the "Son" selector, in the real tuning
    (N-TET included), following along by selecting the chord being played.
    The "Accompagnement" box chooses how the chords are played
    (theory::realiseAccompaniment): block chords, repeated chords, arpeggios,
    Alberti bass, bass and chords ("pompe"), jazz comping (Charleston) or
    guitar strumming (down and up strokes). Changing it while playing
    restarts from the current chord.

    "Intonation" (composition::IntonationPanel) retunes every chord towards
    pure ratios while it plays (theory::ji::adaptProgression), switched on and
    off while listening to compare with the tuning.

    "DAW" (HostSyncButton) hands the playback over to the DAW: its transport
    plays the composition at its tempo and position (sound::HostPlayback), the
    chord heard is selected here, and "Play" only auditions while it is stopped.

    "Saisir…" opens a window (composition::ChordEntryTabs) with two tabs. In
    "Accords" (composition::ChordTextDialog), a
    progression is typed as chord symbols ("Ebm7 Em7 GbM7 Bb7sus4", bar lines
    for several chords per bar), read live (theory::parseChordProgression)
    and inserted at the end, after the selected chord or in place of the
    progression, voiced like the other chords.

    In "Tablature" (composition::TabEntryPane), chords are written as on the
    guitar, by fret numbers, on the neck or as pasted text, named as they are
    written, and inserted with their notes and shapes.

    "Moduler…" opens a window (composition::ModulationDialog) that plans a
    modulation from the key heard at the insertion point to any key
    (theory::modulationPlans): common-chord pivot, borrowed or applied
    pivot, enharmonic respelling (diminished seventh, German sixth = V7),
    chromatic slide, chromatic mediant, chain of dominants, detour through a
    related key or direct modulation, each explained, shown as chords under
    the two keys, played, and inserted at the end, after the selected chord
    or in place of the progression. In 19-TET or 31-TET the enharmonic
    pivot is written twice, since its two spellings differ there.

    "Doigtés et tablature" (composition::ChordShapesPanel) shows the shapes
    of the selected chord on the guitar (or the bass, the ukulele...), one of
    which can be picked for the tablature, and exports the chord diagrams and
    the tablature (PDF, SVG, PNG, text).

    "MIDI…" opens a menu to import or export a standard MIDI file.

    Import (midiimport, analysis::analyseScore) writes an existing piece into
    the composition to study it with every tool of the tab: the chords found
    in the notes (harmonic rhythm automatic, or at most one chord per bar /
    half bar / beat), the voicings as played, the melody and the bass line
    (as lines written by hand: from the tracks named "Melodie" / "Basse",
    else the highest and lowest monophonic parts, else the top and bottom
    voices of a piano part), the detected key and the tempo of the file.
    Notes (and pitch bends) are converted to the closest notes of the tuning.

    "Exporter la composition en MIDI…" writes the progression to a standard MIDI file (.mid),
    to drop into the piano roll of FL Studio: one track per voice, "Accords"
    (the voicings as written), "Melodie" and "Basse" (the lines shown on their
    staves, generated or written by hand), at the tempo of the transport.
    Other tunings than 12-TET are rounded to the nearest MIDI note.

    "Basse" and "Mélodie" put a bass line and / or a melody over the
    progression, each on its own staff, in colour, played with the chords:
      - generated (theory::writeLine: chord tones on the beat, passing and
        neighbour notes, no parallel fifths or octaves...), one note per
        chord, in half notes or in quarter notes, rewritten whenever the
        chords change; "↻" asks for another version of the line. A generated
        line is written against the other line when that one is written by hand;
      - or written by hand ("Écrite à la main", AppState::getWrittenLine):
        click on the staff to write a note (of the "Valeur" chosen, pitch in
        the key), drag it up or down, arrows to move it (by scale steps,
        Maj: by steps of the tuning, Ctrl: by octaves), 1-4 / 8 / 6 / "." / T
        for its value (T: triplet), L to tie it to the next note, Suppr to
        delete it, right click for a menu. A note longer than what is left of
        its chord goes on over the next chord, tied. Editing a generated
        line turns it into a written one, so a generated line is a starting
        point. Notes belong to their chord and follow it when chords move.
    "Fautes" also checks these lines against the chords, at every note.
    "Harmoniser…" sends the melody to the Harmonisation tab, whose
    harmonisations come back here (with the melody) when inserted.

    Shift + click (or Shift + arrows) on the notes of a line selects a motif:
    the arrows then move the whole motif, Suppr deletes it, and "Variations
    du motif" (composition::MotifVariationsPanel, a section of the menu that
    opens with the selection) offers its inversion, retrograde, augmentation, sequences...
    to hear and to write in place of the motif or after it.

    "Générer une mélodie" (composition::MelodyPanel) generates
    melodies over the chords (theory::generateMelody): contour, density,
    leaps, register, following the tension curve or not, a motif repeated in
    each phrase; four proposals to hear with the chords, the chosen one
    written on the melody staff as a line written by hand.

    "Forme" structures the piece in sections (composition::FormPanel): A, B,
    A', pont, couplet, refrain... started on the selected chord (or from the
    chord's right-click menu), played 1 to 4 times (repeat signs, and the
    playback repeats them), duplicated at the end to build an AABA. The
    sections are marked above the staff (coloured rehearsal marks, double
    bar lines); with "Forme" on, the phrases (4 or 8 bars, adjusted to the
    cadences) are bracketed with their cadence, and the panel names the form
    and analyses every section (theory::analyseForm): phrases, periods,
    keys, how it ends, what it repeats.

    "Schenker" shows a simplified Schenkerian reduction of the melody (or,
    without one, of the top voice of the chords), theory::analyseSchenker:
    the Urlinie beamed above the staff with its degrees (^3 ^2 ^1), the
    Bassbrechung (I - V - I) beamed under the bass, linear progressions and
    the initial ascent as slurs, ornaments labelled ("np", "br"...). The
    level chosen in the box (premier plan, plan moyen, arrière-plan) fades
    the notes of the levels below it; a panel explains the reduction.
*/
class CompositionWidget final : public Widget,
                                private juce::Timer,
                                private juce::ChangeListener
{
public:
    explicit CompositionWidget (AppState&);
    ~CompositionWidget() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void appStateChanged (AppState&, int changes) override;
    void refreshScore();
    void applyAnalysis (composition::ScoreInput&, const theory::FunctionalAnalysis&) const;
    theory::FunctionalAnalysis functionalAnalysis() const;
    void applyForm (composition::ScoreInput&, const theory::FunctionalAnalysis&);
    void startSectionAt (int chord, const std::string& label);
    void updateScoreSize();
    void bringChordIntoView (int chord);

    void cycleVoicing (int delta);
    /** Octave roll of the selected chord: > 0 lowest note up an octave, < 0 highest note down (N steps in N-TET). */
    void rollSelectedVoicing (int direction);
    /** Opens "Notes de l'accord" (the intervals of the selected chord) under the "Notes…" button. */
    void showChordTones();
    /** Adds (or takes away) the interval `step` above the root of the selected chord, and names the chord again when it changes. */
    void setSelectedChordTone (int step, bool add);

    void writeLines();
    void updateLineControls();
    void setLineFromBox (bool counter);
    void nextLineVariant (bool counter);

    // Lines written by hand (`bass` false: the melody).
    using ShownLineNote = mbox::ShownLineNote;
    std::vector<ShownLineNote>& shownLine (bool bass) { return bass ? bassLine : counterLine; }
    std::vector<WrittenNote> lineForEditing (bool bass) const;
    void commitLine (bool bass, std::vector<WrittenNote> notes, std::optional<WrittenNote> select = std::nullopt);
    void addLineNote (bool bass, int chord, int tick, int midi12);
    void setLineNotePitch (bool bass, int index, int note);
    void setLineNoteLength (bool bass, int index, int ticks);
    void toggleLineTie (bool bass, int index);
    WrittenNote placeNote (std::vector<WrittenNote>& notes, int note, int chord, int tick, int length) const;
    void removeLineNote (bool bass, int index);
    bool lineNoteKey (bool bass, int index, const juce::KeyPress&);
    void showLineMenu (bool bass, int index, int chord, int tick);
    void selectLineNote (bool bass, int index, bool play);
    void clearLineSelection();
    void extendLineSelection (bool bass, int index);
    std::pair<int, int> selectedLineRange() const; // first, last; -1, -1 for none
    void updateMotifPanel();
    std::vector<int> chordStartTicks() const;
    theory::Motif lineMotif (bool bass, int first, int last) const; // absolute ticks
    void playMotif (const theory::Motif&, bool withChords);
    void writeVariation (const theory::Motif&, composition::MotifVariationsPanel::Placement);
    void moveSelectedMotif (int direction, const juce::ModifierKeys&);
    void playLineNote (int note);
    int noteFrom12 (int midi12) const;
    int scaleStep (int note, int direction) const;
    void harmonizeMelody();
    void updateValueBox();
    void updateVoicingControls();

    void setChordTicks (int index, int ticks);
    void updateMeterControls();
    void fillDurationBox();
    static int gridForValue (int ticks);
    void deleteChord (int index);
    void showChordMenu (int index);
    void updateEditControls();

    void updateVoiceLeadingCheck();
    void updateIssueMarks();

    void updateReduction();
    bool showsReduction() const;

    void showMidiMenu();
    void showChordEntry();
    void showModulationDialog();
    juce::File suggestedExport (const juce::File& last, const juce::String& extension) const;
    void exportMidi();
    void setupMidiDrag();
    void updateMidiDrag();
    void exportMusicXml();
    void exportAudio();
    void changeListenerCallback (juce::ChangeBroadcaster*) override; // progress of the audio export
    void importMidi (bool replace);

    void startPlayback();
    void stopPlayback();
    void playbackEnded(); // the button and the tempo as before "Play"
    void timerCallback() override;
    void updateHostSync();
    void followHost();
    double secondsPerQuarter() const;
    double tempoBpm() const; // beats of the time signature per minute, the DAW's while following it
    std::optional<double> hostTempo() const; // quarter notes per minute, while following the DAW
    void updateTempoControls();

    juce::Label title, notice;
    ToolButton voiceLeadingToggle { Icon::voiceLeading, loc ("Voix"), true }; // conduite des voix
    ToolButton tabToggle { Icon::tablature, loc ("Tablature"), true };
    ToolButton rhythmToggle { Icon::chords, loc ("Rythme joué"), true };
    ToolButton analysisToggle { Icon::analysis, loc ("Analyse"), true };

    ToolButton checkToggle { Icon::warning, loc ("Fautes"), true };
    ToolButton tensionToggle { Icon::tension, loc ("Tension"), true };
    ToolButton formToggle { Icon::form, loc ("Forme"), true };

    ToolButton playButton { Icon::play, loc ("Play") };
    juce::Slider tempoSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::Label tempoLabel, hostTempoLabel;
    ToolButton projectTempoButton { Icon::sync, loc ("Projet"), true }; // in a section: follows the project's tempo
    HostSyncButton syncButton { state, HostSync::Source::composition };
    ToolButton loopToggle { Icon::loop, loc ("Boucle"), true };
    SoundSelector soundBox;
    MidiDragButton midiButton { Icon::file, loc ("MIDI…") }; // a click opens the menu, a drag takes everything
    // Drag and drop to a track of the DAW.
    MidiDragButton dragAll { Icon::dragOut, loc ("Tout") }, dragChords { Icon::chords, loc ("Accords") },
                   dragMelody { Icon::melody, loc ("Mélodie") }, dragBass { Icon::octaveDown, loc ("Basse") };
    std::unique_ptr<juce::FileChooser> exportChooser, importChooser;
    juce::File lastExport, lastImport, lastMusicXmlExport, lastAudioExport;
    sound::AudioExporter* audioExporter = nullptr; // the processor's, once an export was started from here
    bool musicXmlExactPitches = false; // N-TET: decimal <alter> (exact, Dorico / Finale) instead of 12-TET notation + cents
    ToolButton typeChordsButton { Icon::keyboard, loc ("Saisir…") };
    juce::Component::SafePointer<juce::DialogWindow> chordEntryWindow;
    juce::String lastChordText;
    composition::ChordTextPlacement lastChordPlacement = composition::ChordTextPlacement::append;
    composition::TabEntryPane::Session lastTab;
    bool lastEntryWasTab = false;
    ToolButton modulateButton { Icon::modulate, loc ("Moduler…") };
    juce::Component::SafePointer<juce::DialogWindow> modulationWindow;
    std::optional<theory::Key> lastModulationTarget;
    composition::ChordTextPlacement lastModulationPlacement = composition::ChordTextPlacement::append;
    int lastModulationRhythm = 1;
    analysis::ChordRhythm importRhythm = analysis::ChordRhythm::automatic;
    bool importApplyKey = true;
    juce::ComboBox accompanimentBox;
    void updateAccompanimentBox();
    juce::Label voicingLabel;
    juce::Label durationLabel;
    juce::ComboBox durationBox;
    juce::ComboBox meterBox;
    ToolButton deleteButton { Icon::trash, loc ("Supprimer") };
    juce::Label bassLabel, counterLabel, valueLabel;
    juce::ComboBox bassBox, counterBox, valueBox;
    ToolButton bassAgain { Icon::refresh, loc ("Autre basse") }, counterAgain { Icon::refresh, loc ("Autre contrechant") };
    ToolButton harmonizeButton { Icon::harmonize, loc ("Harmoniser…") };
    std::vector<ShownLineNote> bassLine, counterLine; // shown on the staves (generated or written), current tuning
    bool selectedLineBass = false;
    int selectedLineIndex = -1; // into bassLine / counterLine
    int lineAnchor = -1;        // other end of a selected motif (Shift + click), into the same line

    ToolButton previousVoicing { Icon::previous, loc ("Voicing précédent") }, nextVoicing { Icon::next, loc ("Voicing suivant") };
    ToolButton rollDown { Icon::octaveDown, loc ("Roulement vers le bas") }, rollUp { Icon::octaveUp, loc ("Roulement vers le haut") };
    juce::Label gestureCaption;
    juce::ComboBox gestureBox; // how the selected chord is struck (theory::ChordGesture + 1)
    ToolButton chordTonesButton { Icon::chordNotes, loc ("Notes…") };
    bool playing = false;
    double playStartMs = 0.0;
    std::vector<double> playEnds; // end of each scheduled chord, in seconds from the start
    std::vector<double> playTempos; // tempo of each, in quarter notes per minute
    std::vector<int> playChords;  // chord played at each step (sections repeated)
    int playStartIndex = 0, playingIndex = -1;
    AdaptiveIntonation playedIntonation; // the settings the scheduled notes were tuned with
    int hostChord = -1; // chord last selected while following the DAW
    juce::Viewport viewport;
    composition::ScoreComponent score;
    composition::GridPanel gridPanel { state };
    composition::NextChordPanel suggestions { state };
    composition::TensionPanel tensionPanel { state };
    composition::ReharmPanel reharmPanel { state };
    composition::NegativePanel negativePanel { state };
    composition::ChordScalePanel scalesPanel { state };
    composition::ChordShapesPanel shapesPanel { state, score };
    composition::FamousPanel famousPanel { state };
    composition::LibraryPanel libraryPanel { state };
    composition::PolychordPanel polychordPanel { state };
    composition::MelodyPanel melodyPanel { state };
    composition::FourPartPanel choralPanel { state };
    composition::IntonationPanel intonationPanel { state };
    std::vector<std::optional<int>> melodyOverChords() const; // first melody note of each chord (current tuning)
    composition::MotifVariationsPanel motifPanel { state };

    // Side menu, one section open at a time. Declared after the contents it shows.
    ControlsPane chordPane, linesPane, viewPane, dragPane;
    juce::Label voicingCaption, octaveCaption;
    SectionMenu sideMenu;
    int chordSection = -1, motifSection = -1, gridSection = -1, nextSection = -1, reharmSection = -1, negativeSection = -1, scalesSection = -1, polychordSection = -1, famousSection = -1, librarySection = -1, shapesSection = -1, melodySection = -1, choralSection = -1, intonationSection = -1;
    bool motifShown = false;
    int sectionBeforeMotif = -1;
    void buildMenu();
    void updateMenuTitles();
    void refreshOpenSection();

    juce::Label reductionLabel;
    juce::ComboBox reductionBox;
    composition::SchenkerPanel schenkerPanel;

    composition::FormPanel formPanel { state };

    composition::VoiceLeadingPanel voiceLeadingPanel;
    std::vector<theory::VoiceLeadingIssue> voiceLeadingIssues;
    struct IssuePlace
    {
        std::vector<std::vector<composition::ScoreComponent::NoteRef>> voices;
        int firstChord = 0, lastChord = 0;
    };
    std::vector<IssuePlace> issuePlaces; // where each issue is on the score
    int highlightedIssue = -1; // clicked in the panel; -1 = emphasise the issues of the selected chord

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompositionWidget)
};

} // namespace mbox
