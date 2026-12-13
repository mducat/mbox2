#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/EarTraining.h"

#include <algorithm>
#include <set>

using namespace mbox::theory;
using namespace mbox::theory::ear;

namespace
{
    std::vector<std::string> ids (const std::vector<Answer>& answers)
    {
        std::vector<std::string> out;
        for (const auto& a : answers)
            out.push_back (a.id);
        return out;
    }

    bool hasId (const std::vector<Answer>& answers, const std::string& id)
    {
        return std::any_of (answers.begin(), answers.end(), [&] (const Answer& a) { return a.id == id; });
    }

    std::vector<int> allNotes (const std::vector<Sound>& sounds)
    {
        std::vector<int> out;
        for (const auto& s : sounds)
            out.insert (out.end(), s.notes.begin(), s.notes.end());
        return out;
    }
} // namespace

TEST_CASE ("Interval names, in 12-TET and N-TET")
{
    CHECK (intervalName (7, 12) == "quinte juste");
    CHECK (intervalName (3, 12) == "tierce mineure");
    CHECK (intervalName (4, 12) == "tierce majeure");
    CHECK (intervalName (6, 12) == "triton");
    CHECK (intervalName (10, 12) == "septième mineure");
    CHECK (intervalName (12, 12) == "octave");
    CHECK (intervalName (6, 19) == "tierce majeure");     // 379 cents
    CHECK (intervalName (11, 19) == "quinte juste");      // 695 cents
    CHECK (intervalName (9, 31) == "tierce neutre");      // 348 cents
    CHECK (intervalName (7, 24) == "tierce neutre");      // 350 cents
    CHECK (intervalName (1, 24) == "quart de ton");
}

TEST_CASE ("Interval answers by level")
{
    CHECK (ids (answersFor (Exercise::interval, 12, 1)) == std::vector<std::string> { "i4", "i5", "i7", "i12" });
    CHECK (answersFor (Exercise::interval, 12, 2).size() == 8);
    CHECK (answersFor (Exercise::interval, 12, 3).size() == 12);
    CHECK (levelCount (Exercise::interval, 12) == 3);

    // 19-TET: the same intervals at their own steps (major third = 6 steps, fifth = 11, octave = 19).
    CHECK (ids (answersFor (Exercise::interval, 19, 1)) == std::vector<std::string> { "i6", "i8", "i11", "i19" });

    // 31-TET microtonal level: neutral third (9 steps), quarter tone...
    REQUIRE (levelCount (Exercise::interval, 31) == 4);
    const auto micro = answersFor (Exercise::interval, 31, 4);
    CHECK (hasId (micro, "i9"));
    CHECK (! hasId (answersFor (Exercise::interval, 31, 3), "i9"));
    CHECK (micro.size() == 24);

    const auto fifth = answersFor (Exercise::interval, 12, 1)[2];
    CHECK (fifth.label == "Quinte juste");
    CHECK (fifth.steps == std::vector<int> { 7 });
}

TEST_CASE ("Chord answers, microtonal chords only where the tuning has them")
{
    CHECK (ids (answersFor (Exercise::chord, 12, 1)) == std::vector<std::string> { "c:major", "c:minor" });
    CHECK (answersFor (Exercise::chord, 12, 3).size() == 12);
    CHECK (levelCount (Exercise::chord, 12) == 3);

    // 31-TET: the neutral triad is 0 9 18.
    const auto chords31 = answersFor (Exercise::chord, 31, 4);
    const auto neutral = std::find_if (chords31.begin(), chords31.end(), [] (const Answer& a) { return a.id == "c:neutral"; });
    REQUIRE (neutral != chords31.end());
    CHECK (neutral->steps == std::vector<int> { 0, 9, 18 });
    CHECK (hasId (chords31, "c:harm7"));

    // 19-TET: its "neutral third" is its major third, so no neutral triad.
    CHECK (! hasId (answersFor (Exercise::chord, 19, 4), "c:neutral"));

    // Every answer of a tuning is a distinct chord.
    std::set<std::vector<int>> distinct;
    for (const auto& a : chords31)
        CHECK (distinct.insert (a.steps).second);
}

TEST_CASE ("Interval questions")
{
    std::mt19937 rng (42);
    Settings s;
    s.exercise = Exercise::interval;
    s.level = 3;
    for (const auto direction : { Direction::ascending, Direction::descending, Direction::harmonic })
    {
        s.direction = direction;
        for (int i = 0; i < 30; ++i)
        {
            const auto q = makeQuestion (s, rng);
            REQUIRE (q.choices.size() == 12);
            const int steps = q.answer().steps[0];
            const auto notes = allNotes (q.sounds);
            REQUIRE (notes.size() == 2);
            CHECK (std::abs (notes[1] - notes[0]) == steps);
            if (direction == Direction::ascending)
                CHECK (notes[1] > notes[0]);
            if (direction == Direction::descending)
                CHECK (notes[1] < notes[0]);
            if (direction == Direction::harmonic)
                CHECK (q.sounds.size() == 1);
            CHECK (notes[0] >= 48);
            CHECK (notes[1] <= 84);
            CHECK (q.context.empty());
        }
    }
}

TEST_CASE ("Other choices sound like the question")
{
    std::mt19937 rng (7);
    Settings s;
    s.exercise = Exercise::interval;
    s.level = 2;
    s.direction = Direction::descending;
    const auto q = makeQuestion (s, rng);
    for (int i = 0; i < static_cast<int> (q.choices.size()); ++i)
    {
        const auto notes = allNotes (soundsFor (q, i));
        REQUIRE (notes.size() == 2);
        CHECK (notes[1] == q.root);                                // same lower note
        CHECK (notes[0] - notes[1] == q.choices[static_cast<std::size_t> (i)].steps[0]);
    }
    CHECK (allNotes (soundsFor (q, q.correct)) == allNotes (q.sounds));
}

TEST_CASE ("Chord questions, with inversions, in 31-TET")
{
    std::mt19937 rng (3);
    Settings s;
    s.exercise = Exercise::chord;
    s.divisions = 31;
    s.level = 4;
    s.inversions = true;
    for (int i = 0; i < 40; ++i)
    {
        const auto q = makeQuestion (s, rng);
        const auto& a = q.answer();
        auto notes = q.sounds.back().notes;
        REQUIRE (notes.size() == a.steps.size());
        // Same pitch classes as the chord, whatever the inversion.
        std::set<int> expected, got;
        for (const int st : a.steps)
            expected.insert (modN (q.root + st, 31));
        for (const int n : notes)
            got.insert (modN (n, 31));
        CHECK (expected == got);
        CHECK (std::is_sorted (notes.begin(), notes.end()));
    }
}

TEST_CASE ("Degree questions: a cadence, then a note of the key")
{
    std::mt19937 rng (11);
    Settings s;
    s.exercise = Exercise::degree;
    s.level = 2;
    s.tonic = PitchClass (2); // D major
    for (int i = 0; i < 20; ++i)
    {
        const auto q = makeQuestion (s, rng);
        REQUIRE (q.context.size() == 4);
        REQUIRE (q.choices.size() == 7);
        CHECK (modN (q.root, 12) == 2);
        // The context ends on the tonic chord, with the tonic in the bass.
        CHECK (modN (q.context.back().notes.front(), 12) == 2);
        CHECK (q.sounds.size() == 1);
        CHECK (q.sounds[0].notes[0] == q.root + q.answer().steps[0]);
        CHECK (q.contextBeats() > 4.0);
    }

    // Minor: degree 3 is the minor third, 6 the minor sixth.
    s.minor = true;
    const auto q = makeQuestion (s, rng);
    CHECK (q.choices[2].steps == std::vector<int> { 3 });
    CHECK (q.choices[5].steps == std::vector<int> { 8 });
    CHECK (q.choices[6].label == "7 (sous-tonique)");

    // Chromatic and microtonal levels in 31-TET.
    s.divisions = 31;
    s.tonic = PitchClass (0, 31);
    s.level = 4;
    const auto micro = makeQuestion (s, rng);
    CHECK (micro.choices.size() == 24);
    CHECK (micro.choices.front().steps == std::vector<int> { 0 });
}

TEST_CASE ("Cadences end as they should")
{
    std::mt19937 rng (5);
    Settings s;
    s.exercise = Exercise::cadence;
    s.level = 3;
    std::set<std::string> seen;
    for (int i = 0; i < 60; ++i)
    {
        const auto q = makeQuestion (s, rng);
        REQUIRE (q.sounds.size() == 4);
        seen.insert (q.answer().id);
        const auto& last = q.sounds.back().notes;
        REQUIRE (last.size() == 4);
        const int bass = modN (last.front(), 12);
        std::set<int> pcs;
        for (const int n : last)
            pcs.insert (modN (n, 12));
        switch (q.answer().cadence)
        {
            case Cadence::perfect:
            case Cadence::plagal:    CHECK (bass == 0); CHECK (pcs == std::set<int> { 0, 4, 7 }); break;
            case Cadence::imperfect: CHECK (bass == 4); CHECK (pcs == std::set<int> { 0, 4, 7 }); break;
            case Cadence::half:      CHECK (bass == 7); CHECK (pcs == std::set<int> { 7, 11, 2 }); break;
            case Cadence::deceptive: CHECK (bass == 9); CHECK (pcs == std::set<int> { 9, 0, 4 }); break;
            case Cadence::phrygian:  CHECK (bass == 7); CHECK (pcs == std::set<int> { 7, 11, 2 }); break;
        }
        // Voice leading: the upper voices move little between the last two chords.
        const auto& before = q.sounds[2].notes;
        for (std::size_t v = 1; v < 4; ++v)
            CHECK (std::abs (last[v] - before[v]) <= 5);
    }
    CHECK (seen.size() == 6);

    // Phrygian: iv6 has the minor third of iv (Ab in C) in the bass.
    Question q;
    q.exercise = Exercise::cadence;
    q.choices = answersFor (Exercise::cadence, 12, 3);
    q.root = 60;
    const auto phrygian = soundsFor (q, 5);
    CHECK (modN (phrygian[2].notes.front(), 12) == 8);
}

TEST_CASE ("Adaptive statistics")
{
    Stats stats;
    CHECK (stats.weight ("i7") > 2.5);
    for (int i = 0; i < 10; ++i)
        stats.record ("i7", "i7");
    stats.record ("i5", "i7");
    stats.record ("i5", "i7");
    CHECK (stats.total() == 12);
    CHECK (stats.correct() == 10);
    CHECK (stats.streak() == 0);
    CHECK (stats.bestStreak() == 10);
    CHECK (stats.weight ("i7") < 1.5);
    CHECK (stats.weight ("i5") > 3.5);
    const auto conf = stats.confusions();
    REQUIRE (conf.size() == 1);
    CHECK (conf[0].first == std::pair<std::string, std::string> { "i5", "i7" });
    CHECK (conf[0].second == 2);

    // Missed answers come back more often.
    std::mt19937 rng (1);
    Settings s;
    s.level = 1;
    int fourths = 0;
    for (int i = 0; i < 400; ++i)
        fourths += makeQuestion (s, rng, &stats).answer().id == "i5" ? 1 : 0;
    CHECK (fourths > 400 / 4 + 20);

    stats.reset();
    CHECK (stats.total() == 0);
}

TEST_CASE ("Cadence numerals and simple roots in N-TET")
{
    CHECK (cadenceNumerals (Cadence::half, false) == "I – vi – IV – V");
    CHECK (cadenceNumerals (Cadence::deceptive, true) == "i – iv – V – VI");
    CHECK (cadenceNumerals (Cadence::phrygian, false) == "i – VI – iv6 – V");

    // Roots fall on the 12 usual pitch classes of the tuning (no "A½b" root in 31-TET).
    std::mt19937 rng (9);
    Settings s;
    s.exercise = Exercise::chord;
    s.divisions = 31;
    s.level = 4;
    std::set<int> usual;
    for (int semis = 0; semis < 12; ++semis)
        usual.insert (edo::fromSemitones (semis, 31));
    for (int i = 0; i < 50; ++i)
        CHECK (usual.count (modN (makeQuestion (s, rng).root, 31)) == 1);
}
