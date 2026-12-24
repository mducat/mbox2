#pragma once

#include "mbox/theory/EarTraining.h"
#include "mbox/theory/Meter.h"
#include "mbox/theory/Spelling.h"

#include <optional>
#include <random>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Sight reading: short scores to play on a MIDI keyboard, and the grading of
    what is played.

    Scores are written in ordinary staff notation, for a 12-key keyboard:
    pitches are SpelledNotes, compared by MIDI key. The tuning only decides how
    the keys sound, which is the caller's business.

    Two ways of reading:
      - at one's own pace (notes, intervals, chords): StepRun waits for the
        right keys before moving on;
      - in time (rhythm, melody): TimedRun compares each key with the beat.

    Durations are in the ticks of Meter.h (12 per quarter note).
*/
namespace reading
{
    enum class Exercise
    {
        notes,     // a line of single notes, at one's own pace
        intervals, // two notes together
        chords,    // triads, then seventh chords and inversions
        rhythm,    // rhythm alone, on any key, with the metronome
        melody     // pitches and rhythm, with the metronome
    };

    inline constexpr Exercise kExercises[] { Exercise::notes, Exercise::intervals, Exercise::chords, Exercise::rhythm, Exercise::melody };

    enum class Clef
    {
        treble, // G on the 2nd line
        bass,   // F on the 4th line
        grand,  // both staves of the piano
        alto,   // C on the 3rd line
        tenor,  // C on the 4th line
        mixed   // one of the four single clefs, drawn for each score
    };

    inline constexpr Clef kClefs[] { Clef::treble, Clef::bass, Clef::grand, Clef::alto, Clef::tenor, Clef::mixed };

    inline constexpr int kNumLevels = 5;

    struct Settings
    {
        Exercise exercise = Exercise::notes;
        Clef clef = Clef::treble;
        int level = 1;                 // 1 .. kNumLevels
        std::optional<SpelledKey> key; // imposed key; empty = drawn among the keys of the level
    };

    /** What is written at one time: a rest, a note, or several notes together. */
    struct Event
    {
        int start = 0;  // ticks from the beginning
        int length = 12;
        int staff = 0;  // index in Score::staves
        std::vector<SpelledNote> notes;           // ascending; empty for a rest
        std::vector<std::optional<int>> printed;  // accidental to write before each note (0 = natural), if any
        int beam = -1;         // events sharing a number >= 0 are beamed together
        bool triplet = false;  // eighth note of a triplet

        bool isRest() const noexcept { return notes.empty(); }
        int end() const noexcept { return start + length; }
    };

    struct Score
    {
        Exercise exercise = Exercise::notes;
        std::vector<Clef> staves;  // top to bottom, single clefs only (never grand / mixed)
        SpelledKey key;
        TimeSignature meter;
        int bars = 4;
        std::vector<Event> events; // in time order, one voice

        /** Rhythm alone: any key will do, the pitches only place the notes on the line. */
        bool anyPitch() const noexcept { return exercise == Exercise::rhythm; }
        int numNotes() const noexcept;    // events that are not rests
        int lengthTicks() const noexcept { return bars * meter.barTicks(); }
    };

    /** Rhythm and melody are played with the metronome, the others at one's own pace. */
    bool isTimed (Exercise) noexcept;

    /** Diatonic index (SpelledNote::diatonicIndex) of the bottom line of a staff with this clef. */
    int bottomLine (Clef) noexcept;

    /** Lowest and highest positions a level uses on a staff, as diatonic indexes. */
    std::pair<int, int> rangeOf (Clef, int level) noexcept;

    /** Key of the statistics for a written position: the same line has the same id with or without an accidental. */
    std::string positionId (int diatonicIndex);

    /**
        A new score. `stats` (optional) brings back more often the positions
        (positionId) often misread, in the "notes" exercise.
    */
    Score makeScore (const Settings&, std::mt19937& rng, const ear::Stats* stats = nullptr);

    /** Fills Event::printed: accidentals that differ from the key signature and from what is already in force in the bar. */
    void writeAccidentals (Score&);

    // -- Texts of the UI (French) ------------------------------------------------

    std::string exerciseName (Exercise);
    std::string exerciseDescription (Exercise);
    std::string levelName (int level);
    std::string levelDescription (Exercise, int level); // what this level asks in this exercise
    std::string clefName (Clef);
    std::string clefDescription (Clef);

    // -- Grading -----------------------------------------------------------------

    /**
        Reading at one's own pace: the current event waits until all its notes
        have been struck, together or one after the other. A wrong key marks
        the event as misread but does not move on.
    */
    class StepRun
    {
    public:
        struct Outcome
        {
            bool mistake = false;   // the key is not part of the current event
            bool eventDone = false; // that was the last missing note of the event
            bool finished = false;  // ... and the last event of the score
        };

        /** Without `exactOctave`, any octave of the note is accepted (small keyboards). */
        explicit StepRun (const Score&, bool exactOctave = true);

        Outcome play (int midiNote);

        bool finished() const noexcept { return index >= static_cast<int> (events.size()); }
        int current() const noexcept { return index; } // index in Score::events (its size once finished)

        /** Number of wrong keys struck on an event so far. */
        int mistakes (int event) const { return wrong[static_cast<std::size_t> (event)]; }
        /** Notes of the current event already struck. */
        bool isStruck (int noteIndex) const;
        /** Last wrong key struck on the current event, if any. */
        std::optional<int> lastWrong() const noexcept { return wrongKey; }
        /** Events read without any wrong key. */
        int correctCount() const noexcept;

    private:
        void skipRests();

        std::vector<Event> events;
        std::vector<int> wrong;
        std::vector<bool> struck;
        std::optional<int> wrongKey;
        bool exact = true;
        int index = 0;
    };

    enum class Verdict
    {
        pending,
        correct,
        wrongNote, // played in time, on another key
        missed     // nothing was played
    };

    /**
        Reading in time: every key struck is matched with the nearest event
        still waiting within `windowTicks` (the right pitch first).
    */
    class TimedRun
    {
    public:
        struct Result
        {
            Verdict verdict = Verdict::pending;
            double offset = 0.0; // ticks, > 0 = late
        };

        TimedRun (const Score&, double windowTicks, bool exactOctave = true);

        /** A key struck at `tick`; returns the event it was matched with, -1 for an extra note. */
        int play (int midiNote, double tick);

        /** Marks as missed the events whose window is over. */
        void advance (double tick);

        const Result& result (int event) const { return results[static_cast<std::size_t> (event)]; }
        int correctCount() const noexcept;
        int extraNotes() const noexcept { return extras; }
        /** Mean offset of the correct notes, in ticks (> 0 = late on average). */
        double meanOffset() const noexcept;

    private:
        std::vector<Event> events;
        std::vector<Result> results;
        double window = 0.0;
        bool exact = true, anyPitch = false;
        int extras = 0;
    };
} // namespace reading

} // namespace mbox::theory
