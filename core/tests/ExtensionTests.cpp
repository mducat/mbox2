#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Extensions.h"
#include "mbox/theory/Progressions.h"

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };
    const Key aMinor { PitchClass (9), Mode::Minor };

    RomanChord chord (const Key& k, const char* numeral)
    {
        auto c = findChord (k, numeral);
        REQUIRE (c.has_value());
        return *c;
    }

    ExtendedChord ext (const Key& k, const char* numeral, Extension e)
    {
        auto x = extendChord (chord (k, numeral), e);
        REQUIRE (x.has_value());
        return *x;
    }
} // namespace

TEST_CASE ("Extensions add the 7th from the key")
{
    CHECK (ext (cMajor, "I", Extension::Seventh).symbol == "Cmaj7");
    CHECK (ext (cMajor, "I", Extension::Seventh).numeral == "IM7");
    CHECK (ext (cMajor, "ii", Extension::Seventh).symbol == "Dm7");
    CHECK (ext (cMajor, "V", Extension::Seventh).symbol == "G7");
    CHECK (ext (cMajor, "vii\xC2\xB0", Extension::Seventh).symbol == "Bm7b5");
    CHECK (ext (cMajor, "bVI", Extension::Seventh).symbol == "Abmaj7");
    CHECK (ext (aMinor, "V", Extension::Seventh).symbol == "E7");
    CHECK (! extendChord (chord (cMajor, "I"), Extension::None));
    CHECK (! extendChord (chord (cMajor, "N6"), Extension::Seventh));
    CHECK (! extendChord (chord (cMajor, "I6/4"), Extension::Seventh));
}

TEST_CASE ("Extensions stack 9ths and 11ths, with alterations")
{
    const auto ii9 = ext (cMajor, "ii", Extension::Ninth);
    CHECK (ii9.symbol == "Dm9");
    CHECK (ii9.numeral == "ii9");
    CHECK (ii9.intervals == std::vector<int> { 0, 3, 7, 10, 14 });

    CHECK (ext (cMajor, "V7", Extension::Ninth).symbol == "G9");
    CHECK (ext (cMajor, "I", Extension::Ninth).symbol == "Cmaj9");
    CHECK (ext (aMinor, "V", Extension::Ninth).symbol == "E7(b9)");
    CHECK (ext (aMinor, "V", Extension::Ninth).numeral == "V7(b9)");
    CHECK (ext (cMajor, "V7/ii", Extension::Ninth).symbol == "A7(b9)");
    CHECK (ext (cMajor, "V7/V", Extension::Ninth).symbol == "D9");
    CHECK (ext (cMajor, "V7/V", Extension::Ninth).numeral == "V9/V");

    const auto g11 = ext (cMajor, "V", Extension::Eleventh);
    CHECK (g11.symbol == "G11");
    CHECK (g11.omitsThird);
    CHECK (g11.intervals == std::vector<int> { 0, 7, 10, 14, 17 });

    CHECK (ext (cMajor, "ii", Extension::Eleventh).symbol == "Dm11");
    CHECK (ext (cMajor, "IV", Extension::Eleventh).symbol == "Fmaj9(#11)");
    CHECK (! ext (cMajor, "IV", Extension::Eleventh).omitsThird);
}

TEST_CASE ("Extended voicings keep the bass and add tones on top")
{
    // Dm9 from D3: D F A C E.
    CHECK (extendedVoicing (chord (cMajor, "ii"), Extension::Ninth) == std::vector<int> { 50, 53, 57, 60, 64 });

    // G11 without its third: G D F A C.
    CHECK (extendedVoicing (chord (cMajor, "V"), Extension::Eleventh) == std::vector<int> { 55, 62, 65, 69, 72 });

    // First inversion keeps E in the bass.
    const auto c6 = chord (cMajor, "I").withInversion (1);
    CHECK (extendedVoicing (c6, Extension::Seventh).front() % 12 == 4);

    // Not extended: the plain voicing.
    CHECK (extendedVoicing (chord (cMajor, "N6"), Extension::Ninth) == chord (cMajor, "N6").voicing());
}
