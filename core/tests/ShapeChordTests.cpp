#include <catch2/catch_test_macros.hpp>

#include "mbox/instrument/ChordFretting.h"
#include "mbox/instrument/ShapeChord.h"

using namespace mbox;
using namespace mbox::instrument;

namespace
{
    const Fretboard guitar = Fretboard::fromPreset (stringTunings::guitarStandard);

    std::string nameOf (std::vector<int> frets, bool flats = false, const char* written = nullptr)
    {
        const auto chord = chordOfShape (guitar, frets, flats, written != nullptr ? theory::parseChordSymbol (written) : std::nullopt);
        return chord ? chord->symbol : "-";
    }
}

TEST_CASE ("Chord names of guitar shapes")
{
    CHECK (nameOf ({ -1, 3, 2, 0, 1, 0 }) == "C");
    CHECK (nameOf ({ 0, 3, 2, 0, 1, 0 }) == "C/E");
    CHECK (nameOf ({ 3, 2, 0, 0, 0, 3 }) == "G");
    CHECK (nameOf ({ -1, 0, 2, 0, 1, 0 }) == "Am7");
    CHECK (nameOf ({ -1, 3, 2, 2, 1, 3 }) == "C6"); // the notes of Am7, on C
    CHECK (nameOf ({ -1, 3, 2, 2, 1, 0 }) == "Am/C");
    CHECK (nameOf ({ -1, -1, 0, 2, 1, 2 }) == "D7");
    CHECK (nameOf ({ 0, 2, 2, -1, -1, -1 }) == "E5");
    CHECK (nameOf ({ -1, 1, 3, 3, 3, 1 }) == "A#");
    CHECK (nameOf ({ -1, 1, 3, 3, 3, 1 }, true) == "Bb");
    CHECK (nameOf ({ -1, 3, 2, -1, -1, -1 }) == "C(no5)");
    CHECK (nameOf ({ 0, -1, -1, -1, -1, 0 }) == "-"); // one note, twice
    CHECK (nameOf ({ -1, -1, -1, -1, -1, -1 }) == "-");
    CHECK (nameOf ({ 0, 2, 2 }) == "-");
}

TEST_CASE ("The name written with a shape is kept when it holds its notes")
{
    CHECK (nameOf ({ -1, 3, 2, 2, 1, 0 }, false, "Am7") == "Am7/C");
    CHECK (nameOf ({ -1, 3, 2, 3, -1, -1 }, false, "C9") == "C9"); // C E Bb
    CHECK (nameOf ({ -1, 3, 2, 0, 1, 0 }, false, "F") == "C");     // a mistake
}

TEST_CASE ("The chord of a shape is played with that shape")
{
    // With tones left out, a fifth finger, a thumb, extensions.
    const std::vector<std::vector<int>> shapes { { -1, 3, 2, 3, -1, -1 }, { -1, 3, 2, 3, 3, 3 }, { 2, 0, 0, 2, 3, 2 }, { 3, -1, 3, 4, 5, -1 },
                                                 { -1, 3, 2, -1, -1, -1 }, { 1, 0, 3, 2, 4, 6 }, { 0, 2, 2, -1, -1, -1 }, { -1, 0, 2, 2, 0, 0 } };
    for (const auto& frets : shapes)
    {
        const auto chord = chordOfShape (guitar, frets);
        REQUIRE (chord);
        const auto fretted = fretProgression (guitar, { frettingRequest (chord->chord, chord->notes, chord->omitted, frets) });
        REQUIRE (fretted.front());
        INFO (chord->symbol);
        CHECK (fretted.front()->chosen);
        CHECK (fretted.front()->voicing.frets == frets);
    }
}

TEST_CASE ("Shapes in 31-TET and on the ukulele")
{
    const auto board = Fretboard::fromPreset (stringTunings::guitarStandard, 22, 31);
    const theory::Chord c (theory::PitchClass (0, 31), theory::chords::major);
    const auto shape = frettedShapes (board, frettingRequest (c, c.voicing (4 * 31))).front().voicing.frets;
    const auto chord = chordOfShape (board, shape);
    REQUIRE (chord);
    CHECK (chord->chord == c);
    CHECK (chord->symbol == "C");

    // A neutral third has no name of its own, but the chord is played as written.
    auto neutral = shape;
    for (int s = 0; s < 6; ++s)
        if (const auto i = static_cast<std::size_t> (s); neutral[i] > 0 && board.pitchAt (s, neutral[i]) % 31 == 10)
            --neutral[i];
    if (neutral != shape)
    {
        const auto read = chordOfShape (board, neutral);
        REQUIRE (read);
        CHECK (read->chord.root().value() == 0);
        const auto fretted = fretProgression (board, { frettingRequest (read->chord, read->notes, read->omitted, neutral) });
        CHECK (fretted.front()->voicing.frets == neutral);
    }

    const auto ukulele = Fretboard::fromPreset (stringTunings::ukulele);
    CHECK (chordOfShape (ukulele, { 0, 0, 0, 3 })->symbol == "C");
}

TEST_CASE ("Names of shapes in solfege")
{
    const theory::ScopedNoteNaming solfege (theory::NoteNaming::Solfege);
    CHECK (nameOf ({ -1, 0, 2, 2, 1, 0 }) == "Lam");
    const auto dominant = chordOfShape (guitar, { -1, 3, 2, 3, -1, -1 });
    REQUIRE (dominant);
    CHECK (dominant->chord == theory::Chord (theory::PitchClass (0), theory::chords::dominant7));
}
