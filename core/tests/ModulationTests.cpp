#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Modulation.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };
    const Key gMajor { PitchClass (7), Mode::Major };
    const Key fMajor { PitchClass (5), Mode::Major };
    const Key aMinor { PitchClass (9), Mode::Minor };
    const Key cMinor { PitchClass (0), Mode::Minor };

    std::vector<std::string> symbols (const std::vector<RomanChord>& cs)
    {
        std::vector<std::string> out;
        for (const auto& c : cs)
            out.push_back (c.symbol());
        return out;
    }

    std::vector<std::string> numerals (const std::vector<RomanChord>& cs)
    {
        std::vector<std::string> out;
        for (const auto& c : cs)
            out.push_back (c.numeral());
        return out;
    }
} // namespace

TEST_CASE ("relatedKeys lists the closely related keys and the parallel key")
{
    const auto major = relatedKeys (cMajor);
    REQUIRE (major.size() == 6);
    CHECK (major[0].key == aMinor);
    CHECK (major[1].key == Key { PitchClass (4), Mode::Minor });
    CHECK (major[2].key == gMajor);
    CHECK (major[3].key == fMajor);
    CHECK (major[4].key == Key { PitchClass (2), Mode::Minor });
    CHECK (major[5].key == cMinor);
    CHECK (major[5].parallel);
    CHECK (major[2].numeral == "V");

    const auto minor = relatedKeys (aMinor);
    REQUIRE (minor.size() == 6);
    CHECK (minor[0].key == fMajor);
    CHECK (minor[1].key == cMajor);
    CHECK (minor[2].key == Key { PitchClass (4), Mode::Minor });
    CHECK (minor[3].key == Key { PitchClass (2), Mode::Minor });
    CHECK (minor[4].key == gMajor);
    CHECK (minor[5].key == Key { PitchClass (9), Mode::Major });
}

TEST_CASE ("pivotChords finds the triads two keys share")
{
    const auto pivots = pivotChords (cMajor, gMajor);
    std::vector<std::string> pairs;
    for (const auto& p : pivots)
        pairs.push_back (p.inSource.symbol() + ":" + p.inSource.numeral() + "=" + p.inTarget.numeral());
    std::sort (pairs.begin(), pairs.end());
    CHECK (pairs == std::vector<std::string> { "Am:vi=ii", "C:I=IV", "Em:iii=vi", "G:V=I" });

    CHECK (pivotChords (cMajor, cMajor).empty());

    // C major and its relative minor share most of their chords.
    CHECK (pivotChords (cMajor, aMinor).size() >= 6);
}

TEST_CASE ("spellInKey reads a chord in another key")
{
    const auto d7 = spellInKey (cMajor, Chord (PitchClass (2), chords::dominant7));
    REQUIRE (d7);
    CHECK (d7->numeral() == "V7/V");

    const auto fm = spellInKey (cMajor, Chord (PitchClass (5), chords::minor));
    REQUIRE (fm);
    CHECK (fm->numeral() == "iv");
    CHECK (fm->origin == ChordOrigin::Borrowed);

    CHECK (! spellInKey (cMajor, Chord (PitchClass (1), chords::minor)).has_value()); // C#m
}

TEST_CASE ("planModulation goes through a pivot, then the new dominant")
{
    const auto toG = planModulation (cMajor, gMajor);
    REQUIRE (toG.pivot);
    CHECK (toG.pivot->inSource.numeral() == "vi");
    CHECK (toG.pivot->inTarget.numeral() == "ii");
    CHECK (symbols (toG.path) == std::vector<std::string> { "C", "Am", "D7", "G" });
    CHECK (numerals (toG.path) == std::vector<std::string> { "I", "ii", "V7", "I" });
    REQUIRE (toG.pathInSource.size() == 4);
    CHECK (toG.pathInSource[1]->numeral() == "vi");
    CHECK (toG.pathInSource[2]->numeral() == "V7/V");
    CHECK (toG.pathInSource[3]->numeral() == "V");

    const auto toF = planModulation (cMajor, fMajor);
    CHECK (symbols (toF.path) == std::vector<std::string> { "C", "Dm", "C7", "F" });

    const auto toAm = planModulation (cMajor, aMinor);
    CHECK (symbols (toAm.path) == std::vector<std::string> { "C", "Dm", "E7", "Am" });
    CHECK (toAm.pivot->inTarget.numeral() == "iv");
}

TEST_CASE ("planModulation to the parallel key uses the new subdominant")
{
    const auto m = planModulation (cMajor, cMinor);
    CHECK (! m.pivot.has_value());
    CHECK (symbols (m.path) == std::vector<std::string> { "C", "Fm", "G7", "Cm" });
    REQUIRE (m.pathInSource[1]);
    CHECK (m.pathInSource[1]->numeral() == "iv");
}

namespace
{
    std::vector<Chord> progression (std::initializer_list<std::pair<int, const ChordQuality*>> cs)
    {
        std::vector<Chord> out;
        for (const auto& [root, q] : cs)
            out.emplace_back (PitchClass (root), *q);
        return out;
    }

    const ChordQuality* const M  = &chords::major;
    const ChordQuality* const m  = &chords::minor;
    const ChordQuality* const D7 = &chords::dominant7;
} // namespace

TEST_CASE ("analyseKeys keeps a tonicisation in the home key")
{
    // C - D7 - G - C: D7 is V7/V, not a modulation.
    const auto a = analyseKeys (progression ({ { 0, M }, { 2, D7 }, { 7, M }, { 0, M } }), cMajor);
    REQUIRE (a.regions.size() == 1);
    CHECK (a.regions[0].key == cMajor);
    CHECK (a.chords[1]->numeral() == "V7/V");

    CHECK (analyseKeys ({}, cMajor).regions.empty());
}

TEST_CASE ("analyseKeys finds a pivot-chord modulation")
{
    // C - F - G7 - C - Am - D7 - G - D7 - G: to G major, pivot Am (vi = ii).
    const auto a = analyseKeys (progression ({ { 0, M }, { 5, M }, { 7, D7 }, { 0, M }, { 9, m },
                                               { 2, D7 }, { 7, M }, { 2, D7 }, { 7, M } }), cMajor);
    REQUIRE (a.regions.size() == 2);
    CHECK (a.regions[0].key == cMajor);
    CHECK (a.regions[1].key == gMajor);
    CHECK (a.regions[1].last == 8);
    REQUIRE (a.regions[1].pivot);
    CHECK (*a.regions[1].pivot == 4);
    CHECK (a.chords[5]->numeral() == "V7");
    CHECK (a.chords[6]->numeral() == "I");
}

TEST_CASE ("analyseKeys follows the path planned by planModulation")
{
    const auto plan = planModulation (cMajor, aMinor);
    std::vector<Chord> cs;
    for (const auto& c : plan.path)
        cs.push_back (c.chord);
    const auto a = analyseKeys (cs, cMajor);
    REQUIRE (a.regions.size() == 2);
    CHECK (a.regions[1].key == aMinor);
}
