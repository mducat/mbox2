#include <catch2/catch_test_macros.hpp>

#include "mbox/notation/ChordSheet.h"
#include "mbox/notation/TabReader.h"

using namespace mbox;
using namespace mbox::notation;

namespace
{
    using Frets = std::vector<int>;
    const auto& guitar = instrument::stringTunings::guitarStandard;
    const Frets c { -1, 3, 2, 0, 1, 0 }, g { 3, 2, 0, 0, 0, 3 }, am { -1, 0, 2, 2, 1, 0 }, f { 1, 3, 3, 2, 1, 1 }, high { -1, 10, 12, 12, 11, 10 };
}

TEST_CASE ("Shapes typed one after the other")
{
    const auto tab = parseTab ("x02210 320003, x-10-12-12-11-10\nx 3 2 0 1 0 x(10)(12)(12)(11)(10)", guitar);
    CHECK (tab.errors.empty());
    CHECK (tab.chords == std::vector<TabChord> { { am, "", 0 }, { g, "", 0 }, { high, "", 0 }, { c, "", 0 }, { high, "", 0 } });
}

TEST_CASE ("Shapes with names and bar lines")
{
    const auto tab = parseTab ("| Am x02210 G:320003 | C x32010 | % | x02210 / / 320003 |", guitar);
    CHECK (tab.errors.empty());
    CHECK (tab.chords == std::vector<TabChord> { { am, "Am", 24 }, { g, "G", 24 }, { c, "C", 0 }, { c, "C", 0 }, { am, "", 36 }, { g, "", 12 } });
    CHECK (parseTab ("x02210 / x32010", guitar).chords.front().ticks == 96);
}

TEST_CASE ("Shapes that cannot be read")
{
    const auto tab = parseTab ("x0221 x02210 bonjour xxxxx3 x-30-2-2-1-0 Am", guitar);
    CHECK (tab.chords.size() == 1);
    REQUIRE (tab.errors.size() == 5);
    CHECK (tab.errors[0].reason == "5 cordes au lieu de 6");
    CHECK (tab.errors[4].token == "Am");
    CHECK (parseTab ("", guitar).chords.empty());
    CHECK (parseTab ("| | % / ||", guitar).chords.empty());
}

TEST_CASE ("A system of tablature, with names and lyrics")
{
    const auto tab = parseTab (R"(Ma chanson - couplet

  C         G        Am
e|--0-------3-------|--0---------------|
B|--1-------0-------|--1---------------|
G|--0-------0-------|--2---------------|
D|--2-------0-------|--2---------------|
A|--3-------2-------|--0---------------|
E|----------3-------|------------------|
   La la la - la
)", guitar);
    CHECK (tab.errors.empty());
    CHECK (tab.chords == std::vector<TabChord> { { c, "C", 24 }, { g, "G", 24 }, { am, "Am", 0 } });
}

TEST_CASE ("Arpeggios, repeated strokes and lone notes")
{
    const auto tab = parseTab (R"(
e|-----0-------|-0-0-0-3-3-3-|-0-----------|
B|---1---1-----|-1-1-1-0-0-0-|-1---1h3-----|
G|-0-------0---|-0-0-0-0-0-0-|-2-----------|
D|-------------|-2-2-2-0-0-0-|-2-----------|
A|-3-----------|-3-3-3-2-2-2-|-0-----------|
E|-------------|-------3-3-3-|-------------|
)", guitar);
    CHECK (tab.chords == std::vector<TabChord> { { { -1, 3, -1, 0, 1, 0 }, "", 0 }, { c, "", 24 }, { g, "", 24 }, { am, "", 0 } });
    CHECK (tab.loneNotes == 1);
}

TEST_CASE ("Two-digit frets, held bars, other dashes")
{
    const auto tab = parseTab ("e|-10---|------|------|\n"
                               "B|-11---|------|------|\n"
                               "G|-12---|------|------|\n"
                               "D|-12---|------|------|\n"
                               "A|-10---|------|------|\n"
                               "E|\xe2\x80\x93\xe2\x80\x93\xe2\x80\x93\xe2\x80\x93\xe2\x80\x93\xe2\x80\x93|------|------| x2\n", guitar);
    CHECK (tab.chords == std::vector<TabChord> { { high, "", 96 }, { high, "", 0 } });
    // "9" right-aligned under "10".
    const auto aligned = parseTab ("e|-10-|\nB|-10-|\nG|--9-|\nD|----|\nA|----|\nE|----|", guitar);
    REQUIRE (aligned.chords.size() == 1);
    CHECK (aligned.chords.front().frets == Frets { -1, -1, -1, 9, 10, 10 });
}

TEST_CASE ("A system without bar lines: a bar per chord")
{
    const auto tab = parseTab ("--0--3--\n--1--0--\n--0--0--\n--2--0--\n--3--2--\n-----3--", guitar);
    CHECK (tab.chords == std::vector<TabChord> { { c, "", 0 }, { g, "", 0 } });
}

TEST_CASE ("The names of the strings give the instrument and the order of the lines")
{
    const auto dropD = parseTab ("e|-2-|\nB|-3-|\nG|-2-|\nD|-0-|\nA|-0-|\nD|-0-|", guitar);
    CHECK (dropD.writtenFor == &instrument::stringTunings::guitarDropD);
    const auto ukulele = parseTab ("A|-3-|\nE|-0-|\nC|-0-|\nG|-0-|", guitar);
    CHECK (ukulele.writtenFor == &instrument::stringTunings::ukulele);
    REQUIRE (ukulele.chords.size() == 1);
    CHECK (ukulele.chords.front().frets == Frets { 0, 0, 0, 3 });
    const auto upsideDown = parseTab ("E|---|\nA|-3-|\nD|-2-|\nG|-0-|\nB|-1-|\ne|-0-|", guitar);
    REQUIRE (upsideDown.chords.size() == 1);
    CHECK (upsideDown.writtenFor == nullptr);
    CHECK (upsideDown.chords.front().frets == c);

    const auto wrong = parseTab ("--3--\n--0--\n--0--\n--0--", guitar);
    CHECK (wrong.chords.empty());
    CHECK (wrong.errors.size() == 1);
}

TEST_CASE ("What writeTab writes is read back")
{
    const std::vector<TabChord> chords { { c, "C", 0 }, { g, "", 24 }, { f, "Fmaj7", 18 }, { high, "", 6 }, { am, "Am", 72 }, { g, "G", 24 },
                                         { high, "", 12 }, { f, "", 12 }, { c, "", 12 }, { g, "", 12 }, { c, "", 0 }, { c, "", 96 } };
    for (const int columns : { 30, 84, 200 })
    {
        const auto text = writeTab (chords, guitar, {}, columns);
        INFO (text);
        const auto read = parseTab (text, guitar);
        CHECK (read.errors.empty());
        CHECK (read.chords == chords);
    }

    const theory::TimeSignature sixEight { 6, 8 };
    const std::vector<TabChord> compound { { c, "", 18 }, { g, "", 18 }, { am, "", 0 }, { f, "", 24 }, { c, "", 12 } };
    CHECK (parseTab (writeTab (compound, guitar, sixEight), guitar, sixEight).chords == compound);

    for (const auto* preset : instrument::stringTunings::presets())
    {
        const std::vector<TabChord> open { { Frets (preset->openNotes.size(), 2), "", 0 } };
        const auto read = parseTab (writeTab (open, *preset), *preset);
        CHECK (read.chords == open);
        CHECK (read.writtenFor == nullptr);
    }
}

TEST_CASE ("The exported text tablature is read back")
{
    ChordSheet sheet;
    sheet.title = "Essai";
    sheet.subtitle = "Do majeur";
    sheet.stringNames = tabStringNames (guitar);
    const auto add = [&] (const char* symbol, Frets frets, int ticks)
    {
        ChordSheetChord chord;
        chord.symbol = symbol;
        chord.shape = instrument::FrettedChord { { std::move (frets) }, {}, true, false };
        chord.ticks = ticks;
        sheet.chords.push_back (std::move (chord));
    };
    add ("C", c, 48);
    add ("G", g, 24);
    add ("F", f, 24);
    add ("Am", am, 96);
    sheet.sections = { { "A", 0, 1 } };

    const auto read = parseTab (writeTextTab (sheet), guitar);
    CHECK (read.errors.empty());
    CHECK (read.chords == std::vector<TabChord> { { c, "C", 0 }, { g, "G", 24 }, { f, "F", 24 }, { am, "Am", 96 } });
}
