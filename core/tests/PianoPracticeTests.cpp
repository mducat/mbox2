#include <mbox/theory/PianoPractice.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace mbox::theory::practice;
using Catch::Approx;

namespace
{

Note note (int key, double start, double end, Part part = Part::melody)
{
    Note n;
    n.key = n.pitch = key;
    n.start = start;
    n.end = end;
    n.part = part;
    return n;
}

Hand handOf (const std::vector<Note>& notes, int key)
{
    for (const auto& n : notes)
        if (n.key == key)
            return n.hand;
    FAIL ("no such key " << key);
    return Hand::left;
}

} // namespace

TEST_CASE ("Doubled and repeated keys are struck as on a piano", "[practice]")
{
    const auto notes = prepare ({ note (64, 1.0, 2.0), note (60, 0.0, 1.5, Part::chords), note (60, 0.00001, 0.5), note (60, 1.0, 2.0, Part::chords) });
    REQUIRE (notes.size() == 3);
    CHECK (notes[0].part == Part::melody); // shared with the chord
    CHECK (notes[0].end == Approx (1.0));  // released before the next one
    CHECK (notes[1].key == 60);
    CHECK (notes[2].key == 64);
}

TEST_CASE ("Hands", "[practice]")
{
    SECTION ("a waltz: the left hand jumps from the bass to the chord")
    {
        const auto notes = prepare ({ note (43, 0, 3, Part::bass), note (59, 1, 3, Part::chords), note (62, 1, 3, Part::chords),
                                      note (66, 1, 3, Part::chords), note (78, 1, 2) });
        for (const int key : { 43, 59, 62, 66 })
            CHECK (handOf (notes, key) == Hand::left);
        CHECK (handOf (notes, 78) == Hand::right);
    }
    SECTION ("what the left hand can't reach from the bass goes to the right one")
    {
        const auto notes = prepare ({ note (43, 0, 1, Part::bass), note (50, 0, 1, Part::chords), note (67, 0, 1, Part::chords), note (71, 0, 1) });
        CHECK (handOf (notes, 50) == Hand::left);
        CHECK (handOf (notes, 67) == Hand::right);
    }
    SECTION ("a high chord while the melody rests")
    {
        const auto notes = prepare ({ note (72, 0, 1), note (64, 1, 2, Part::chords), note (67, 1, 2, Part::chords) });
        CHECK (handOf (notes, 64) == Hand::right);
    }
    SECTION ("chords alone")
    {
        const auto notes = prepare ({ note (48, 0, 1, Part::chords), note (64, 0, 1, Part::chords), note (67, 0, 1, Part::chords) });
        CHECK (handOf (notes, 48) == Hand::left);
        CHECK (handOf (notes, 64) == Hand::right);
    }
}

TEST_CASE ("In tempo: right, early, wrong and missed notes", "[practice]")
{
    const auto notes = prepare ({ note (60, 0, 1), note (62, 1, 2), note (64, 2, 3), note (40, 0, 3, Part::bass) });
    Run::Settings settings;
    settings.hands = Hands::right;
    settings.tolerance = 0.15;
    Run run (notes, settings);
    REQUIRE (run.total() == 3);
    CHECK (run.result (0).verdict == Verdict::notAsked); // the bass

    CHECK (run.strike (70, -1.0).answer == Run::Answer::ignored); // trying a key during the count-in
    CHECK_FALSE (run.anythingPlayed());
    CHECK (run.strike (60, 0.02).answer == Run::Answer::right);
    CHECK (run.strike (61, 0.9).answer == Run::Answer::wrong);
    const auto early = run.strike (62, 0.86);
    REQUIRE (early.answer == Run::Answer::right);
    CHECK (run.result (early.note).offset == Approx (-0.14));
    CHECK (run.result (early.note).quality < 0.6);
    run.advance (2.1);
    CHECK_FALSE (run.finished());
    run.advance (2.2);
    CHECK (run.finished());
    CHECK (run.count (Verdict::hit) == 2);
    CHECK (run.count (Verdict::missed) == 1);
    CHECK (run.strike (64, 2.3).answer == Run::Answer::wrong); // too late
    CHECK (run.wrongKeys() == 2);
    CHECK (run.score() == Approx (100.0 * (1.0 + run.result (early.note).quality) / 5.0));
}

TEST_CASE ("A perfect run scores 100", "[practice]")
{
    const auto notes = prepare ({ note (60, 0, 1), note (60, 1, 2), note (60, 2, 3), note (48, 2, 3, Part::bass) });
    Run run (notes, {});
    for (const auto& n : notes)
        CHECK (run.strike (n.key, n.start).answer == Run::Answer::right);
    CHECK (run.score() == Approx (100.0));
}

TEST_CASE ("The last notes of a rolled chord are not late", "[practice]")
{
    auto high = note (67, 0, 1, Part::chords);
    high.rollDelay = 0.2;
    Run run (prepare ({ note (48, 0, 1, Part::bass), high }), {});
    run.advance (0.3);
    const auto s = run.strike (67, 0.3);
    REQUIRE (s.answer == Run::Answer::right);
    CHECK (run.result (s.note).offset == Approx (0.1));
}

TEST_CASE ("Waiting for the right keys", "[practice]")
{
    const auto notes = prepare ({ note (60, 0, 1), note (64, 0, 1), note (67, 1, 2) });
    Run::Settings settings;
    settings.waits = true;
    Run run (notes, settings);
    CHECK (run.waitsAt() == 0.0);
    CHECK (run.expected() == std::vector<int> { 0, 1 });
    run.advance (100.0); // nothing is missed
    CHECK (run.strike (60, 5.0).answer == Run::Answer::right);
    CHECK (run.waitsAt() == 0.0);
    CHECK (run.strike (60, 5.0).answer == Run::Answer::ignored); // again
    CHECK (run.strike (62, 5.0).answer == Run::Answer::wrong);
    CHECK (run.strike (64, 6.0).answer == Run::Answer::right);
    CHECK (run.waitsAt() == 1.0);
    CHECK (run.strike (67, 7.0).answer == Run::Answer::right);
    CHECK (run.finished());
    CHECK_FALSE (run.waitsAt());
    CHECK (run.cleanCount() == 2); // the E came after a wrong key
}

TEST_CASE ("Another octave, and a passage", "[practice]")
{
    const auto notes = prepare ({ note (60, 0, 1), note (62, 1, 2), note (64, 2, 3) });
    Run::Settings settings;
    settings.from = 1.0;
    settings.to = 2.0;
    settings.exactOctave = false;
    Run run (notes, settings);
    CHECK (run.total() == 1);
    CHECK (run.strike (74, 1.0).answer == Run::Answer::right);

    settings.exactOctave = true;
    CHECK (Run (notes, settings).strike (74, 1.0).answer == Run::Answer::wrong);
}

TEST_CASE ("Slower practice leaves more real time, but not more of the piece", "[practice]")
{
    CHECK (toleranceSeconds (1.0) == Approx (0.15));
    CHECK (toleranceSeconds (0.5) / 0.5 > 0.2);
    CHECK (toleranceSeconds (0.1) / 0.1 == Approx (0.4));
    CHECK (toleranceSeconds (0.1) < toleranceSeconds (0.5));
}
