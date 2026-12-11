#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/ChordSymbol.h"

using namespace mbox::theory;

namespace
{
    std::vector<int> intervalsOf (std::string_view text)
    {
        const auto c = parseChordSymbol (text, nullptr, NoteNaming::English);
        REQUIRE (c.has_value());
        return c->intervals;
    }

    using V = std::vector<int>;
}

TEST_CASE ("parseChordSymbol reads the user's example")
{
    const auto p = parseChordProgression ("Ebm7 Em7 GbM7 Bb7sus4", {}, NoteNaming::English);
    REQUIRE (p.errors.empty());
    REQUIRE (p.chords.size() == 4);

    CHECK (p.chords[0].symbol.root == PitchClass (3));
    CHECK (p.chords[0].symbol.intervals == V { 0, 3, 7, 10 });
    CHECK (p.chords[0].symbol.quality == &chords::minor7);
    CHECK (p.chords[1].symbol.root == PitchClass (4));
    CHECK (p.chords[2].symbol.root == PitchClass (6));
    CHECK (p.chords[2].symbol.intervals == V { 0, 4, 7, 11 });
    CHECK (p.chords[2].symbol.quality == &chords::major7);
    CHECK (p.chords[3].symbol.root == PitchClass (10));
    CHECK (p.chords[3].symbol.intervals == V { 0, 5, 7, 10 });
    CHECK (p.chords[3].symbol.quality == &chords::sus4);
    CHECK (p.chords[3].symbol.text == "Bb7sus4");
    for (const auto& c : p.chords)
        CHECK (c.ticks == 0); // one bar each
}

TEST_CASE ("parseChordSymbol knows the usual qualities")
{
    CHECK (intervalsOf ("C") == V { 0, 4, 7 });
    CHECK (intervalsOf ("CM") == V { 0, 4, 7 });
    CHECK (intervalsOf ("Cm") == V { 0, 3, 7 });
    CHECK (intervalsOf ("Cmin") == V { 0, 3, 7 });
    CHECK (intervalsOf ("C-7") == V { 0, 3, 7, 10 });
    CHECK (intervalsOf ("Cdim") == V { 0, 3, 6 });
    CHECK (intervalsOf ("Co7") == V { 0, 3, 6, 9 });
    CHECK (intervalsOf ("C\xc2\xb0" "7") == V { 0, 3, 6, 9 });
    CHECK (intervalsOf ("Cm7b5") == V { 0, 3, 6, 10 });
    CHECK (intervalsOf ("C\xc3\xb8") == V { 0, 3, 6, 10 });
    CHECK (intervalsOf ("C\xc3\xb8" "7") == V { 0, 3, 6, 10 });
    CHECK (intervalsOf ("Caug") == V { 0, 4, 8 });
    CHECK (intervalsOf ("C+") == V { 0, 4, 8 });
    CHECK (intervalsOf ("C+7") == V { 0, 4, 8, 10 });
    CHECK (intervalsOf ("C7#5") == V { 0, 4, 8, 10 });
    CHECK (intervalsOf ("Csus2") == V { 0, 2, 7 });
    CHECK (intervalsOf ("Csus") == V { 0, 5, 7 });
    CHECK (intervalsOf ("C5") == V { 0, 7 });
    CHECK (intervalsOf ("C6") == V { 0, 4, 7, 9 });
    CHECK (intervalsOf ("Cm6") == V { 0, 3, 7, 9 });
    CHECK (intervalsOf ("C6/9") == V { 0, 4, 7, 9, 14 });
    CHECK (intervalsOf ("C69") == V { 0, 4, 7, 9, 14 });
    CHECK (intervalsOf ("C7") == V { 0, 4, 7, 10 });
    CHECK (intervalsOf ("Cmaj7") == V { 0, 4, 7, 11 });
    CHECK (intervalsOf ("Cmaj") == V { 0, 4, 7, 11 });
    CHECK (intervalsOf ("CMa7") == V { 0, 4, 7, 11 });
    CHECK (intervalsOf ("C\xce\x94") == V { 0, 4, 7, 11 });
    CHECK (intervalsOf ("C^7") == V { 0, 4, 7, 11 });
    CHECK (intervalsOf ("CmMaj7") == V { 0, 3, 7, 11 });
    CHECK (intervalsOf ("Cm(maj7)") == V { 0, 3, 7, 11 });
    CHECK (intervalsOf ("CmM7") == V { 0, 3, 7, 11 });
}

TEST_CASE ("parseChordSymbol stacks tensions, adds and alterations")
{
    CHECK (intervalsOf ("C9") == V { 0, 4, 7, 10, 14 });
    CHECK (intervalsOf ("Cmaj9") == V { 0, 4, 7, 11, 14 });
    CHECK (intervalsOf ("Cm9") == V { 0, 3, 7, 10, 14 });
    CHECK (intervalsOf ("Cm11") == V { 0, 3, 7, 10, 14, 17 });
    CHECK (intervalsOf ("C11") == V { 0, 7, 10, 14, 17 });
    CHECK (intervalsOf ("C13") == V { 0, 4, 7, 10, 14, 21 });
    CHECK (intervalsOf ("Cadd9") == V { 0, 4, 7, 14 });
    CHECK (intervalsOf ("Cadd2") == V { 0, 2, 4, 7 });
    CHECK (intervalsOf ("C2") == V { 0, 2, 4, 7 });
    CHECK (intervalsOf ("Cmadd9") == V { 0, 3, 7, 14 });
    CHECK (intervalsOf ("C7b9") == V { 0, 4, 7, 10, 13 });
    CHECK (intervalsOf ("C7(b9)") == V { 0, 4, 7, 10, 13 });
    CHECK (intervalsOf ("C7(#9,b13)") == V { 0, 4, 7, 10, 15, 20 });
    CHECK (intervalsOf ("C7(b9, #11)") == V { 0, 4, 7, 10, 13, 18 });
    CHECK (intervalsOf ("C13#11") == V { 0, 4, 7, 10, 14, 18, 21 });
    CHECK (intervalsOf ("C9b5") == V { 0, 4, 6, 10, 14 });
    CHECK (intervalsOf ("Cmaj7#11") == V { 0, 4, 7, 11, 18 });
    CHECK (intervalsOf ("C7alt") == V { 0, 4, 10, 13, 15, 20 });
    CHECK (intervalsOf ("C7no3") == V { 0, 7, 10 });
    CHECK (intervalsOf ("C7sus4") == V { 0, 5, 7, 10 });
    CHECK (intervalsOf ("C9sus4") == V { 0, 5, 7, 10, 14 });
    CHECK (intervalsOf ("C7+5") == V { 0, 4, 8, 10 });
    CHECK (intervalsOf ("C7-9") == V { 0, 4, 7, 10, 13 });
}

TEST_CASE ("parseChordSymbol reads roots, accidentals and slash basses")
{
    const auto c = parseChordSymbol ("F#m7/E", nullptr, NoteNaming::English);
    REQUIRE (c.has_value());
    CHECK (c->root == PitchClass (6));
    REQUIRE (c->bass.has_value());
    CHECK (*c->bass == PitchClass (4));
    CHECK (c->text == "F#m7/E");

    CHECK (parseChordSymbol ("C/C", nullptr, NoteNaming::English)->bass == std::nullopt);
    CHECK (parseChordSymbol ("E\xe2\x99\xad" "m7", nullptr, NoteNaming::English)->root == PitchClass (3));
    CHECK (parseChordSymbol ("E\xe2\x99\xad" "m7", nullptr, NoteNaming::English)->text == "Ebm7");
    CHECK (parseChordSymbol ("Cb", nullptr, NoteNaming::English)->root == PitchClass (11));
    CHECK (parseChordSymbol ("C6/9/E", nullptr, NoteNaming::English)->bass == PitchClass (4));

    // F + add9, not Fa + "dd9"
    CHECK (parseChordSymbol ("Fadd9", nullptr, NoteNaming::English)->intervals == V { 0, 4, 7, 14 });
    CHECK (parseChordSymbol ("Faug", nullptr, NoteNaming::English)->intervals == V { 0, 4, 8 });
}

TEST_CASE ("parseChordSymbol reads solfege names")
{
    const auto c = parseChordSymbol ("Sibm7/Lab", nullptr, NoteNaming::Solfege);
    REQUIRE (c.has_value());
    CHECK (c->root == PitchClass (10));
    CHECK (c->bass == PitchClass (8));
    CHECK (c->text == "Sibm7/Lab");

    CHECK (parseChordSymbol ("R\xc3\xa9m7", nullptr, NoteNaming::Solfege)->root == PitchClass (2));
    CHECK (parseChordSymbol ("Do7", nullptr, NoteNaming::Solfege)->intervals == V { 0, 4, 7, 10 });
    // In English naming, "Do7" is D diminished seventh.
    CHECK (parseChordSymbol ("Do7", nullptr, NoteNaming::English)->intervals == V { 0, 3, 6, 9 });
    // The text is written in the naming asked for.
    CHECK (parseChordSymbol ("Bb7", nullptr, NoteNaming::Solfege)->text == "Sib7");
}

TEST_CASE ("parseChordSymbol rejects what is not a chord")
{
    std::string error;
    CHECK_FALSE (parseChordSymbol ("Hm7", &error, NoteNaming::English).has_value());
    CHECK_FALSE (error.empty());
    CHECK_FALSE (parseChordSymbol ("Cxyz", &error, NoteNaming::English).has_value());
    CHECK_FALSE (parseChordSymbol ("C/X", &error, NoteNaming::English).has_value());
    CHECK_FALSE (parseChordSymbol ("", &error, NoteNaming::English).has_value());
}

TEST_CASE ("ChordSymbol realises its chord in N-TET")
{
    const auto c = parseChordSymbol ("Ebm7", nullptr, NoteNaming::English);
    REQUIRE (c.has_value());
    CHECK (c->stepsIn (12) == V { 0, 3, 7, 10 });
    CHECK (c->stepsIn (19) == V { 0, 5, 11, 16 });
    CHECK (c->chordIn (31).divisions() == 31);
    CHECK (c->chordIn (31).root() == PitchClass (3, 12).convertedTo (31));
}

TEST_CASE ("parseChordProgression splits bars")
{
    const auto p = parseChordProgression ("| Dm7 G7 | Cmaj7 | Am7 D7 G7 | % |", TimeSignature { 4, 4 }, NoteNaming::English);
    REQUIRE (p.errors.empty());
    REQUIRE (p.chords.size() == 9);
    CHECK (p.chords[0].ticks == 24);
    CHECK (p.chords[1].ticks == 24);
    CHECK (p.chords[2].ticks == 0);
    CHECK (p.chords[3].ticks == 24); // 2 + 1 + 1 beats
    CHECK (p.chords[4].ticks == 12);
    CHECK (p.chords[5].ticks == 12);
    CHECK (p.chords[6].symbol.text == "Am7"); // % repeats the bar
    CHECK (p.chords[8].ticks == 12);

    // Holds: C for three beats, G7 for one.
    const auto h = parseChordProgression ("| C / / G7 |", TimeSignature { 4, 4 }, NoteNaming::English);
    REQUIRE (h.chords.size() == 2);
    CHECK (h.chords[0].ticks == 36);
    CHECK (h.chords[1].ticks == 12);

    // 6/8: two chords take a dotted quarter each.
    const auto c = parseChordProgression ("| Am E7 |", TimeSignature { 6, 8 }, NoteNaming::English);
    REQUIRE (c.chords.size() == 2);
    CHECK (c.chords[0].ticks == 18);
}

TEST_CASE ("parseChordProgression without bars: one bar per chord, holds add bars")
{
    const auto p = parseChordProgression ("C, Am; F / G7 % xyz", TimeSignature { 3, 4 }, NoteNaming::English);
    REQUIRE (p.chords.size() == 5);
    CHECK (p.chords[0].ticks == 0);
    CHECK (p.chords[2].ticks == 72); // two bars of 3/4
    CHECK (p.chords[4].symbol.text == "G7");
    REQUIRE (p.errors.size() == 1);
    CHECK (p.errors[0].token == "xyz");

    // Commas inside parentheses stay in the symbol.
    const auto q = parseChordProgression ("C7(b9,#11), F", {}, NoteNaming::English);
    REQUIRE (q.errors.empty());
    REQUIRE (q.chords.size() == 2);
    CHECK (q.chords[0].symbol.intervals == V { 0, 4, 7, 10, 13, 18 });
}

TEST_CASE ("chordSymbolVoicings voices over the bass")
{
    const auto c = parseChordSymbol ("Cmaj7/E", nullptr, NoteNaming::English);
    REQUIRE (c.has_value());
    const auto v = chordSymbolVoicings (*c, 12, 52, 60);
    REQUIRE (v.size() == 4);
    for (const auto& voicing : v)
    {
        CHECK (voicing.front() == 52);
        CHECK (voicing.size() == 5);
        CHECK (voicing[1] >= 60);
        CHECK (voicing[1] < 72);
    }

    // A 13th chord drops its fifth and its root (in the bass).
    const auto big = parseChordSymbol ("C13", nullptr, NoteNaming::English);
    const auto w = chordSymbolVoicings (*big, 12, 48, 60);
    REQUIRE_FALSE (w.empty());
    CHECK (w.front().size() == 5); // bass + E Bb D A
}
