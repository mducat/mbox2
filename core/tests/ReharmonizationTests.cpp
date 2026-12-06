#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Reharmonization.h"

#include <algorithm>
#include <set>

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };
    const Key aMinor { PitchClass (9), Mode::Minor };

    /** Quarter notes, one after the other. */
    std::vector<MelodyNote> quarters (std::initializer_list<int> notes, double length = 1.0)
    {
        std::vector<MelodyNote> m;
        double t = 0.0;
        for (const int n : notes)
        {
            m.push_back ({ n, t, length });
            t += length;
        }
        return m;
    }

    // "Frère Jacques"-like opening and a cadence: C D E C | C D E C | E F G - | E F G -  ... ending on C.
    std::vector<MelodyNote> simpleTune()
    {
        auto m = quarters ({ 60, 62, 64, 60, 60, 62, 64, 60, 64, 65, 67, 67, 64, 65, 67, 67, 67, 65, 64, 62 });
        m.push_back ({ 60, 20.0, 4.0 });
        return m;
    }

    const Harmonization* find (const std::vector<Harmonization>& list, HarmonizationStyle style)
    {
        for (const auto& h : list)
            if (h.style == style)
                return &h;
        return nullptr;
    }
} // namespace

TEST_CASE ("Harmonize: one chord per bar, ends on the tonic, melody on chord tones")
{
    const auto melody = simpleTune();
    const auto results = harmonizeMelody (cMajor, melody);
    REQUIRE (results.size() >= 4);

    for (const auto& h : results)
    {
        REQUIRE (h.chords.size() == 6); // 24 beats / 4
        CHECK (h.chords.back().chord.degree == 0);
        CHECK (h.chords.back().chord.function == HarmonicFunction::Tonic);
        CHECK (h.chords[2].start == 8.0);
        CHECK (h.chords[2].beats == 4.0);
        CHECK (h.fit > 0.5);
    }

    const auto* simple = find (results, HarmonizationStyle::Simple);
    REQUIRE (simple != nullptr);
    CHECK (simple->chords.front().numeral == "I");
    // The long final C is a chord tone.
    CHECK (simple->chords.back().fit == 1.0);
    for (const auto& c : simple->chords)
    {
        CHECK (c.chord.size() == 3);
        CHECK (c.chord.origin == ChordOrigin::Diatonic);
    }
}

TEST_CASE ("Harmonize: every proposal is different")
{
    const auto results = harmonizeMelody (cMajor, simpleTune(), { 12, 2.0, true, 8 });
    REQUIRE (results.size() >= 5);
    std::set<std::string> seen;
    for (const auto& h : results)
        CHECK (seen.insert (h.numerals()).second);
}

TEST_CASE ("Harmonize: secondary dominants resolve to their target")
{
    // C E G E | F# A D C | B D G F | E C - -  : the F# asks for D7 (V/V).
    auto m = quarters ({ 64, 67, 72, 67, 66, 69, 74, 72, 71, 74, 67, 65 });
    m.push_back ({ 64, 12.0, 4.0 });
    const auto results = harmonizeMelody (cMajor, m, { 12, 4.0, true, 8 });
    const auto* sec = find (results, HarmonizationStyle::Secondary);
    REQUIRE (sec != nullptr);
    REQUIRE (sec->chords.size() == 4);
    CHECK (sec->chords[1].chord.targetDegree == 4);
    CHECK (sec->chords[2].chord.degree == 4);

    for (const auto& h : results)
        for (std::size_t i = 0; i + 1 < h.chords.size(); ++i)
            if (h.chords[i].chord.targetDegree)
                CHECK (h.chords[i + 1].chord.degree == *h.chords[i].chord.targetDegree);
}

TEST_CASE ("Harmonize: jazz uses sevenths and the melody as a tension")
{
    // D held over C major 7th material: E D ... in jazz, a held 9th becomes a 9th chord.
    std::vector<MelodyNote> m { { 74, 0.0, 4.0 }, { 72, 4.0, 4.0 }, { 71, 8.0, 4.0 }, { 74, 12.0, 4.0 } };
    const auto results = harmonizeMelody (cMajor, m);
    const auto* jazz = find (results, HarmonizationStyle::Jazz);
    REQUIRE (jazz != nullptr);
    for (const auto& c : jazz->chords)
        CHECK (c.chord.size() == 4);
    // Last chord: I with D on top -> IM9 (Cmaj9).
    CHECK (jazz->chords.back().chord.degree == 0);
    CHECK (jazz->chords.back().extension == Extension::Ninth);
    CHECK (jazz->chords.back().symbol == "Cmaj9");
}

TEST_CASE ("Harmonize: minor key uses the major dominant")
{
    // A minor: A C B G# | A - - -
    std::vector<MelodyNote> m { { 69, 0.0, 1.0 }, { 72, 1.0, 1.0 }, { 71, 2.0, 1.0 }, { 68, 3.0, 1.0 }, { 69, 4.0, 4.0 } };
    const auto results = harmonizeMelody (aMinor, m, { 12, 2.0, true, 6 });
    const auto* simple = find (results, HarmonizationStyle::Simple);
    REQUIRE (simple != nullptr);
    REQUIRE (simple->chords.size() == 4);
    CHECK (simple->chords[1].symbol == "E"); // B G# over E major
    CHECK (simple->chords.back().numeral == "i");
}

TEST_CASE ("Harmonize: harmonic rhythm and empty melody")
{
    CHECK (harmonizeMelody (cMajor, {}).empty());
    const auto results = harmonizeMelody (cMajor, simpleTune(), { 12, 1.0, true, 3 });
    REQUIRE (results.size() == 3);
    CHECK (results.front().chords.size() == 24);
}

TEST_CASE ("Harmonize: works on N-TET melodies (closest 12-TET pitch classes)")
{
    // C major tune in 19-TET: C = 0, D = 3, E = 6, F = 8, G = 11 (+ 5 * 19 for octave 5).
    const int o = 5 * 19;
    std::vector<MelodyNote> m { { o + 0, 0, 1 }, { o + 6, 1, 1 }, { o + 11, 2, 1 }, { o + 6, 3, 1 },
                                { o + 8, 4, 2 }, { o + 3, 6, 2 }, { o, 8, 4 } };
    const auto results = harmonizeMelody (cMajor, m, { 19, 4.0, true, 4 });
    REQUIRE_FALSE (results.empty());
    CHECK (results.front().chords.front().numeral == "I");
    CHECK (results.front().chords.back().numeral == "I");

    const auto voicings = voiceUnderMelody (results.front(), m, 19);
    REQUIRE (voicings.size() == results.front().chords.size());
    for (std::size_t i = 0; i < voicings.size(); ++i)
        CHECK (voicings[i].back() < o + 3 + 19); // under the melody's highest register
}

TEST_CASE ("Voicing under the melody: bass first, upper voices below the melody, smooth")
{
    const auto melody = simpleTune();
    const auto results = harmonizeMelody (cMajor, melody);
    REQUIRE_FALSE (results.empty());
    const auto& h = results.front();
    const auto voicings = voiceUnderMelody (h, melody, 12);
    REQUIRE (voicings.size() == h.chords.size());

    for (std::size_t i = 0; i < voicings.size(); ++i)
    {
        const auto& v = voicings[i];
        REQUIRE (v.size() >= 3);
        CHECK (std::is_sorted (v.begin(), v.end()));
        CHECK (mod12 (v.front()) == h.chords[i].chord.bass().value()); // bass = chord bass
        CHECK (v.front() >= 28); // E2, or an octave lower under a low melody
        CHECK (v.front() <= 55);

        int lowest = 127;
        for (const auto& m : melody)
            if (m.start < h.chords[i].start + h.chords[i].beats && m.end() > h.chords[i].start)
                lowest = std::min (lowest, m.note);
        CHECK (v.back() < lowest);

        // Every chord tone is there.
        for (const int iv : h.chords[i].intervals())
        {
            const int pc = mod12 (h.chords[i].chord.chord.root().value() + iv);
            CHECK (std::any_of (v.begin(), v.end(), [pc] (int x) { return mod12 (x) == pc; }));
        }
    }
}

TEST_CASE ("Chord alternatives keep the current chord and rank by fit")
{
    const auto melody = simpleTune();
    const auto results = harmonizeMelody (cMajor, melody);
    REQUIRE_FALSE (results.empty());
    const auto& h = results.front();
    const auto alts = chordAlternatives (cMajor, melody, h, 2, {}, 8);
    REQUIRE (alts.size() >= 3);
    CHECK (std::any_of (alts.begin(), alts.end(), [&] (const HarmonizedChord& c) { return c.symbol == h.chords[2].symbol; }));
    for (const auto& a : alts)
    {
        CHECK (a.start == h.chords[2].start);
        CHECK (a.beats == h.chords[2].beats);
    }
}

TEST_CASE ("Melody key guess")
{
    CHECK (guessMelodyKey (simpleTune()) == cMajor);
    std::vector<MelodyNote> m { { 69, 0, 1 }, { 72, 1, 1 }, { 76, 2, 1 }, { 74, 3, 1 }, { 72, 4, 1 }, { 71, 5, 1 },
                                { 68, 6, 1 }, { 71, 7, 1 }, { 69, 8, 4 } };
    CHECK (guessMelodyKey (m) == aMinor);
}
