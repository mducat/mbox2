#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Modulation.h"
#include "mbox/theory/Progressions.h"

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

// ---------------------------------------------------------------------------
// Modulation plans

namespace
{
    const ModulationPlan* findPlan (const std::vector<ModulationPlan>& plans, ModulationTechnique t, const std::string& summaryPart = {})
    {
        for (const auto& p : plans)
            if (p.technique == t && p.summary.find (summaryPart) != std::string::npos)
                return &p;
        return nullptr;
    }

    std::vector<std::string> planSymbols (const ModulationPlan& p) { return symbols (p.chords()); }
} // namespace

TEST_CASE ("modulationPlans: every plan of every pair of keys starts at home and cadences in the new key")
{
    for (int a = 0; a < 24; ++a)
        for (int b = 0; b < 24; ++b)
        {
            const Key from { PitchClass (a / 2), a % 2 ? Mode::Minor : Mode::Major };
            const Key to { PitchClass (b / 2), b % 2 ? Mode::Minor : Mode::Major };
            const auto plans = modulationPlans (from, to);
            if (from == to)
            {
                CHECK (plans.empty());
                continue;
            }
            INFO (from.name() << " -> " << to.name());
            REQUIRE (! plans.empty());
            CHECK (plans.size() <= 8);

            for (std::size_t i = 0; i < plans.size(); ++i)
            {
                const auto& p = plans[i];
                INFO (techniqueName (p.technique) << " " << p.summary);
                REQUIRE (p.steps.size() >= 2);
                CHECK (p.pivotIndex >= 0);
                CHECK (p.pivotIndex < static_cast<int> (p.steps.size()));
                CHECK (! p.explanation.empty());

                // Starts on the old tonic (possibly as the pivot itself), ends V(7) - I of the new key.
                const auto& first = p.steps.front().alsoIn ? *p.steps.front().alsoIn : p.steps.front().roman;
                CHECK (first.key == from);
                CHECK (first.degree == 0);
                const auto& last = p.steps.back().roman;
                CHECK (last.key == to);
                CHECK (last.chord.root() == to.tonic);
                CHECK (last.degree == 0);
                const auto& before = p.steps[p.steps.size() - 2].roman;
                CHECK (before.key == to);
                CHECK (before.degree == 4);

                // At most two plans per technique.
                CHECK (std::count_if (plans.begin(), plans.end(), [&] (const ModulationPlan& o) { return o.technique == p.technique; }) <= 2);
                if (i > 0 && p.technique != ModulationTechnique::Direct)
                    CHECK (plans[i - 1].cost <= p.cost);
            }
        }
}

TEST_CASE ("modulationPlans: close keys go through a common chord first")
{
    const auto plans = modulationPlans (cMajor, gMajor);
    REQUIRE (! plans.empty());
    CHECK (plans[0].technique == ModulationTechnique::DiatonicPivot);
    CHECK (planSymbols (plans[0]) == std::vector<std::string> { "C", "Am", "D7", "G" });
    REQUIRE (plans[0].steps[1].alsoIn);
    CHECK (plans[0].steps[1].alsoIn->numeral() == "vi");
    CHECK (plans[0].steps[1].roman.numeral() == "ii");
    CHECK (plans[0].pivotIndex == 1);

    // Close keys need no direct modulation.
    CHECK (! findPlan (plans, ModulationTechnique::Direct));
}

TEST_CASE ("modulationPlans: borrowed pivots, chromatic mediants and chains of dominants for third-related keys")
{
    const Key eb { PitchClass (3), Mode::Major };
    const auto toEb = modulationPlans (cMajor, eb);
    const auto* fm = findPlan (toEb, ModulationTechnique::ChromaticPivot, "Fm");
    REQUIRE (fm);
    CHECK (fm->steps[1].alsoIn->numeral() == "iv");
    CHECK (fm->steps[1].alsoIn->origin == ChordOrigin::Borrowed);
    CHECK (fm->steps[1].roman.numeral() == "ii");
    CHECK (planSymbols (*fm) == std::vector<std::string> { "C", "Fm", "Bb7", "Eb" });

    const Key ab { PitchClass (8), Mode::Major };
    const auto toAb = modulationPlans (cMajor, ab);
    const auto* chain = findPlan (toAb, ModulationTechnique::DominantChain);
    REQUIRE (chain);
    CHECK (planSymbols (*chain) == std::vector<std::string> { "C", "Bb7", "Eb7", "Ab" });

    const auto* mediant = findPlan (toAb, ModulationTechnique::CommonTone);
    REQUIRE (mediant);
    CHECK (mediant->steps[1].roman.chord == Chord (PitchClass (8), chords::major));
    CHECK (mediant->summary.find ("C)") != std::string::npos); // the common note

    const auto* neapolitan = findPlan (toAb, ModulationTechnique::ChromaticPivot, "N6");
    REQUIRE (neapolitan);
    CHECK (neapolitan->steps[1].roman.numeral() == "IV");
}

TEST_CASE ("modulationPlans: enharmonic pivots respell a German sixth or a diminished seventh")
{
    // Ab7, the German sixth of C major, is the dominant seventh of Db major.
    const Key db { PitchClass (1), Mode::Major };
    const auto toDb = modulationPlans (cMajor, db);
    const auto* ger = findPlan (toDb, ModulationTechnique::Enharmonic, "Ger+6 en C majeur = V7");
    REQUIRE (ger);
    CHECK (planSymbols (*ger) == std::vector<std::string> { "C", "Ab7", "Db" });
    const auto& step = ger->steps[(std::size_t) ger->pivotIndex];
    REQUIRE (step.spelledBefore);
    CHECK (step.spelledBefore->special == RomanChord::Special::GermanSixth);
    CHECK (step.roman.numeral() == "V7");
    CHECK (ger->explanation.find ("F# = Gb") != std::string::npos);

    // G7 (V7 of C) is the German sixth of B minor, resolved through the cadential 6/4.
    const Key bMinor { PitchClass (11), Mode::Minor };
    const auto toB = modulationPlans (cMajor, bMinor);
    const auto* g7 = findPlan (toB, ModulationTechnique::Enharmonic, "Ger+6");
    REQUIRE (g7);
    CHECK (numerals (g7->chords()) == std::vector<std::string> { "I", "Ger+6", "i6/4", "V7", "i" });

    // A diminished seventh of C respelled as vii°7 of Eb.
    const Key eb { PitchClass (3), Mode::Major };
    const auto toEb = modulationPlans (cMajor, eb);
    const auto* dim = findPlan (toEb, ModulationTechnique::Enharmonic, "dim7");
    REQUIRE (dim);
    CHECK (dim->steps[(std::size_t) dim->pivotIndex].roman.numeral() == "vii\xc2\xb0" "7");
    CHECK (dim->steps[(std::size_t) dim->pivotIndex].roman.chord.root() == PitchClass (2)); // D F Ab Cb
}

TEST_CASE ("modulationPlans: distant keys get a detour, a chromatic slide and the direct modulation")
{
    const Key gb { PitchClass (6), Mode::Major };
    const auto plans = modulationPlans (cMajor, gb);
    CHECK (! findPlan (plans, ModulationTechnique::DiatonicPivot));
    REQUIRE (! plans.empty());
    CHECK (plans.back().technique == ModulationTechnique::Direct);

    const Key e { PitchClass (4), Mode::Major };
    const auto toE = modulationPlans (cMajor, e);
    const auto* via = findPlan (toE, ModulationTechnique::ViaKey);
    REQUIRE (via);
    REQUIRE (via->via);
    CHECK (*via->via != cMajor);
    CHECK (*via->via != e);

    const Key bMinor { PitchClass (11), Mode::Minor };
    const auto toB = modulationPlans (cMajor, bMinor);
    const auto* slide = findPlan (toB, ModulationTechnique::ChromaticShift);
    REQUIRE (slide);
    CHECK (slide->summary.find ("C \xe2\x86\x92 C#") != std::string::npos);
}

TEST_CASE ("voicePlan: smooth voicings, and the enharmonic pivot split in 31-TET")
{
    const Key db { PitchClass (1), Mode::Major };
    const auto plans = modulationPlans (cMajor, db);
    const auto* ger = findPlan (plans, ModulationTechnique::Enharmonic, "Ger+6 en C majeur = V7");
    REQUIRE (ger);

    const auto v12 = voicePlan (*ger, 12);
    REQUIRE (v12.size() == ger->steps.size());
    for (const auto& v : v12)
    {
        CHECK (! v.respelled);
        CHECK (std::is_sorted (v.notes.begin(), v.notes.end()));
    }
    CHECK (v12[0].notes.front() < 60); // bass in the bass staff
    CHECK (! enharmonicSplitsIn (ger->steps[1], 12));

    // 31-TET: F# (aug. sixth) and Gb (seventh) are a diesis apart.
    const auto v31 = voicePlan (*ger, 31);
    const auto& pivot = v31[(std::size_t) ger->pivotIndex];
    REQUIRE (pivot.respelled);
    CHECK (pivot.slide == "F# \xe2\x86\x92 Gb");
    int moved = 0;
    for (std::size_t i = 0; i < pivot.notes.size(); ++i)
        if (pivot.notes[i] != (*pivot.respelled)[i])
        {
            ++moved;
            CHECK ((*pivot.respelled)[i] - pivot.notes[i] == 1);
        }
    CHECK (moved >= 1);
    CHECK (enharmonicSplitsIn (ger->steps[1], 31));
    CHECK (enharmonicSplitsIn (ger->steps[1], 19));

    // Every note is spelled: C major in 31-TET is C E G = 0 10 18.
    std::vector<int> pcs;
    for (const int n : v31[0].notes)
        pcs.push_back (n % 31);
    std::sort (pcs.begin(), pcs.end());
    pcs.erase (std::unique (pcs.begin(), pcs.end()), pcs.end());
    CHECK (pcs == std::vector<int> { 0, 10, 18 });
}

TEST_CASE ("spelledVoicingIn: G# and Ab differ outside 12-TET")
{
    const auto e = findChord (aMinor, "V");  // E G# B
    const auto ab = findChord (cMinor, "VI"); // Ab C Eb
    REQUIRE (e);
    REQUIRE (ab);
    CHECK (spelledVoicingIn (*e, 12) == e->voicingIn (12));
    const auto gSharp = spelledVoicingIn (*e, 31)[1] % 31;
    const auto aFlat = spelledVoicingIn (*ab, 31)[0] % 31;
    CHECK (gSharp == 20);
    CHECK (aFlat == 21);
}
