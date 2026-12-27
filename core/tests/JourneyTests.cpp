#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Journey.h"

#include <algorithm>
#include <cmath>

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };
    const Key gMajor { PitchClass (7), Mode::Major };

    JourneyChord ch (int root, const ChordQuality& q, int ticks = 0)
    {
        return { Chord (PitchClass (root), q), std::nullopt, ticks };
    }

    std::vector<JourneyMove> moves (const Journey& j)
    {
        std::vector<JourneyMove> out;
        for (const auto& s : j.steps)
            out.push_back (s.move);
        return out;
    }

    std::vector<Passage> ofKind (const Journey& j, PassageKind kind)
    {
        std::vector<Passage> out;
        std::copy_if (j.passages.begin(), j.passages.end(), std::back_inserter (out), [kind] (const Passage& p) { return p.kind == kind; });
        return out;
    }
} // namespace

TEST_CASE ("traceJourney of nothing is empty")
{
    const auto j = traceJourney ({}, cMajor);
    CHECK (j.steps.empty());
    CHECK (j.passages.empty());
    CHECK (j.functionShares (0, 3) == std::array<double, 3> {});
}

TEST_CASE ("traceJourney says how each chord is reached")
{
    using M = JourneyMove;
    // C F G Am | G F C C | C7 F G C
    const auto j = traceJourney ({ ch (0, chords::major), ch (5, chords::major), ch (7, chords::major), ch (9, chords::minor),
                                   ch (7, chords::major), ch (5, chords::major), ch (0, chords::major), ch (0, chords::major),
                                   ch (0, chords::dominant7), ch (5, chords::major),
                                   ch (7, chords::major), ch (0, chords::major) }, cMajor);
    REQUIRE (j.regions.size() == 1);
    const auto m = moves (j);
    CHECK (m[0] == M::Start);
    CHECK (m[1] == M::Common);     // I -> IV
    CHECK (m[2] == M::Strong);     // IV -> V
    CHECK (m[3] == M::Deceptive);  // V -> vi
    CHECK (m[5] == M::Retrograde); // V -> IV
    CHECK (m[7] == M::Same);
    CHECK (m[8] == M::Free);       // I -> V7/IV
    CHECK (m[9] == M::Strong);     // V7/IV -> IV
}

TEST_CASE ("traceJourney shares the time between the functions")
{
    // I for two bars, IV and V for one bar each.
    const auto j = traceJourney ({ ch (0, chords::major, 96), ch (5, chords::major), ch (7, chords::major, 48) }, cMajor);
    CHECK (j.steps[1].startTick == 96);
    CHECK (j.steps[1].ticks == 48);
    const auto shares = j.functionShares (0, 2);
    CHECK (std::abs (shares[0] - 0.5) < 1e-9);
    CHECK (std::abs (shares[1] - 0.25) < 1e-9);
    CHECK (std::abs (shares[2] - 0.25) < 1e-9);
    CHECK (j.functionShares (1, 1)[1] == 1.0);
}

TEST_CASE ("traceJourney lists the keys, and places chords on either map")
{
    // C F G C | Am D7 G C D7 G
    const auto j = traceJourney ({ ch (0, chords::major), ch (5, chords::major), ch (7, chords::major), ch (0, chords::major),
                                   ch (9, chords::minor), ch (2, chords::dominant7), ch (7, chords::major), ch (0, chords::major),
                                   ch (2, chords::dominant7), ch (7, chords::major) }, cMajor);
    const auto keys = ofKind (j, PassageKind::Key);
    REQUIRE (keys.size() == 2);
    CHECK (keys[0].key == cMajor);
    CHECK (keys[1].key == gMajor);
    CHECK (keys[1].last == 9);

    // The last D7 is V7 on the map of G, V7/V on the map of C.
    const auto inG = placeOnMap (j.steps[8], gMajor), inC = placeOnMap (j.steps[8], cMajor);
    REQUIRE (inG);
    REQUIRE (inC);
    CHECK (inG->numeral() == "V7");
    CHECK (inC->numeral() == "V7/V");
}

TEST_CASE ("traceJourney lists a famous progression once")
{
    // Dm7 G7 Cmaj7: in the library, so not repeated as a ii-V-I unit; its cadence stays.
    const auto j = traceJourney ({ ch (2, chords::minor7), ch (7, chords::dominant7), ch (0, chords::major7) }, cMajor);
    REQUIRE (ofKind (j, PassageKind::Famous).size() == 1);
    CHECK (ofKind (j, PassageKind::Famous)[0].famous != nullptr);
    CHECK (ofKind (j, PassageKind::TwoFive).empty());
    const auto cadences = ofKind (j, PassageKind::Cadence);
    REQUIRE (cadences.size() == 1);
    CHECK (cadences[0].first == 1);
    CHECK (cadences[0].last == 2);
    CHECK (cadences[0].cadence == CadenceKind::Perfect);
}

TEST_CASE ("traceJourney reads every progression of the library")
{
    for (const auto& p : famousProgressions())
    {
        INFO (p.id);
        const Key key { PitchClass (p.mode == Mode::Major ? 0 : 9), p.mode };
        std::vector<JourneyChord> chords;
        for (const auto& c : realiseFamous (p, key.tonic).chords)
            chords.push_back ({ Chord (c.symbol.root, *c.symbol.quality), c.symbol.bass, c.ticks });
        const auto j = traceJourney (chords, key);
        CHECK (j.steps.size() == chords.size());
        const auto shares = j.functionShares (0, static_cast<int> (chords.size()) - 1);
        CHECK (std::abs (shares[0] + shares[1] + shares[2] - 1.0) < 1e-9);
    }
}
