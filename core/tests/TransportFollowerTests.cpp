#include <mbox/sound/TransportFollower.h>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace mbox::sound;
using Catch::Approx;

namespace
{
constexpr double kRate = 48000.0;

/** One note per quarter, its frequency 100 + index. */
Sequence quarters (int count, double length = 0.9)
{
    Sequence s;
    for (int i = 0; i < count; ++i)
    {
        SequenceEvent e;
        e.start = i;
        e.length = length;
        e.note.frequencyHz = 100.0 + i;
        s.events.push_back (e);
    }
    s.length = count;
    return s;
}

struct Played
{
    int index;
    std::int64_t at, length;
};

/** A host: runs blocks and keeps the notes on its own clock. */
struct Host
{
    TransportFollower follower;
    TransportBlock block { true, 0.0, 120.0 };
    std::int64_t clock = 0;
    int cuts = 0;
    std::vector<Played> played;

    void run (const Sequence* s, int samples)
    {
        follower.process (block, s, kRate, samples, [&] { ++cuts; },
                          [&] (const NoteEvent& n) { played.push_back ({ static_cast<int> (std::lround (n.frequencyHz - 100.0)), clock + n.startSample, n.lengthSamples }); });
        clock += samples;
        if (block.playing)
            block.position += samples * block.bpm / (60.0 * kRate);
    }
    void runFor (const Sequence& s, std::int64_t samples, int size)
    {
        for (const auto end = clock + samples; clock < end;)
            run (&s, static_cast<int> (std::min<std::int64_t> (size, end - clock)));
    }
};
} // namespace

TEST_CASE ("Follower: notes fall on the sample of the host's beats, whatever the block size", "[transport]")
{
    const auto s = quarters (8);
    for (const int size : { 1, 64, 441, 512, 4096, 100000 })
    {
        Host h;
        h.runFor (s, 8 * 24000 + 5000, size); // 120 BPM: a quarter = 24000 samples
        REQUIRE (h.played.size() == 8);
        for (int i = 0; i < 8; ++i)
        {
            CHECK (h.played[(std::size_t) i].index == i);
            CHECK (std::abs (h.played[(std::size_t) i].at - i * 24000) <= 1);
            CHECK (h.played[(std::size_t) i].length == 21600);
        }
        CHECK (h.cuts == 1); // the start
    }
}

TEST_CASE ("Follower: silent while the host is stopped, cut when it stops", "[transport]")
{
    const auto s = quarters (8);
    Host h;
    h.block.playing = false;
    h.runFor (s, 48000, 512);
    CHECK (h.played.empty());
    CHECK (h.cuts == 0);
    h.block.playing = true;
    h.runFor (s, 48000, 512);
    CHECK (h.played.size() == 2);
    h.block.playing = false;
    h.runFor (s, 48000, 512);
    CHECK (h.played.size() == 2);
    CHECK (h.cuts == 2);
}

TEST_CASE ("Follower: starts from the host's position and follows its jumps", "[transport]")
{
    const auto s = quarters (8);
    Host h;
    h.block.position = 2.5;
    h.runFor (s, 24000, 512); // 2.5 -> 3.5
    REQUIRE (h.played.size() == 1);
    CHECK (h.played[0].index == 3);
    CHECK (std::abs (h.played[0].at - 12000) <= 1);

    h.block.position = 6.0;
    h.runFor (s, 12000, 512);
    REQUIRE (h.played.size() == 2);
    CHECK (h.played[1].index == 6);
    CHECK (h.cuts == 2);

    h.block.position = 0.0; // back
    h.runFor (s, 12000, 512);
    REQUIRE (h.played.size() == 3);
    CHECK (h.played[2].index == 0);
}

TEST_CASE ("Follower: tempo changes are followed", "[transport]")
{
    const auto s = quarters (8);
    Host h;
    h.runFor (s, 48000, 480); // quarters 0, 1
    h.block.bpm = 60.0;
    h.runFor (s, 96000, 480); // quarters 2, 3
    REQUIRE (h.played.size() == 4);
    CHECK (std::abs (h.played[2].at - 48000) <= 1);
    CHECK (std::abs (h.played[3].at - 96000) <= 1);
    CHECK (h.played[3].length == 43200);
}

TEST_CASE ("Follower: a host that rounds its position makes no double or missing note", "[transport]")
{
    const auto s = quarters (32);
    Host h;
    double exact = 0.0;
    for (int i = 0; exact < 31.9; ++i)
    {
        // Position rounded to a 96th of a quarter, as from a tick clock.
        h.block.position = std::floor (exact * 96.0) / 96.0;
        h.run (&s, 256);
        exact += 256 * 120.0 / (60.0 * kRate);
    }
    REQUIRE (h.played.size() == 32);
    for (int i = 0; i < 32; ++i)
        CHECK (h.played[(std::size_t) i].index == i);
    CHECK (h.cuts == 1);
}

TEST_CASE ("Follower: host loop, cut at a block boundary or inside a block", "[transport]")
{
    const auto s = quarters (8, 2.0);

    SECTION ("inside a block")
    {
        Host h;
        h.block.looping = true;
        h.block.loopStart = 0.0;
        h.block.loopEnd = 4.0;
        for (int i = 0; i < 400; ++i)
        {
            h.run (&s, 1000);
            if (h.block.position >= 4.0)
                h.block.position -= 4.0;
        }
        // 400000 samples = 16.67 quarters
        REQUIRE (h.played.size() == 17);
        for (int i = 0; i < 17; ++i)
        {
            CHECK (h.played[(std::size_t) i].index == i % 4);
            CHECK (std::abs (h.played[(std::size_t) i].at - i * 24000) <= 1);
        }
        CHECK (h.cuts == 1);
        CHECK (std::abs (h.played[3].length - 24000) <= 1); // not past the end of the loop
        CHECK (h.played[0].length == 48000);
    }
    SECTION ("at a block boundary, without loop points")
    {
        Host h;
        for (int turn = 0; turn < 3; ++turn)
        {
            h.block.position = 0.0;
            h.runFor (s, 4 * 24000, 500);
        }
        REQUIRE (h.played.size() == 12);
        CHECK (h.played[4].index == 0);
        CHECK (h.played[4].at == 96000);
        CHECK (h.cuts == 3);
    }
}

TEST_CASE ("Follower: origin and loop of the sequence", "[transport]")
{
    auto s = quarters (3);
    s.origin = 4.0;

    SECTION ("once")
    {
        Host h;
        h.block.position = -1.0; // pre-roll
        h.runFor (s, 12 * 24000, 512);
        REQUIRE (h.played.size() == 3);
        CHECK (std::abs (h.played[0].at - 5 * 24000) <= 1);
        CHECK (s.localPosition (3.9) == -1.0);
        CHECK (s.localPosition (5.0) == Approx (1.0));
        CHECK (s.localPosition (7.0) == -1.0);
    }
    SECTION ("repeated")
    {
        s.loop = true;
        Host h;
        h.runFor (s, 13 * 24000, 512);
        REQUIRE (h.played.size() == 9);
        for (int i = 0; i < 9; ++i)
            CHECK (h.played[(std::size_t) i].index == i % 3);
        CHECK (s.localPosition (11.5) == Approx (1.5));
    }
    SECTION ("repeated, shorter than a block")
    {
        s.loop = true;
        Host h;
        h.run (&s, 13 * 24000);
        CHECK (h.played.size() == 9);
    }
}

TEST_CASE ("Follower: a sequence missing for one block is caught up", "[transport]")
{
    const auto s = quarters (4);
    Host h;
    h.run (nullptr, 512);
    h.runFor (s, 48000, 512);
    REQUIRE (h.played.size() == 3);
    CHECK (h.played[0].index == 0);
    CHECK (h.played[0].at == 512); // late by the missing block, not lost
    CHECK (h.cuts == 1);
}

TEST_CASE ("Follower: strum delay does not depend on the tempo", "[transport]")
{
    auto s = quarters (1);
    s.events[0].delaySeconds = 0.01;
    for (const double bpm : { 60.0, 180.0 })
    {
        Host h;
        h.block.bpm = bpm;
        h.run (&s, 512);
        REQUIRE (h.played.size() == 1);
        CHECK (h.played[0].at == 480);
    }
}
