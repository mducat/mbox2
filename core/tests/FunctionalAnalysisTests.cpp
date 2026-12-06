#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/FunctionalAnalysis.h"

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };
    const Key aMinor { PitchClass (9), Mode::Minor };

    AnalysisChord ch (int root, const ChordQuality& q, std::optional<int> bass = std::nullopt)
    {
        return { Chord (PitchClass (root), q), bass ? std::optional (PitchClass (*bass)) : std::nullopt };
    }

    std::vector<std::string> numerals (const FunctionalAnalysis& a)
    {
        std::vector<std::string> out;
        for (const auto& c : a.chords)
            out.push_back (c.numeral);
        return out;
    }

    const std::string dash = "\xE2\x80\x93";
    const std::string arrow = "\xE2\x86\x92";
} // namespace

TEST_CASE ("analyseFunctions reads a ii-V-I with its cadence")
{
    const auto a = analyseFunctions ({ ch (2, chords::minor7), ch (7, chords::dominant7), ch (0, chords::major7) }, cMajor);
    CHECK (numerals (a) == std::vector<std::string> { "ii7", "V7", "IM7" });
    CHECK (a.chords[0].function() == HarmonicFunction::Subdominant);
    CHECK (a.chords[1].function() == HarmonicFunction::Dominant);
    CHECK (a.chords[2].function() == HarmonicFunction::Tonic);
    CHECK (a.chords[1].resolves);

    REQUIRE (a.cadences.size() == 1);
    CHECK (a.cadences[0].index == 2);
    CHECK (a.cadences[0].kind == CadenceKind::Perfect);

    REQUIRE (a.twoFives.size() == 1);
    CHECK (a.twoFives[0].first == 0);
    CHECK (a.twoFives[0].last == 2);
    CHECK (a.twoFives[0].resolved);
    CHECK (a.twoFives[0].label == "ii" + dash + "V" + dash + "I");
}

TEST_CASE ("analyseFunctions labels secondary dominants and their ii-V")
{
    // C | Em7 A7 | Dm7 G7 | C
    const auto a = analyseFunctions ({ ch (0, chords::major), ch (4, chords::minor7), ch (9, chords::dominant7),
                                       ch (2, chords::minor7), ch (7, chords::dominant7), ch (0, chords::major) }, cMajor);
    REQUIRE (a.regions.size() == 1);
    CHECK (numerals (a) == std::vector<std::string> { "I", "iii7", "V7/ii", "ii7", "V7", "I" });
    CHECK (a.chords[2].origin() == ChordOrigin::Secondary);
    CHECK (a.chords[2].resolves);
    CHECK (a.chords[2].isDominantType());

    REQUIRE (a.twoFives.size() == 2);
    CHECK (a.twoFives[0].first == 1);
    CHECK (a.twoFives[0].last == 3);
    CHECK (a.twoFives[0].targetDegree == 1);
    CHECK (a.twoFives[0].label == "ii" + dash + "V " + arrow + " ii");
    CHECK (a.twoFives[1].first == 3);
    CHECK (a.twoFives[1].label == "ii" + dash + "V" + dash + "I");
}

TEST_CASE ("analyseFunctions reads inversions from the bass")
{
    // C/E  G/B  Am  G7/F  C/E
    const auto a = analyseFunctions ({ ch (0, chords::major, 4), ch (7, chords::major, 11), ch (9, chords::minor),
                                       ch (7, chords::dominant7, 5), ch (0, chords::major, 4) }, cMajor);
    CHECK (numerals (a) == std::vector<std::string> { "I6", "V6", "vi", "V4/2", "I6" });
}

TEST_CASE ("analyseFunctions finds the cadential 6/4 and the Neapolitan sixth")
{
    // C  Db/F  C/G  G7  C
    const auto a = analyseFunctions ({ ch (0, chords::major), ch (1, chords::major, 5), ch (0, chords::major, 7),
                                       ch (7, chords::dominant7), ch (0, chords::major) }, cMajor);
    CHECK (numerals (a) == std::vector<std::string> { "I", "N6", "I6/4", "V7", "I" });
    CHECK (a.chords[2].origin() == ChordOrigin::Cadential);
    CHECK (a.chords[2].function() == HarmonicFunction::Dominant);
    REQUIRE (! a.cadences.empty());
    CHECK (a.cadences.back().index == 4);
    CHECK (a.cadences.back().kind == CadenceKind::Perfect);
}

TEST_CASE ("analyseFunctions names the cadences")
{
    SECTION ("plagal")
    {
        const auto a = analyseFunctions ({ ch (0, chords::major), ch (5, chords::major), ch (0, chords::major) }, cMajor);
        REQUIRE (a.cadences.size() == 1);
        CHECK (a.cadences[0].kind == CadenceKind::Plagal);
        CHECK (std::string (cadenceName (a.cadences[0].kind)) == "plagale");
    }
    SECTION ("deceptive")
    {
        const auto a = analyseFunctions ({ ch (0, chords::major), ch (5, chords::major), ch (7, chords::dominant7),
                                           ch (9, chords::minor) }, cMajor);
        REQUIRE (a.cadences.size() == 1);
        CHECK (a.cadences[0].index == 3);
        CHECK (a.cadences[0].kind == CadenceKind::Deceptive);
    }
    SECTION ("half")
    {
        const auto a = analyseFunctions ({ ch (0, chords::major), ch (9, chords::minor), ch (5, chords::major),
                                           ch (7, chords::major) }, cMajor);
        REQUIRE (a.cadences.size() == 1);
        CHECK (a.cadences[0].index == 3);
        CHECK (a.cadences[0].kind == CadenceKind::Half);
    }
    SECTION ("imperfect: inverted dominant")
    {
        const auto a = analyseFunctions ({ ch (0, chords::major), ch (7, chords::dominant7, 2), ch (0, chords::major, 4) }, cMajor);
        REQUIRE (a.cadences.size() == 1);
        CHECK (a.cadences[0].kind == CadenceKind::Imperfect);
    }
}

TEST_CASE ("analyseFunctions works in minor and reads borrowed chords")
{
    // Am  Dm  Bø7  E7  Am
    const auto minor = analyseFunctions ({ ch (9, chords::minor), ch (2, chords::minor), ch (11, chords::halfDiminished7),
                                           ch (4, chords::dominant7), ch (9, chords::minor) }, aMinor);
    CHECK (numerals (minor) == std::vector<std::string> { "i", "iv", "iiø7", "V7", "i" });
    REQUIRE (minor.twoFives.size() == 1);
    CHECK (minor.twoFives[0].first == 2);
    CHECK (minor.twoFives[0].resolved);

    // C  Fm  C: iv borrowed from C minor
    const auto borrowed = analyseFunctions ({ ch (0, chords::major), ch (5, chords::minor), ch (0, chords::major) }, cMajor);
    CHECK (borrowed.chords[1].numeral == "iv");
    CHECK (borrowed.chords[1].origin() == ChordOrigin::Borrowed);
    REQUIRE (borrowed.cadences.size() == 1);
    CHECK (borrowed.cadences[0].kind == CadenceKind::Plagal);
}

TEST_CASE ("analyseFunctions reads colour chords as their triad and keeps unknown chords chromatic")
{
    // C6  Fsus2... read as I, IV; Gsus4 -> C as V -> I
    const auto a = analyseFunctions ({ ch (0, chords::major6), ch (5, chords::major), ch (7, chords::sus4), ch (0, chords::major) }, cMajor);
    CHECK (numerals (a) == std::vector<std::string> { "I", "IV", "V", "I" });

    // C  Gb  C: no key explains Gb here
    const auto b = analyseFunctions ({ ch (0, chords::major), ch (5, chords::major), ch (6, chords::major),
                                       ch (7, chords::dominant7), ch (0, chords::major) }, cMajor);
    REQUIRE (b.regions.size() == 1);
    CHECK_FALSE (b.chords[2].explained);
    CHECK (b.chords[2].numeral == "#IV");
}

TEST_CASE ("analyseFunctions reads a dominant seventh onto a borrowed chord as applied")
{
    // C  Bb7  Eb  G7  C: Bb7 is not bVII7 here but V7 of the borrowed bIII
    const auto a = analyseFunctions ({ ch (0, chords::major), ch (10, chords::dominant7), ch (3, chords::major),
                                       ch (7, chords::dominant7), ch (0, chords::major) }, cMajor);
    REQUIRE (a.regions.size() == 1);
    CHECK (numerals (a) == std::vector<std::string> { "I", "V7/bIII", "bIII", "V7", "I" });
    CHECK (a.chords[1].origin() == ChordOrigin::Secondary);
    CHECK (a.chords[1].resolves);
    CHECK (a.chords[2].origin() == ChordOrigin::Borrowed);

    // C  Ab  Bb  C: bVI - bVII - I stays modal mixture
    const auto b = analyseFunctions ({ ch (0, chords::major), ch (8, chords::major), ch (10, chords::major), ch (0, chords::major) }, cMajor);
    CHECK (numerals (b) == std::vector<std::string> { "I", "bVI", "bVII", "I" });
    CHECK (b.chords[2].origin() == ChordOrigin::Borrowed);
}

TEST_CASE ("analyseFunctions marks modulation pivots and works in N-TET")
{
    // C  Am  D7  G: a modulation to G with Am as pivot (vi -> ii)
    const auto a = analyseFunctions ({ ch (0, chords::major), ch (9, chords::minor), ch (2, chords::dominant7),
                                       ch (7, chords::major), ch (0, chords::major), ch (2, chords::dominant7), ch (7, chords::major) }, cMajor);
    REQUIRE (a.regions.size() == 2);
    CHECK (a.regions[1].key == Key { PitchClass (7), Mode::Major });
    REQUIRE (a.regions[1].pivot == 1);
    const auto& pivot = a.chords[1];
    REQUIRE (pivot.pivot);
    CHECK (pivot.pivot->inSource.numeral() == "vi");
    CHECK (pivot.pivot->inTarget.numeral() == "ii");
    CHECK (a.chords[2].numeral == "V7");
    REQUIRE (a.twoFives.size() >= 1);
    CHECK (a.twoFives[0].first == 1); // Am D7 G: ii-V-I of G

    // 19-TET: Dm7 G7 C read like in 12-TET
    const auto t = analyseFunctions ({ { Chord (PitchClass (3, 19), chords::minor7), std::nullopt },
                                       { Chord (PitchClass (11, 19), chords::dominant7), std::nullopt },
                                       { Chord (PitchClass (0, 19), chords::major), std::nullopt } }, cMajor);
    CHECK (numerals (t) == std::vector<std::string> { "ii7", "V7", "I" });
}
