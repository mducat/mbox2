#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Substitutions.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };
    const Key aMinor { PitchClass (9), Mode::Minor };

    Chord ch (int root, const ChordQuality& q) { return Chord (PitchClass (root), q); }

    ReharmResult reharm (std::vector<Chord> chords, int selected, const Key& home = cMajor,
                         std::vector<MelodyNote> melody = {}, std::vector<int> beats = {})
    {
        ReharmRequest r;
        r.chords = std::move (chords);
        r.selected = selected;
        r.home = home;
        r.melody = std::move (melody);
        r.beats = std::move (beats);
        r.maxProposals = 60;
        return suggestReharmonizations (r);
    }

    const ReharmProposal* find (const ReharmResult& r, ReharmTechnique t, const std::string& symbols)
    {
        for (const auto& p : r.proposals)
            if (p.technique == t && p.symbols() == symbols)
                return &p;
        return nullptr;
    }

    bool hasTechnique (const ReharmResult& r, ReharmTechnique t)
    {
        return std::any_of (r.proposals.begin(), r.proposals.end(), [t] (const auto& p) { return p.technique == t; });
    }

    int totalBeats (const ReharmProposal& p)
    {
        int b = 0;
        for (const auto& c : p.chords)
            b += c.beats;
        return b;
    }
} // namespace

TEST_CASE ("Reharmonisation: dominant substitutes of V7 -> I", "[substitutions]")
{
    // Dm7 G7 Cmaj7, G7 selected.
    const auto r = reharm ({ ch (2, chords::minor7), ch (7, chords::dominant7), ch (0, chords::major7) }, 1);
    REQUIRE (r.current.has_value());
    CHECK (r.current->numeral() == "V7");

    const auto* sub = find (r, ReharmTechnique::TritoneSubstitution, "Db7");
    REQUIRE (sub != nullptr);
    CHECK (sub->first == 1);
    CHECK (sub->last == 1);
    CHECK (sub->chords[0].numeral == "subV7");
    CHECK (sub->score > 0.6);

    CHECK (find (r, ReharmTechnique::Backdoor, "Fm7 – Bb7") != nullptr);
    CHECK (find (r, ReharmTechnique::Backdoor, "Bb7") != nullptr);
    CHECK (find (r, ReharmTechnique::AeolianCadence, "Ab – Bb") != nullptr);
    CHECK (find (r, ReharmTechnique::TwoFive, "Dm7 – Db7") != nullptr);
    // Every proposal lasts as long as what it replaces.
    for (const auto& p : r.proposals)
    {
        int replaced = 0;
        for (int i = p.first; i <= p.last; ++i)
            replaced += 4;
        CHECK (totalBeats (p) == replaced);
        CHECK (p.first <= 1);
        CHECK (p.last >= 1);
    }
}

TEST_CASE ("Reharmonisation: preparations of the next chord", "[substitutions]")
{
    // C | Dm | G7 | C, C selected: tonicise Dm.
    const auto r = reharm ({ ch (0, chords::major), ch (2, chords::minor), ch (7, chords::dominant7), ch (0, chords::major) }, 0);

    const auto* sec = find (r, ReharmTechnique::SecondaryDominant, "C – A7");
    REQUIRE (sec != nullptr);
    CHECK (sec->chords[0].keptFrom == 0);
    CHECK (sec->chords[1].keptFrom == -1);
    CHECK (sec->chords[1].numeral == "V7/ii");
    CHECK (sec->chords[0].beats + sec->chords[1].beats == 4);

    const auto* twoFive = find (r, ReharmTechnique::TwoFive, "Em7b5 – A7");
    REQUIRE (twoFive != nullptr);
    CHECK (twoFive->numerals() == "iiø7/ii – V7/ii");
    CHECK (find (r, ReharmTechnique::PassingDiminished, "C – C#dim7") != nullptr);

    // Two chords before the tonic (Dm G7 -> C): chain of dominants and Coltrane changes.
    const auto r2 = reharm ({ ch (0, chords::major), ch (2, chords::minor7), ch (7, chords::dominant7), ch (0, chords::major7) }, 1);
    const auto* chain = find (r2, ReharmTechnique::DominantChain, "E7 – A7 – D7 – G7");
    REQUIRE (chain != nullptr);
    CHECK (chain->first == 1);
    CHECK (chain->last == 2);
    CHECK (chain->chords.back().numeral == "V7");
    const auto* trane = find (r2, ReharmTechnique::ColtraneChanges, "Eb7 – Abmaj7 – B7 – Emaj7 – G7");
    REQUIRE (trane != nullptr);
    CHECK (totalBeats (*trane) == 8);
}

TEST_CASE ("Reharmonisation: passing chords and pedals", "[substitutions]")
{
    // Am for two bars: line cliché.
    const auto r = reharm ({ ch (9, chords::minor), ch (9, chords::minor), ch (2, chords::minor), ch (4, chords::dominant7) }, 0, aMinor);
    const auto* cliche = find (r, ReharmTechnique::LineCliche, "Am – AmMaj7 – Am7 – Am6");
    if (cliche == nullptr)
        for (const auto& p : r.proposals)
            if (p.technique == ReharmTechnique::LineCliche)
                UNSCOPED_INFO (p.symbols());
    REQUIRE (cliche != nullptr);
    CHECK (cliche->first == 0);
    CHECK (cliche->last == 1); // the repeated Am is part of the line

    // C F G C: tonic pedal under C F G, dominant pedal under F (G is already on G).
    const auto p = reharm ({ ch (0, chords::major), ch (5, chords::major), ch (7, chords::major), ch (0, chords::major) }, 0);
    bool fOverC = false;
    for (const auto& prop : p.proposals)
        if (prop.technique == ReharmTechnique::Pedal)
            for (const auto& c : prop.chords)
                fOverC |= c.symbol == "F/C" && c.bass == PitchClass (0) && c.chord == ch (5, chords::major);
    CHECK (fOverC);
    CHECK (hasTechnique (p, ReharmTechnique::CommonToneDiminished));
}

TEST_CASE ("Reharmonisation: colours", "[substitutions]")
{
    // C F G C, F selected.
    const auto r = reharm ({ ch (0, chords::major), ch (5, chords::major), ch (7, chords::major), ch (0, chords::major) }, 1);
    CHECK (find (r, ReharmTechnique::DiatonicSubstitution, "Dm") != nullptr);
    const auto* iv = find (r, ReharmTechnique::ModalBorrowing, "Fm");
    REQUIRE (iv != nullptr);
    CHECK (iv->chords[0].numeral == "iv");
    CHECK (hasTechnique (r, ReharmTechnique::ChromaticPredominant));
    CHECK (find (r, ReharmTechnique::ChromaticMediant, "A") != nullptr);
    CHECK (find (r, ReharmTechnique::ChromaticMediant, "Db") != nullptr);
}

TEST_CASE ("Reharmonisation: the melody filters and ranks the proposals", "[substitutions]")
{
    // Melody B held over G7 (bar 2), resolving to C.
    const std::vector<Chord> prog { ch (0, chords::major), ch (7, chords::dominant7), ch (0, chords::major) };
    const std::vector<MelodyNote> melody { { 72, 0.0, 4.0 }, { 71, 4.0, 4.0 }, { 72, 8.0, 4.0 } };
    const auto r = reharm (prog, 1, cMajor, melody);

    // Fm7 - Bb7 has no B: dropped. Db7 holds B as Cb (its 7th): kept.
    CHECK (find (r, ReharmTechnique::Backdoor, "Fm7 – Bb7") == nullptr);
    const auto* sub = find (r, ReharmTechnique::TritoneSubstitution, "Db7");
    REQUIRE (sub != nullptr);
    CHECK (sub->melodyFit > 0.95);
    CHECK (sub->originalFit > 0.95);

    CHECK (melodyFit (ch (7, chords::dominant7), melody, 4.0, 4.0) > 0.99);
    CHECK (melodyFit (ch (5, chords::minor7), melody, 4.0, 4.0) < 0.2);
    CHECK (melodyFit (ch (5, chords::minor7), melody, 20.0, 4.0) < 0.0); // no melody there
}

TEST_CASE ("Reharmonisation: N-TET chords are read in 12-TET", "[substitutions]")
{
    // G7 -> C in 19-TET.
    const Chord g7 (PitchClass (7, 12).convertedTo (19), chords::dominant7);
    const Chord c (PitchClass (0, 19), chords::major);
    const auto r = reharm ({ g7, c }, 0);
    CHECK (find (r, ReharmTechnique::TritoneSubstitution, "Db7") != nullptr);
    for (const auto& p : r.proposals)
        for (const auto& rc : p.chords)
            CHECK (rc.chord.divisions() == 12);
}

TEST_CASE ("Reharmonisation: edge cases", "[substitutions]")
{
    CHECK (reharm ({}, 0).proposals.empty());
    CHECK (reharm ({ ch (0, chords::major) }, 3).proposals.empty());
    // One-beat chords cannot be split: no proposal is longer than its span.
    const auto r = reharm ({ ch (2, chords::minor7), ch (7, chords::dominant7), ch (0, chords::major7) }, 1, cMajor, {}, { 1, 1, 1 });
    for (const auto& p : r.proposals)
        CHECK (totalBeats (p) == p.last - p.first + 1);
}
