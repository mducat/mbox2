#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Meter.h"

#include <numeric>

using namespace mbox::theory;

namespace
{
    std::vector<int> lengths (const std::vector<NoteValue>& values)
    {
        std::vector<int> l;
        for (const auto& v : values)
            l.push_back (v.ticks);
        return l;
    }
} // namespace

TEST_CASE ("Time signatures: bars and beats", "[meter]")
{
    const TimeSignature common;
    CHECK (common.barTicks() == 48);
    CHECK (common.beatTicks() == 12);
    CHECK (common.beatsPerBar() == 4);
    CHECK_FALSE (common.isCompound());

    const TimeSignature waltz { 3, 4 };
    CHECK (waltz.barTicks() == 36);
    CHECK (waltz.beatsPerBar() == 3);

    const TimeSignature sixEight { 6, 8 };
    CHECK (sixEight.isCompound());
    CHECK (sixEight.unitTicks() == 6);
    CHECK (sixEight.barTicks() == 36);
    CHECK (sixEight.beatTicks() == 18);
    CHECK (sixEight.beatsPerBar() == 2);

    const TimeSignature twelveEight { 12, 8 };
    CHECK (twelveEight.beatsPerBar() == 4);

    const TimeSignature threeEight { 3, 8 };
    CHECK_FALSE (threeEight.isCompound());
    CHECK (threeEight.beatsPerBar() == 3);

    const TimeSignature sevenEight { 7, 8 };
    CHECK_FALSE (sevenEight.isCompound());
    CHECK (sevenEight.barTicks() == 42);

    const TimeSignature cut { 2, 2 };
    CHECK (cut.beatTicks() == 24);
}

TEST_CASE ("Time signatures: text", "[meter]")
{
    CHECK (TimeSignature { 6, 8 }.text() == "6/8");
    CHECK (TimeSignature::fromText ("3/4") == TimeSignature { 3, 4 });
    CHECK (TimeSignature::fromText (" 12 / 8 ") == TimeSignature { 12, 8 });
    CHECK (TimeSignature::fromText ("3/5") == TimeSignature {});
    CHECK (TimeSignature::fromText ("abc") == TimeSignature {});
    CHECK (TimeSignature::fromText ("") == TimeSignature {});
    for (const auto& t : commonTimeSignatures())
        CHECK (t.isValid());
}

TEST_CASE ("Note values", "[meter]")
{
    CHECK (noteValueOf (12) == NoteValue { 12, 12, 0, false });
    CHECK (noteValueOf (36) == NoteValue { 36, 24, 1, false });
    CHECK (noteValueOf (4) == NoteValue { 4, 6, 0, true });
    CHECK (noteValueOf (8) == NoteValue { 8, 12, 0, true });
    CHECK (noteValueOf (5).ticks == 0);
    CHECK (noteValueName (18) == "noire pointée");
    CHECK (noteValueName (4) == "croche de triolet");
    CHECK (noteValueName (48) == "ronde");
    CHECK (noteValueName (7).empty());
}

TEST_CASE ("Durations are split at bar lines and into writable values", "[meter]")
{
    const TimeSignature common;
    CHECK (lengths (splitDuration (0, 48, common)) == std::vector<int> { 48 });
    CHECK (lengths (splitDuration (0, 96, common)) == std::vector<int> { 48, 48 });
    CHECK (lengths (splitDuration (0, 36, common)) == std::vector<int> { 36 });
    // Five beats: a whole note tied to a quarter over the bar line.
    CHECK (lengths (splitDuration (0, 60, common)) == std::vector<int> { 48, 12 });
    // A half note starting on beat 4 is tied over the bar line.
    CHECK (lengths (splitDuration (36, 24, common)) == std::vector<int> { 12, 12 });

    const TimeSignature waltz { 3, 4 };
    // A 4/4 chord in 3/4: a dotted half tied to a quarter.
    CHECK (lengths (splitDuration (0, 48, waltz)) == std::vector<int> { 36, 12 });
    CHECK (lengths (splitDuration (36, 36, waltz)) == std::vector<int> { 36 });

    const TimeSignature sixEight { 6, 8 };
    CHECK (lengths (splitDuration (0, 36, sixEight)) == std::vector<int> { 36 });
    CHECK (lengths (splitDuration (0, 18, sixEight)) == std::vector<int> { 18 });
    CHECK (lengths (splitDuration (18, 18, sixEight)) == std::vector<int> { 18 });

    // Triplets: three eighth-note triplets fill a quarter.
    CHECK (lengths (splitDuration (0, 4, common)) == std::vector<int> { 4 });
    CHECK (lengths (splitDuration (4, 8, common)) == std::vector<int> { 8 });

    // Every split adds up, whatever the start and length.
    for (const auto& meter : commonTimeSignatures())
        for (int start = 0; start < 50; start += 1)
            for (int length = 1; length < 100; length += 1)
            {
                const auto pieces = splitDuration (start, length, meter);
                int sum = 0;
                for (const auto& p : pieces)
                    sum += p.ticks;
                REQUIRE (sum == length);
            }
}
