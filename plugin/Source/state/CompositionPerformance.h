#pragma once

#include "AppState.h"

#include <mbox/sound/Instruments.h>
#include <mbox/theory/Tuning.h>

#include <optional>
#include <vector>

namespace mbox
{

/** Notes struck together, or a drum hit, of the composition as "Play" performs it. */
struct PerformedEvent
{
    double start = 0.0;  // quarter notes from the start of the performance
    double length = 0.0; // quarter notes, a little shorter than written (notes are detached)
    std::vector<int> notes; // note numbers of the tuning (empty for a drum hit)
    float velocity = 0.8f;
    bool strumUp = false;   // guitar: strummed from the highest string down
    std::optional<sound::Instrument> instrument; // nullopt: the one chosen in the "Son" box
    std::optional<sound::Drum> drum;             // a percussion hit
    std::vector<double> cents {}; // adaptive intonation: cents that make each of the notes pure with the chord of the moment

    /** Rolled (arpeggiated): its notes come one after the other, from the `rollFrom`-th of a roll of `rollCount` notes; 0: struck together. */
    int rollFrom = 0, rollCount = 0;

    /** Where it comes from. */
    enum class Part { chords, melody, bass, rhythm };
    Part part = Part::chords;
};

/** A chord of the progression, at its turn in the performance (repeated sections come back). */
struct PerformedStep
{
    int chord = 0;    // index in the progression
    double end = 0.0; // quarter notes from the start of the performance
    double tempo = 60.0; // quarter notes per minute (AppState::chordTempos)
};

struct CompositionPerformance
{
    std::vector<PerformedStep> steps;
    std::vector<PerformedEvent> events; // not sorted

    double quarters() const noexcept { return steps.empty() ? 0.0 : steps.back().end; }

    /** Time in seconds of a position in quarter notes, through the tempos of the steps (one quarter note per second without any step). */
    double secondsAt (double quarter) const noexcept;

    /** Plays everything at one tempo, e.g. the DAW's. */
    void setTempo (double quartersPerMinute) noexcept;

    /** Multiplies every tempo. */
    void scaleTempo (double factor) noexcept;
};

/**
    Adaptive intonation of every chord, in playing order (theory::playOrder:
    a repeated section comes back), as set by AppState::getIntonation, heard or not.
*/
std::vector<theory::ji::ChordIntonation> intoneComposition (const AppState&);

/** The same for one chord of the progression, the first time it is played. */
theory::ji::ChordIntonation intoneChord (const AppState&, int chord);

/** Cents that make each of `notes` pure with a chord. */
std::vector<double> centsForNotes (const theory::Tuning&, const theory::ji::ChordIntonation&, const std::vector<int>& notes);

/**
    Everything heard when the composition is played: the chords with their
    accompaniment, the bass and the melody (tied notes held as one), and the
    voices of the "Rythmes" tab when they are sent to the composition (an
    "accords" voice then replaces the accompaniment). Times are in quarter
    notes, and each step has its tempo. `firstStep` starts further on
    in the playing order (theory::playOrder); time 0 is then that step.
    The events carry the adaptive intonation of their chord whether it is on or
    not: the sound engine decides how much of it is heard (VoicePool::intonation).
*/
CompositionPerformance performComposition (const AppState&, int firstStep = 0);

/** A chord as the accompaniment of the composition plays it, timed from its start (without the "Rythmes" tab).
    `tempo`, in quarter notes per minute, sets the speed of the tremolos (the current space's by default). */
std::vector<theory::AccompanimentEvent> accompanimentOf (const AppState&, const ProgressionChord&, std::optional<double> tempo = std::nullopt);

/** Seconds between two notes of a roll, less when it is long or the notes are short. */
double rollSecondsBetween (int rollCount, double lengthSeconds) noexcept;

/** The sign of a chord on the score: its own gesture, or the one the accompaniment (or the piece of the library) gives it at its start. */
theory::ChordGesture shownGesture (const AppState&, const ProgressionChord&);

/** What the score writes for a chord, in ticks from its start (the notes in the tuning): the strokes of its accompaniment
    or of the piece of the library, a tremolo being one sign; the chord held when nothing else is played. A held pedal
    is not written: each note of an arpeggio lasts until the next one. */
std::vector<theory::StruckChord> shownStrokes (const AppState&, const ProgressionChord&);

/** Notes with their intonation, in the order they are struck: from the lowest up, or from the highest down when `strumUp`. */
struct StruckNotes
{
    std::vector<int> notes;
    std::vector<double> cents;
};
StruckNotes inStrikingOrder (const std::vector<int>& notes, const std::vector<double>& cents, bool strumUp);

/**
    The performance as events of the sound engine, at its tempos: frequencies in the tuning,
    strums spread, times in samples from the start. The intonation is in
    NoteEvent::intonationCents.
*/
std::vector<sound::NoteEvent> toNoteEvents (const CompositionPerformance&, const theory::Tuning&, sound::Instrument chosen,
                                            double sampleRate);

} // namespace mbox
