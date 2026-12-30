#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/StaffRhythm.h"

using namespace mbox::theory;

namespace
{
    using Notes = std::vector<int>;
    using Stem = StaffSymbol::Stem;
}

TEST_CASE ("Staff rhythm: a broken chord is beamed by beat", "[staff-rhythm]")
{
    std::vector<StruckChord> eighths;
    for (int i = 0; i < 6; ++i)
        eighths.push_back ({ 6 * i, 6, { 48 + i } });
    const auto r = writeStaffRhythm (eighths, 48, {});
    REQUIRE (r.symbols.size() == 6);
    CHECK (r.symbols[0].beam == r.symbols[1].beam);
    CHECK (r.symbols[1].beam != r.symbols[2].beam);
    CHECK (r.symbols[0].stem == Stem::free);
    REQUIRE (r.rests.size() == 1); // the last beat
    CHECK (r.rests[0].start == 36);
    CHECK (r.rests[0].value.ticks == 12);

    // 6/8: by three.
    const auto compound = writeStaffRhythm (eighths, 36, { 6, 8 });
    CHECK (compound.symbols[0].beam == compound.symbols[2].beam);
    CHECK (compound.symbols[2].beam != compound.symbols[3].beam);
}

TEST_CASE ("Staff rhythm: held notes take a second voice", "[staff-rhythm]")
{
    // A bass held under three chords.
    auto r = writeStaffRhythm ({ { 0, 36, { 43 } }, { 12, 24, { 59, 62 } } }, 36, { 3, 4 });
    REQUIRE (r.symbols.size() == 2);
    CHECK (r.symbols[0].voice != r.symbols[1].voice);
    CHECK (r.symbols[0].stem == Stem::down);
    CHECK (r.symbols[1].stem == Stem::up);
    CHECK (r.rests.empty());

    // Same start and length: one stem. A third voice shortens the sound held for the longest.
    r = writeStaffRhythm ({ { 0, 48, { 40 } }, { 0, 48, { 52 } }, { 12, 36, { 60 } }, { 24, 24, { 64 } } }, 48, {});
    REQUIRE (r.symbols.size() == 3);
    CHECK (r.symbols[0].notes == Notes { 40, 52 });
    CHECK (r.symbols[0].value.ticks == 24);

    // Every sound is written once, whatever overlaps.
    r = writeStaffRhythm ({ { 0, 48, { 40 } }, { 0, 24, { 52 } }, { 0, 12, { 60 } } }, 48, {});
    std::size_t notes = 0;
    for (const auto& s : r.symbols)
        notes += s.start == s.onset ? s.notes.size() : 0;
    CHECK (notes == 3);
}

TEST_CASE ("Staff rhythm: ties over bar lines, signs kept", "[staff-rhythm]")
{
    const auto r = writeStaffRhythm ({ { 36, 24, { 60, 64 }, ChordGesture::rolled }, { 84, 48, { 60 } } }, 96, {});
    REQUIRE (r.symbols.size() == 3);
    CHECK (r.symbols[0].tied);
    CHECK_FALSE (r.symbols[1].tied);
    CHECK (r.symbols[1].start == 48);
    CHECK (r.symbols[1].onset == 36);
    CHECK (r.symbols[1].gesture == ChordGesture::rolled);
    CHECK (r.symbols[2].value.ticks == 12); // cut at the end
}

TEST_CASE ("Staff rhythm: the two hands", "[staff-rhythm]")
{
    CHECK (notesOnLowerStaff ({ 48, 64, 67, 72 }) == 1);
    CHECK (notesOnLowerStaff ({ 36, 43, 48 }) == 3);
    CHECK (notesOnLowerStaff ({ 60, 64, 67 }) == 0);
    CHECK (notesOnLowerStaff ({ 55, 62, 67, 70 }) == 0); // a broken chord around middle C stays in one hand
    CHECK (notesOnLowerStaff ({}) == 0);
}
