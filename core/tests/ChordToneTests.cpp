#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/ChordTones.h"
#include "mbox/theory/Voicing.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const ChordTone& toneOf (const std::vector<ChordTone>& tones, const std::string& degree)
    {
        const auto it = std::find_if (tones.begin(), tones.end(), [&] (const ChordTone& t) { return t.degree == degree; });
        REQUIRE (it != tones.end());
        return *it;
    }
} // namespace

TEST_CASE ("G7: the fifth and the root are optional, the third and the seventh are not")
{
    const Chord g7 (PitchClass (7), chords::dominant7);
    const auto tones = chordTones (g7, { 55, 59, 62, 65 }); // G B D F
    REQUIRE (tones.size() == 4);
    CHECK (tones.front().role == ToneRole::Root);
    CHECK (toneOf (tones, "1").optional);
    CHECK (toneOf (tones, "5").optional);
    CHECK_FALSE (toneOf (tones, "3").optional);
    CHECK_FALSE (toneOf (tones, "b7").optional);
    for (const auto& t : tones)
    {
        CHECK (t.present);
        CHECK_FALSE (t.reason.empty());
    }
}

TEST_CASE ("Triads: the perfect fifth is optional, the root is not; an altered fifth is kept")
{
    const auto c = chordTones (Chord (PitchClass (0), chords::major), { 60, 64, 67 });
    CHECK (toneOf (c, "5").optional);
    CHECK_FALSE (toneOf (c, "1").optional);

    const auto dim = chordTones (Chord (PitchClass (11), chords::diminished), { 59, 62, 65 });
    CHECK_FALSE (toneOf (dim, "b5").optional);
    const auto halfDim = chordTones (Chord (PitchClass (2), chords::halfDiminished7), { 50, 53, 56, 60 });
    CHECK_FALSE (toneOf (halfDim, "b5").optional);
    CHECK (toneOf (halfDim, "1").optional);

    const auto power = chordTones (Chord (PitchClass (0), chords::power5), { 48, 55 });
    CHECK_FALSE (toneOf (power, "5").optional);
}

TEST_CASE ("G13: the 11th and the 9th are optional, the 13th is not")
{
    const Chord g7 (PitchClass (7), chords::dominant7);
    // G B D F A C E
    const auto tones = chordTones (g7, { 43, 59, 62, 65, 69, 72, 76 });
    CHECK (toneOf (tones, "11").optional);
    CHECK (toneOf (tones, "9").optional);
    CHECK_FALSE (toneOf (tones, "13").optional);
    CHECK (toneOf (tones, "11").reason.find ("tierce majeure") != std::string::npos);

    // G7(b9): the altered 9th is part of the name
    const auto b9 = chordTones (g7, { 55, 59, 62, 65, 68 });
    CHECK_FALSE (toneOf (b9, "b9").optional);
    // G9: the 9th is the name
    CHECK_FALSE (toneOf (chordTones (g7, { 55, 59, 65, 69 }), "9").optional);
}

TEST_CASE ("Omitted tones are listed, absent, so that they can be put back")
{
    const Chord g7 (PitchClass (7), chords::dominant7);
    const auto tones = chordTones (g7, { 55, 59, 65, 69, 76 }, { 5 }); // G13 without D and C
    const auto& eleventh = toneOf (tones, "11");
    CHECK_FALSE (eleventh.present);
    CHECK (eleventh.optional);
    CHECK_FALSE (toneOf (tones, "5").present);
}

TEST_CASE ("withoutChordTone removes every octave of a tone, keeping at least two notes")
{
    const Chord c (PitchClass (0), chords::major);
    CHECK (withoutChordTone (c, { 48, 60, 64, 67 }, 0) == std::vector<int> { 64, 67 });
    CHECK (withoutChordTone (c, { 60, 64, 67 }, 7) == std::vector<int> { 60, 64 });
    CHECK_FALSE (withoutChordTone (c, { 60, 64 }, 4).has_value());
    CHECK_FALSE (withoutChordTone (c, { 60, 64, 67 }, 2).has_value()); // not there
}

TEST_CASE ("withChordTone puts the root under the bass and other tones inside the voicing")
{
    const Chord g7 (PitchClass (7), chords::dominant7);
    // Rootless G7 (B D F): the root goes back to the bass.
    CHECK (withChordTone (g7, { 59, 62, 65 }, 0) == std::vector<int> { 55, 59, 62, 65 });
    // G7 without its fifth: D goes back between B and F, above the bass.
    const auto fifth = withChordTone (g7, { 43, 59, 65 }, 7);
    REQUIRE (fifth.has_value());
    CHECK (fifth->front() == 43);
    CHECK (fifth->size() == 4);
    CHECK ((*fifth)[1] % 12 == 2);
    // A 9th sits an octave or more above the bass.
    const auto ninth = withChordTone (g7, { 43, 59, 65 }, 2);
    REQUIRE (ninth.has_value());
    CHECK (std::find (ninth->begin(), ninth->end(), 57) != ninth->end()); // A3, above G2 + octave
    CHECK_FALSE (withChordTone (g7, { 43, 59, 65 }, 4).has_value()); // already there
}

TEST_CASE ("Optional tones in 19 and 31-TET")
{
    for (const int n : { 19, 31 })
    {
        const Chord g7 (PitchClass (7, kDefaultDivisions).convertedTo (n), chords::dominant7);
        const auto steps = g7.steps();
        const int rootNote = 4 * n + g7.root().value();
        std::vector<int> notes;
        for (const int s : steps)
            notes.push_back (rootNote + s);
        const auto tones = chordTones (g7, notes);
        REQUIRE (tones.size() == 4);
        CHECK (toneOf (tones, "5").optional);
        CHECK (toneOf (tones, "5").step == edo::fifth (n));
        CHECK_FALSE (toneOf (tones, "3").optional);

        const auto without = withoutChordTone (g7, notes, edo::fifth (n));
        REQUIRE (without.has_value());
        CHECK (without->size() == 3);
        const auto back = withChordTone (g7, *without, edo::fifth (n));
        REQUIRE (back.has_value());
        CHECK (*back == notes);

        // A 9th above the chord: 3 steps of 19-TET, 5 of 31-TET.
        const int ninth = edo::fromSemitones (2, n);
        auto extended = notes;
        extended.push_back (rootNote + n + ninth);
        extended.push_back (rootNote + n + edo::fromSemitones (9, n));
        const auto t13 = chordTones (g7, extended);
        CHECK (toneOf (t13, "9").optional);
        CHECK_FALSE (toneOf (t13, "13").optional);
    }
}

namespace
{
    EditableChord added (EditableChord c, std::initializer_list<int> steps)
    {
        for (const int s : steps)
        {
            const auto next = chordWithInterval (c, s);
            REQUIRE (next.has_value());
            c = *next;
        }
        return c;
    }

    EditableChord removed (EditableChord c, std::initializer_list<int> steps)
    {
        for (const int s : steps)
        {
            const auto next = chordWithoutInterval (c, s);
            REQUIRE (next.has_value());
            c = *next;
        }
        return c;
    }
} // namespace

TEST_CASE ("Adding an interval names the chord again, on the same root")
{
    const EditableChord c { Chord (PitchClass (0), chords::major), { 48, 64, 67, 72 }, {}, "C" };
    CHECK (added (c, { 10 }).symbol == "C7");
    CHECK (added (c, { 10 }).chord.quality().symbol == chords::dominant7.symbol);
    CHECK (added (c, { 10 }).notes.size() == 5);
    CHECK (added (c, { 11 }).symbol == "Cmaj7");
    CHECK (added (c, { 9 }).symbol == "C6"); // not Am7/C
    CHECK (added (c, { 2 }).symbol == "C(add9)");
    CHECK (added (c, { 9, 2 }).symbol == "C6/9");
    CHECK (added (c, { 10, 2 }).symbol == "C9");
    CHECK (added (c, { 10, 2, 9 }).symbol == "C13");
    CHECK (added (c, { 10, 1, 8 }).symbol == "C7(b9,b13)");
    CHECK_FALSE (chordWithInterval (c, 7).has_value()); // already heard

    const EditableChord eb { Chord (PitchClass (3), chords::minor7), { 51, 66, 70, 73 }, {}, "Ebm7" };
    CHECK (added (eb, { 2 }).symbol == "Ebm9");
    CHECK (added (eb, { 2 }).chord == eb.chord);

    const EditableChord dim { Chord (PitchClass (11), chords::diminished), { 47, 62, 65 }, {}, "Bdim" };
    CHECK (added (dim, { 9 }).symbol == "Bdim7");
    CHECK (added (dim, { 10 }).symbol == "Bm7b5");

    const EditableChord power { Chord (PitchClass (0), chords::power5), { 48, 55 }, {}, "C5" };
    CHECK (added (power, { 3 }).symbol == "Cm");
}

TEST_CASE ("What was added can be taken away again")
{
    const EditableChord c { Chord (PitchClass (0), chords::major), { 48, 64, 67, 72 }, {}, "C" };
    for (int step = 1; step < 12; ++step)
        if (const auto more = chordWithInterval (c, step))
        {
            INFO (more->symbol);
            const auto back = chordWithoutInterval (*more, step);
            REQUIRE (back.has_value());
            CHECK (*back == c);
        }

    // C9 + 13 = C13, whose 9th is implied: it can go without a trace in the name...
    const auto c13 = added (c, { 10, 2, 9 });
    const auto without9 = removed (c13, { 2 });
    CHECK (without9.symbol == "C13");
    CHECK (without9.omitted == std::vector<int> { 2 });
    CHECK (added (without9, { 2 }).symbol == "C13");
    // ... but not once the 13th has gone too.
    CHECK (removed (without9, { 9 }).symbol == "C7");
    CHECK (removed (without9, { 9 }).omitted.empty());
}

TEST_CASE ("Optional tones leave without changing the name")
{
    const EditableChord g7 { Chord (PitchClass (7), chords::dominant7), { 43, 59, 62, 65 }, {}, "G7" };
    const auto shell = removed (g7, { 7 });
    CHECK (shell.symbol == "G7");
    CHECK (added (shell, { 2 }).symbol == "G9");
    CHECK (added (shell, { 7 }).omitted.empty());
    CHECK (removed (g7, { 10 }).symbol == "G");
    CHECK (removed (shell, { 10 }).symbol == "G(no5)");
    CHECK (removed (g7, { 4 }).symbol == "G7(no3)");

    const EditableChord c { Chord (PitchClass (0), chords::major), { 48, 64, 67 }, {}, "C" };
    CHECK (removed (c, { 7 }).symbol == "C(no5)");
    CHECK (added (removed (c, { 7 }), { 7 }).symbol == "C");
    CHECK (removed (c, { 4 }).symbol == "C5");
    CHECK_FALSE (chordWithoutInterval (c, 0).has_value()); // the root of a triad
    CHECK_FALSE (chordWithoutInterval (removed (c, { 7 }), 4).has_value()); // one note would remain
}

TEST_CASE ("The bass of a slash chord is not taken for a tension")
{
    const EditableChord dm7 { Chord (PitchClass (2), chords::minor7), { 43, 62, 65, 69, 72 }, {}, "Dm7" }; // Dm7/G
    CHECK (added (dm7, { 2 }).symbol == "Dm9");
    // An altered fifth written in the symbol: no perfect fifth is implied.
    const EditableChord flat5 { Chord (PitchClass (0), chords::dominant7), { 48, 64, 66, 70 }, {}, "C7(b5)" };
    CHECK (added (flat5, { 2 }).symbol == "C9b5");
}

TEST_CASE ("Any step can be added in 19, 31 and 53-TET, and taken away")
{
    for (const int n : { 5, 7, 19, 24, 31, 53 })
    {
        const Chord chord (PitchClass (0, n), chords::major);
        const EditableChord c { chord, chord.voicing (4 * n), {}, chord.symbol() };
        for (int step = 1; step < n; ++step)
        {
            const auto more = chordWithInterval (c, step);
            if (! more)
                continue;
            INFO (n << "-TET, step " << step << ": " << more->symbol);
            CHECK (more->notes.size() == c.notes.size() + 1);
            const auto back = chordWithoutInterval (*more, step);
            REQUIRE (back.has_value());
            CHECK (back->notes == c.notes);
            CHECK (back->symbol == c.symbol);
        }
    }
    const Chord c31 (PitchClass (0, 31), chords::major);
    const EditableChord c { c31, c31.voicing (124), {}, "C" };
    CHECK (added (c, { edo::fromSemitones (10, 31) }).symbol == "C7");
    CHECK (added (c, { 25 }).symbol == "C(m7-32)"); // the harmonic seventh
}

TEST_CASE ("The voicings to cycle through keep the added intervals")
{
    const Chord c7 (PitchClass (0), chords::dominant7);
    CHECK (voicingsWithTensions (c7, { 48, 64, 67, 70 }) == keyboardVoicings (c7, 48));
    const auto voicings = voicingsWithTensions (c7, { 48, 64, 67, 70, 74 });
    REQUIRE_FALSE (voicings.empty());
    for (const auto& v : voicings)
        CHECK (std::any_of (v.begin(), v.end(), [] (int note) { return note % 12 == 2; }));
}
