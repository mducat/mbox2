#pragma once

#include "SoundSupport.h"
#include "Widget.h"
#include "composition/FormPanel.h"
#include "composition/MotifVariationsPanel.h"
#include "composition/NextChordPanel.h"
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

    The selected chord can be deleted ("Supprimer", Delete / Backspace, or the
    right-click menu) and its duration changed ("Durée", keys 1-4 and 8, or the
    right-click menu): 1 to 4 beats or 2 bars, written with the matching note
    value; bar lines fall every 4 beats.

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

    "Prochain accord" (bottom) suggests the chord to insert after the selected
    one, ranked (cadences, secondary dominants, tritone substitutions, pivot
    chords): a click plays it after the current chord, "+" inserts it.

    "Fautes" checks the voice leading of what is written (theory::checkVoiceLeading):
    parallel fifths / octaves, hidden fifths / octaves, overlaps, unresolved
    leading tone or seventh, doubled leading tone, spacing, large leaps. The
    involved notes are circled on the staff (red: fault, orange: warning) and
    a panel under the score explains each issue; clicking one selects its chord.

    "Tension" shows the tension strip (composition::TensionPanel) above the
    suggestions: the tension of every chord (roughness of its spectrum as
    played, in the real tuning, mixed with its tonal function) and the target
    curve drawn by the composer; the suggestions then follow the curve, and
    "Compléter" writes the rest of the progression along it.

    "Play" plays the progression (each chord for its duration at the chosen
    tempo) with the piano or guitar of the "Son" selector, in the real tuning
    (N-TET included), following along by selecting the chord being played.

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
        Maj: by steps of the tuning, Ctrl: by octaves), 1-4 / 8 / "." for its
        value, Suppr to delete it, right click for a menu. Editing a generated
        line turns it into a written one, so a generated line is a starting
        point. Notes belong to their chord and follow it when chords move.
    "Fautes" also checks these lines against the chords, at every note.
    "Harmoniser…" sends the melody to the Harmonisation tab, whose
    harmonisations come back here (with the melody) when inserted.

    Shift + click (or Shift + arrows) on the notes of a line selects a motif:
    the arrows then move the whole motif, Suppr deletes it, and "Variations
    du motif" (composition::MotifVariationsPanel, in place of "Prochain
    accord") offers its inversion, retrograde, augmentation, sequences...
    to hear and to write in place of the motif or after it.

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
                                private juce::Timer
{
public:
    explicit CompositionWidget (AppState&);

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

    void cycleVoicing (int delta);

    void writeLines();
    void updateLineControls();
    void setLineFromBox (bool counter);
    void nextLineVariant (bool counter);

    // Lines written by hand (`bass` false: the melody).
    struct ShownLineNote
    {
        WrittenNote note;
        bool chordTone = true;
    };
    std::vector<ShownLineNote>& shownLine (bool bass) { return bass ? bassLine : counterLine; }
    std::vector<WrittenNote> lineForEditing (bool bass) const;
    void commitLine (bool bass, std::vector<WrittenNote> notes, std::optional<WrittenNote> select = std::nullopt);
    void addLineNote (bool bass, int chord, int tick, int midi12);
    void setLineNotePitch (bool bass, int index, int note);
    void setLineNoteLength (bool bass, int index, int ticks);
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

    void setChordBeats (int index, int beats);
    void deleteChord (int index);
    void showChordMenu (int index);
    void updateEditControls();

    void updateVoiceLeadingCheck();
    void updateIssueMarks();

    void updateReduction();
    bool showsReduction() const;

    void startPlayback();
    void stopPlayback();
    void timerCallback() override;
    double secondsPerBeat() const;

    juce::Label title, notice;
    juce::ToggleButton voiceLeadingToggle { juce::String::fromUTF8 ("Conduite des voix") };
    juce::ToggleButton tabToggle { "Tablature" };
    juce::ToggleButton analysisToggle { "Analyse" };

    juce::ToggleButton checkToggle { "Fautes" };
    juce::ToggleButton tensionToggle { "Tension" };
    juce::ToggleButton formToggle { "Forme" };
    juce::ComboBox tuningBox;

    juce::TextButton playButton { "Play" };
    juce::Slider tempoSlider { juce::Slider::IncDecButtons, juce::Slider::TextBoxLeft };
    juce::Label tempoLabel;
    juce::ToggleButton loopToggle { "Boucle" };
    SoundSelector soundBox;
    juce::Label voicingLabel;
    juce::Label durationLabel;
    juce::ComboBox durationBox;
    juce::TextButton deleteButton { "Supprimer" };
    juce::Label bassLabel, counterLabel, valueLabel;
    juce::ComboBox bassBox, counterBox, valueBox;
    juce::TextButton bassAgain { juce::String::fromUTF8 ("\xe2\x86\xbb") }, counterAgain { juce::String::fromUTF8 ("\xe2\x86\xbb") };
    juce::TextButton harmonizeButton { juce::String::fromUTF8 ("Harmoniser\xe2\x80\xa6") };
    std::vector<ShownLineNote> bassLine, counterLine; // shown on the staves (generated or written), current tuning
    bool selectedLineBass = false;
    int selectedLineIndex = -1; // into bassLine / counterLine
    int lineAnchor = -1;        // other end of a selected motif (Shift + click), into the same line

    juce::TextButton previousVoicing { juce::String::fromUTF8 ("\xe2\x80\xb9") }, nextVoicing { juce::String::fromUTF8 ("\xe2\x80\xba") };
    bool playing = false;
    double playStartMs = 0.0;
    std::vector<double> playEnds; // end of each scheduled chord, in seconds from the start
    std::vector<int> playChords;  // chord played at each step (sections repeated)
    int playStartIndex = 0, playingIndex = -1;
    juce::Viewport viewport;
    composition::ScoreComponent score;
    composition::NextChordPanel suggestions { state };
    composition::TensionPanel tensionPanel { state };
    composition::ReharmPanel reharmPanel { state };
    // Which panel sits under the score: the next chord or the reharmonisations of the selected chord.
    juce::TextButton nextChordTab { "Prochain accord" }, reharmTab { juce::String::fromUTF8 ("R\xc3\xa9harmoniser") };
    void showReharmPanel (bool reharm);
    composition::MotifVariationsPanel motifPanel { state };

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
