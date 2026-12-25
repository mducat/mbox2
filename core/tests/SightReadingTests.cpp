#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/SightReading.h"

#include <algorithm>
#include <map>
#include <set>

using namespace mbox::theory;
using namespace mbox::theory::reading;

namespace
{
    SpelledNote note (Letter letter, int alter, int octave) { return { { letter, alter }, octave }; }

    Event event (int start, int length, std::vector<SpelledNote> notes)
    {
        Event e;
        e.start = start;
        e.length = length;
        e.notes = std::move (notes);
        return e;
    }

    Score lineOf (std::vector<Event> events, SpelledKey key = {})
    {
        Score s;
        s.staves = { Clef::treble };
        s.key = key;
        s.events = std::move (events);
        return s;
    }

    /** Calls check (settings, score) on many scores of every exercise, clef and level. */
    template <typename Check>
    void forManyScores (Check&& check)
    {
        std::mt19937 rng { 7 };
        for (const auto exercise : kExercises)
            for (const auto clef : kClefs)
                for (int level = 1; level <= kNumLevels; ++level)
                    for (int i = 0; i < 25; ++i)
                    {
                        Settings s;
                        s.exercise = exercise;
                        s.clef = clef;
                        s.level = level;
                        check (s, makeScore (s, rng));
                    }
    }
} // namespace

TEST_CASE ("Sight reading: the bottom line of each clef")
{
    CHECK (bottomLine (Clef::treble) == note (Letter::E, 0, 4).diatonicIndex());
    CHECK (bottomLine (Clef::bass) == note (Letter::G, 0, 2).diatonicIndex());
    // Middle C on the third and fourth lines.
    CHECK (bottomLine (Clef::alto) + 4 == note (Letter::C, 0, 4).diatonicIndex());
    CHECK (bottomLine (Clef::tenor) + 6 == note (Letter::C, 0, 4).diatonicIndex());
}

TEST_CASE ("Sight reading: scores fill their bars without gaps")
{
    forManyScores ([] (const Settings&, const Score& score)
    {
        int tick = 0;
        for (const auto& e : score.events)
        {
            REQUIRE (e.start == tick);
            REQUIRE (e.length > 0);
            // No note crosses a bar line: there are no ties.
            REQUIRE (e.start / score.meter.barTicks() == (e.end() - 1) / score.meter.barTicks());
            REQUIRE (e.printed.size() == e.notes.size());
            tick = e.end();
        }
        REQUIRE (tick == score.lengthTicks());
        REQUIRE_FALSE (score.events.front().isRest());
        REQUIRE_FALSE (score.events.back().isRest());
    });
}

TEST_CASE ("Sight reading: pitches stay in the range of the level, playable on a keyboard")
{
    forManyScores ([] (const Settings& s, const Score& score)
    {
        for (const auto& e : score.events)
        {
            REQUIRE (e.staff >= 0);
            REQUIRE (e.staff < static_cast<int> (score.staves.size()));
            for (std::size_t i = 0; i < e.notes.size(); ++i)
            {
                REQUIRE (e.notes[i].midi() >= 21);
                REQUIRE (e.notes[i].midi() <= 108);
                REQUIRE (std::abs (e.notes[i].pitch.alter) <= 2);
                if (i > 0)
                    REQUIRE (e.notes[i].midi() > e.notes[i - 1].midi());
                if (s.exercise == Exercise::notes || s.exercise == Exercise::intervals)
                {
                    const auto [low, high] = rangeOf (score.staves[static_cast<std::size_t> (e.staff)], s.level);
                    REQUIRE (e.notes[i].diatonicIndex() >= low);
                    REQUIRE (e.notes[i].diatonicIndex() <= high);
                }
            }
        }
    });
}

TEST_CASE ("Sight reading: levels bring keys, accidentals and rhythms progressively")
{
    std::map<int, std::set<int>> lengths;
    forManyScores ([&] (const Settings& s, const Score& score)
    {
        const int level = s.exercise == Exercise::melody ? std::max (1, s.level - 1) : s.level;
        const int most[] { 0, 1, 3, 5, 7 };
        REQUIRE (std::abs (score.key.signature().fifths()) <= most[level - 1]);
        for (const auto& e : score.events)
        {
            if (level <= 2)
                for (const auto& p : e.printed)
                    REQUIRE_FALSE (p.has_value());
            if (s.exercise == Exercise::rhythm)
                lengths[s.level].insert (e.length);
        }
    });
    CHECK (lengths[1] == std::set<int> { 12, 24, 48 });
    CHECK (lengths[2].count (6) == 1);
    CHECK (lengths[2].count (3) == 0);
    CHECK (lengths[3].count (18) == 1);
    CHECK (lengths[4].count (3) == 1);
    CHECK (lengths[4].count (4) == 0);
    CHECK (lengths[5].count (4) == 1);
}

TEST_CASE ("Sight reading: chords")
{
    std::mt19937 rng { 3 };
    Settings s;
    s.exercise = Exercise::chords;
    bool inverted = false, seventh = false, raised = false;
    for (int level = 1; level <= kNumLevels; ++level)
        for (int i = 0; i < 60; ++i)
        {
            s.level = level;
            const auto score = makeScore (s, rng);
            REQUIRE (score.events.size() == 8);
            for (const auto& e : score.events)
            {
                REQUIRE (e.notes.size() >= 3);
                bool thirds = true;
                for (std::size_t k = 1; k < e.notes.size(); ++k)
                    thirds = thirds && e.notes[k].diatonicIndex() - e.notes[k - 1].diatonicIndex() == 2;
                if (level <= 2)
                    REQUIRE (thirds);
                inverted = inverted || ! thirds;
                if (e.notes.size() == 4)
                {
                    REQUIRE (level >= 4);
                    seventh = true;
                }
                raised = raised || std::any_of (e.printed.begin(), e.printed.end(), [] (const auto& p) { return p.has_value(); });
            }
        }
    CHECK (inverted);
    CHECK (seventh);
    CHECK (raised);
}

TEST_CASE ("Sight reading: imposed key, grand staff and mixed clefs")
{
    std::mt19937 rng { 11 };
    Settings s;
    s.level = 1;
    s.key = SpelledKey { { Letter::E, -1 }, 0 }; // E flat major
    s.clef = Clef::grand;
    std::set<int> staves;
    for (int i = 0; i < 10; ++i)
    {
        const auto score = makeScore (s, rng);
        CHECK (score.key.signature().fifths() == -3);
        REQUIRE (score.staves == std::vector<Clef> { Clef::treble, Clef::bass });
        for (const auto& e : score.events)
        {
            staves.insert (e.staff);
            if (e.notes[0].pitch.letter == Letter::E)
                CHECK (e.notes[0].pitch.alter == -1);
        }
    }
    CHECK (staves.size() == 2);

    s.clef = Clef::mixed;
    std::set<Clef> clefs;
    for (int i = 0; i < 60; ++i)
        clefs.insert (makeScore (s, rng).staves.at (0));
    CHECK (clefs == std::set<Clef> { Clef::treble, Clef::bass, Clef::alto, Clef::tenor });
}

TEST_CASE ("Sight reading: accidentals last until the bar line")
{
    const auto fSharp = note (Letter::F, 1, 4), f = note (Letter::F, 0, 4), highF = note (Letter::F, 0, 5);
    auto score = lineOf ({ event (0, 12, { fSharp }), event (12, 12, { fSharp }), event (24, 12, { highF }), event (36, 12, { f }),
                           event (48, 12, { f }), event (60, 12, { fSharp }) });
    writeAccidentals (score);
    CHECK (score.events[0].printed[0] == 1);
    CHECK_FALSE (score.events[1].printed[0].has_value()); // still sharp
    CHECK_FALSE (score.events[2].printed[0].has_value()); // another octave is not concerned
    CHECK (score.events[3].printed[0] == 0);              // natural sign
    CHECK_FALSE (score.events[4].printed[0].has_value()); // new bar
    CHECK (score.events[5].printed[0] == 1);

    // In G major the F sharp is in the signature.
    score.key = SpelledKey { { Letter::G, 0 }, 0 };
    writeAccidentals (score);
    CHECK_FALSE (score.events[0].printed[0].has_value());
    CHECK (score.events[4].printed[0] == 0);
}

TEST_CASE ("Sight reading: misread positions come back more often")
{
    const int target = note (Letter::F, 0, 5).diatonicIndex();
    ear::Stats stats;
    for (int i = 0; i < 12; ++i)
        stats.record (positionId (target), {});
    Settings s;
    s.level = 2;
    const auto count = [&] (const ear::Stats* st)
    {
        std::mt19937 rng { 5 };
        int n = 0;
        for (int i = 0; i < 200; ++i)
            for (const auto& e : makeScore (s, rng, st).events)
                n += e.notes[0].diatonicIndex() == target ? 1 : 0;
        return n;
    };
    CHECK (count (&stats) > count (nullptr) * 5 / 4);
}

TEST_CASE ("Sight reading at one's own pace")
{
    const auto score = lineOf ({ event (0, 12, { note (Letter::C, 0, 4) }), event (12, 12, {}),
                                 event (24, 24, { note (Letter::E, 0, 4), note (Letter::G, 0, 4) }) });
    StepRun run (score);
    CHECK (run.play (62).mistake);
    CHECK (run.lastWrong() == 62);
    CHECK (run.play (72).mistake); // wrong octave
    CHECK (run.play (60).eventDone);
    CHECK (run.current() == 2); // the rest is skipped
    CHECK_FALSE (run.lastWrong().has_value());

    auto o = run.play (67);
    CHECK_FALSE (o.mistake);
    CHECK_FALSE (o.eventDone);
    CHECK (run.isStruck (1));
    CHECK_FALSE (run.play (67).mistake); // struck again: harmless
    o = run.play (64);
    CHECK (o.finished);
    CHECK (run.mistakes (0) == 2);
    CHECK (run.correctCount() == 1);
    CHECK_FALSE (run.play (60).mistake); // over

    StepRun anyOctave (score, false);
    CHECK (anyOctave.play (36).eventDone);
}

TEST_CASE ("Sight reading in time")
{
    auto score = lineOf ({ event (0, 12, { note (Letter::C, 0, 4) }), event (12, 12, { note (Letter::D, 0, 4) }),
                           event (24, 12, { note (Letter::E, 0, 4) }), event (36, 12, { note (Letter::F, 0, 4) }) });
    TimedRun run (score, 4.0);
    CHECK (run.play (60, 1.0) == 0);
    CHECK (run.play (61, 11.0) == 1); // in time, wrong key
    CHECK (run.play (64, 18.0) == -1); // between two notes
    run.advance (29.0);
    CHECK (run.play (65, 35.0) == 3);
    CHECK (run.result (0).verdict == Verdict::correct);
    CHECK (run.result (1).verdict == Verdict::wrongNote);
    CHECK (run.result (2).verdict == Verdict::missed);
    CHECK (run.result (3).offset == Catch::Approx (-1.0));
    CHECK (run.correctCount() == 2);
    CHECK (run.extraNotes() == 1);
    CHECK (run.meanOffset() == Catch::Approx (0.0));

    // Two notes in reach: the pitch decides, not the nearest one.
    TimedRun wide (score, 8.0);
    CHECK (wide.play (62, 5.0) == 1);

    // Rhythm alone: any key.
    score.exercise = Exercise::rhythm;
    TimedRun rhythm (score, 4.0);
    CHECK (rhythm.play (30, 0.5) == 0);
    CHECK (rhythm.result (0).verdict == Verdict::correct);
}

TEST_CASE ("Sight reading: every choice has a name and an explanation")
{
    for (const auto e : kExercises)
    {
        CHECK_FALSE (exerciseName (e).empty());
        CHECK_FALSE (exerciseDescription (e).empty());
        for (int level = 1; level <= kNumLevels; ++level)
            CHECK_FALSE (levelDescription (e, level).empty());
    }
    for (const auto c : kClefs)
    {
        CHECK_FALSE (clefName (c).empty());
        CHECK_FALSE (clefDescription (c).empty());
    }
}
