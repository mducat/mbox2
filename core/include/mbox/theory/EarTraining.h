#pragma once

#include "mbox/theory/PitchClass.h"

#include <map>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace mbox::theory
{

/**
    Ear training: questions to recognise intervals, chords, scale degrees and
    cadences by ear, in any N-TET tuning.

    A question is made of sounds (note numbers of an N-division tuning, laid
    out like MIDI: middle C = 5 * N, see Tuning) with their timing in beats,
    and of the answers to choose from. Everything is computed in the tuning's
    own steps: a 19-TET major third is 6 steps, the 31-TET neutral third
    9 steps. The "microtonal" level adds what 12-TET cannot play: neutral
    seconds / thirds / sixths, quarter tones, septimal chords...

    The answers to choose from come from a level (1 = beginner .. 4 = microtonal)
    and a Stats object makes the questions adaptive: the answers you miss come
    back more often.
*/
namespace ear
{
    enum class Exercise
    {
        interval, // two notes: name the interval (ascending, descending or together)
        chord,    // a chord: name its quality (major, minor, dominant seventh, neutral triad...)
        degree,   // a cadence sets the key, then one note: which degree of the key is it?
        cadence   // a short progression: which cadence ends it (perfect, half, deceptive...)?
    };

    enum class Direction
    {
        ascending,
        descending,
        harmonic, // both notes together
        mixed     // one of the three at random, for each question
    };

    enum class Cadence
    {
        perfect,   // V - I    "parfaite"
        imperfect, // V - I6   "imparfaite" (the tonic chord is inverted)
        plagal,    // IV - I   "plagale"
        half,      // ... - V  "demi-cadence"
        deceptive, // V - vi   "rompue"
        phrygian   // iv6 - V in minor "phrygienne"
    };

    /** One possible answer. */
    struct Answer
    {
        std::string id;       // stable key for the statistics: "i7" (interval of 7 steps), "c:Major", "d4", "k:perfect"
        std::string label;    // short, for a button: "Quinte juste", "Majeur", "4 (sous-dominante)", "Parfaite"
        std::string detail;   // second line / tooltip: "7 pas - 700 ¢", "V - I"
        std::vector<int> steps; // interval / degree: { steps }; chord: steps above the root; cadence: empty
        Cadence cadence = Cadence::perfect;
    };

    /** Notes sounding together, `start` and `length` in beats. */
    struct Sound
    {
        std::vector<int> notes;
        double start = 0.0;
        double length = 1.0;
    };

    struct Settings
    {
        Exercise exercise = Exercise::interval;
        int divisions = kDefaultDivisions;
        int level = 1;                      // 1 .. levelCount()
        Direction direction = Direction::ascending; // intervals
        bool arpeggiate = false;            // chords: notes one by one, then together
        bool inversions = false;            // chords: random inversion (the bass is not always the root)
        PitchClass tonic { 0 };             // degrees / cadences: key (in `divisions`)
        bool minor = false;                 // degrees / cadences: minor key (harmonic minor for the dominant)
        bool randomKey = false;             // degrees / cadences: a random tonic (and mode) for each question
    };

    struct Question
    {
        Exercise exercise = Exercise::interval;
        int divisions = kDefaultDivisions;
        std::vector<Answer> choices;
        int correct = 0;                 // index in choices

        std::vector<Sound> context;      // degrees: the cadence that sets the key (played first); empty otherwise
        std::vector<Sound> sounds;       // what to recognise (times from 0, after the context)

        // What the sounds were built from, to play any other choice the same way (soundsFor).
        int root = 0;                    // first note of an interval, root of a chord, tonic note of a degree / cadence
        Direction direction = Direction::ascending; // the direction actually played (never mixed)
        int inversion = 0;
        bool minor = false;
        bool arpeggiate = false;

        const Answer& answer() const { return choices[static_cast<std::size_t> (correct)]; }

        /** Length of the context in beats, with the rest before the sounds (0 without context). */
        double contextBeats() const;
    };

    /**
        First-try results of a session. Only the first answer given to a
        question should be recorded, so that trying the other buttons to hear
        them does not count.
    */
    class Stats
    {
    public:
        struct Entry
        {
            int attempts = 0;
            int correct = 0;
        };

        void record (const std::string& correctId, const std::string& chosenId);
        void reset();

        int total() const noexcept { return totalCount; }
        int correct() const noexcept { return correctCount; }
        int streak() const noexcept { return currentStreak; }
        int bestStreak() const noexcept { return best; }

        Entry entry (const std::string& id) const;

        /** How often an answer should be asked: 1 for a mastered answer, up to 5 for one always missed. */
        double weight (const std::string& id) const;

        /** Most frequent mistakes, (expected, answered) -> count, most frequent first. */
        std::vector<std::pair<std::pair<std::string, std::string>, int>> confusions (int maxCount = 5) const;

    private:
        std::map<std::string, Entry> entries;
        std::map<std::pair<std::string, std::string>, int> mistakes;
        int totalCount = 0, correctCount = 0, currentStreak = 0, best = 0;
    };

    /** French names of the exercises and levels, for the UI. */
    std::string exerciseName (Exercise);
    std::string levelName (int level);

    /** Levels offered for an exercise in N divisions: 4 when the microtonal level adds something, else 3. */
    int levelCount (Exercise, int divisions);

    /**
        Answers of a level (cumulative: level 2 contains level 1). Level 4
        (microtonal) only exists outside 12-TET, and only where the tuning
        has steps 12-TET lacks.
    */
    std::vector<Answer> answersFor (Exercise, int divisions, int level);

    /**
        A new question. `stats` (optional) favours the answers often missed;
        `previousId` (optional) avoids asking the same answer twice in a row.
    */
    Question makeQuestion (const Settings&, std::mt19937& rng, const Stats* stats = nullptr,
                           const std::string& previousId = {});

    /**
        The sounds of choice `choiceIndex` played like the question (same root,
        direction, key...): to compare a wrong answer with the right one. For
        degrees, only the note (the context stays question.context).
    */
    std::vector<Sound> soundsFor (const Question&, int choiceIndex);

    /** Roman numerals of the progression played for a cadence: "I – vi – IV – V" (minor: "i – VI – iv – V"). */
    std::string cadenceNumerals (Cadence, bool minor);

    /** French name of an interval of `steps` steps of an N-division octave: "tierce majeure", "tierce neutre", "triton". */
    std::string intervalName (int steps, int divisions);

    /**
        Four-voice chords (bass + three upper voices in close position) moving
        as little as possible: what the degree context and the cadences play.
        Each chord is given by its steps above the tonic (root first: { 7, 11, 14 }
        is V in major, 12-TET) and the index of its bass in that list (1 = first
        inversion). `tonicNote` is the tonic in the octave of middle C.
    */
    std::vector<std::vector<int>> voiceChords (const std::vector<std::pair<std::vector<int>, int>>& chords,
                                               int tonicNote, int divisions);
} // namespace ear

} // namespace mbox::theory
