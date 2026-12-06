#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/NextChord.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };
    const Key aMinor { PitchClass (9), Mode::Minor };

    Chord ch (int root, const ChordQuality& q) { return Chord (PitchClass (root), q); }

    SuggestionResult suggest (std::vector<Chord> chords, const Key& home, int after = -2, std::vector<int> inversions = {})
    {
        SuggestionRequest r;
        r.after = after == -2 ? static_cast<int> (chords.size()) - 1 : after;
        r.chords = std::move (chords);
        r.inversions = std::move (inversions);
        r.home = home;
        r.maxSuggestions = 30;
        return suggestNextChords (r);
    }

    const ChordSuggestion* find (const SuggestionResult& r, const std::string& symbol)
    {
        for (const auto& s : r.suggestions)
            if (s.symbol == symbol)
                return &s;
        return nullptr;
    }

    int rankOf (const SuggestionResult& r, const std::string& symbol)
    {
        for (std::size_t i = 0; i < r.suggestions.size(); ++i)
            if (r.suggestions[i].symbol == symbol)
                return static_cast<int> (i);
        return -1;
    }
} // namespace

TEST_CASE ("Empty progression: start on the tonic")
{
    const auto r = suggest ({}, cMajor);
    REQUIRE_FALSE (r.suggestions.empty());
    CHECK (r.suggestions.front().symbol == "C");
    CHECK (r.suggestions.front().kind == SuggestionKind::Start);
    CHECK_FALSE (r.context.current.has_value());
}

TEST_CASE ("After V7 the perfect cadence comes first, then the deceptive one")
{
    const auto r = suggest ({ ch (0, chords::major), ch (7, chords::dominant7) }, cMajor);
    REQUIRE (r.context.current.has_value());
    CHECK (r.context.current->numeral() == "V7");
    REQUIRE_FALSE (r.suggestions.empty());
    CHECK (r.suggestions.front().symbol == "C");
    CHECK (r.suggestions.front().label == "Cadence parfaite");

    const auto* deceptive = find (r, "Am");
    REQUIRE (deceptive != nullptr);
    CHECK (deceptive->label == "Cadence rompue");
    CHECK (rankOf (r, "Am") > 0);
}

TEST_CASE ("After ii: the dominant, its tritone substitute and a secondary dominant")
{
    const auto r = suggest ({ ch (0, chords::major), ch (2, chords::minor7) }, cMajor);
    REQUIRE (r.context.current.has_value());
    CHECK (r.context.current->numeral() == "ii7");

    // Seventh after a seventh: G7 beats G (and only one of the two is listed).
    CHECK (r.suggestions.front().symbol == "G7");
    CHECK (find (r, "G") == nullptr);

    const auto* sub = find (r, "Db7");
    REQUIRE (sub != nullptr);
    CHECK (sub->kind == SuggestionKind::TritoneSubstitution);
    CHECK (sub->numeral == "subV7");
    CHECK (sub->score < r.suggestions.front().score);

    const auto* secondary = find (r, "D7");
    REQUIRE (secondary != nullptr);
    CHECK (secondary->kind == SuggestionKind::SecondaryDominant);
    CHECK (secondary->numeral == "V7/V");
}

TEST_CASE ("After IV: plagal cadence and half cadence")
{
    const auto r = suggest ({ ch (0, chords::major), ch (5, chords::major) }, cMajor);
    const auto* plagal = find (r, "C");
    REQUIRE (plagal != nullptr);
    CHECK (plagal->label == "Cadence plagale");
    const auto* half = find (r, "G7");
    REQUIRE (half != nullptr);
    CHECK (half->label == "Vers la dominante");
    CHECK (rankOf (r, "G7") < rankOf (r, "C")); // IV -> V is the strong motion

    const auto* borrowed = find (r, "Fm");
    REQUIRE (borrowed != nullptr);
    CHECK (borrowed->kind == SuggestionKind::Borrowed);
}

TEST_CASE ("Modulation: a chord shared with a related key is a pivot")
{
    // Am = vi of C = ii of G: D7 (V7 of G) is offered as a modulation.
    const auto r = suggest ({ ch (0, chords::major), ch (9, chords::minor) }, cMajor);
    bool found = false;
    for (const auto& s : r.suggestions)
        if (s.kind == SuggestionKind::Modulation && s.modulatesTo && *s.modulatesTo == Key { PitchClass (7), Mode::Major })
        {
            found = true;
            CHECK (s.symbol == "D7");
            CHECK (s.numeral == "V7");
            CHECK (s.homeNumeral == "V7/V");
        }
    CHECK (found);

    // From the tonic, pivots are suggested instead (I is not a pivot).
    const auto fromTonic = suggest ({ ch (0, chords::major) }, cMajor);
    bool pivot = false;
    for (const auto& s : fromTonic.suggestions)
        if (s.kind == SuggestionKind::Modulation || s.reason.find ("pivot") != std::string::npos)
            pivot = true;
    CHECK (pivot);
}

TEST_CASE ("Minor key: V7 resolves to i")
{
    const auto r = suggest ({ ch (9, chords::minor), ch (11, chords::halfDiminished7), ch (4, chords::dominant7) }, aMinor);
    REQUIRE_FALSE (r.suggestions.empty());
    CHECK (r.suggestions.front().symbol == "Am");
    CHECK (find (r, "F") != nullptr); // V7 -> VI, deceptive
    CHECK (find (r, "F")->label == "Cadence rompue");
}

TEST_CASE ("Second-inversion tonic is read as the cadential 6/4")
{
    const auto r = suggest ({ ch (5, chords::major), ch (0, chords::major) }, cMajor, -2, { 0, 2 });
    REQUIRE (r.context.current.has_value());
    CHECK (r.context.current->origin == ChordOrigin::Cadential);
    CHECK (r.suggestions.front().symbol.rfind ("G", 0) == 0);
}

TEST_CASE ("Inserting between two chords favours what leads to the next one")
{
    // C _ C: G7 (resolves to C) should beat Am.
    const auto r = suggest ({ ch (0, chords::major), ch (0, chords::major) }, cMajor, 0);
    CHECK (rankOf (r, "G7") >= 0);
    CHECK (rankOf (r, "G7") < rankOf (r, "Am"));
    // The same chord as the next one is pushed down.
    CHECK ((find (r, "C") == nullptr || rankOf (r, "C") > 2));
}

TEST_CASE ("A foreign dominant seventh resolves down a fifth or a half step")
{
    // Db7 (tritone substitute of G7) in C major: C comes first.
    const auto r = suggest ({ ch (2, chords::minor7), ch (1, chords::dominant7) }, cMajor);
    CHECK_FALSE (r.context.current.has_value());
    REQUIRE_FALSE (r.suggestions.empty());
    CHECK (r.suggestions.front().symbol == "C");
}

TEST_CASE ("Suggestions are unique and sorted")
{
    const auto r = suggest ({ ch (0, chords::major), ch (5, chords::major), ch (7, chords::major) }, cMajor);
    for (std::size_t i = 1; i < r.suggestions.size(); ++i)
    {
        CHECK (r.suggestions[i - 1].score >= r.suggestions[i].score);
        for (std::size_t j = 0; j < i; ++j)
            CHECK (r.suggestions[i].symbol != r.suggestions[j].symbol);
    }
}

TEST_CASE ("voiceAfter keeps the bass close and moves the upper voices little")
{
    // C major (C3 E4 G4 C5) -> G7: bass G2 (closest to C3), upper voices near the previous ones.
    const std::vector<int> previous { 48, 64, 67, 72 };
    const auto notes = voiceAfter (ch (7, chords::dominant7), PitchClass (7), previous);
    REQUIRE (notes.size() >= 4);
    CHECK (notes.front() == 43);
    CHECK (std::is_sorted (notes.begin(), notes.end()));
    for (std::size_t i = 1; i < notes.size(); ++i)
        CHECK ((notes[i] >= 55 && notes[i] <= 84));

    // Without a previous chord, the bass sits in the C3 octave.
    const auto first = voiceAfter (ch (0, chords::major), PitchClass (0), {});
    CHECK (first.front() == 48);

    // N-TET: 19-TET G7 over its root.
    const Chord g7 (PitchClass (11, 19), chords::dominant7);
    const auto n19 = voiceAfter (g7, PitchClass (11, 19), { 4 * 19, 5 * 19 + 6, 5 * 19 + 11 });
    CHECK (n19.front() % 19 == 11);
}
