#include <catch2/catch_test_macros.hpp>

#include "mbox/instrument/ChordFretting.h"

#include <algorithm>

using namespace mbox;
using namespace mbox::instrument;

namespace
{
    const Fretboard guitar = Fretboard::fromPreset (stringTunings::guitarStandard);

    FrettingRequest requestFor (int root, const theory::ChordQuality& quality, std::vector<int> chosen = {})
    {
        const theory::Chord chord (theory::PitchClass (root), quality);
        return frettingRequest (chord, chord.voicing (48 + root), {}, std::move (chosen));
    }
}

TEST_CASE ("Fingers of the usual shapes")
{
    const auto fingers = [] (std::vector<int> frets) { return fingerVoicing (frets).value().fingers; };

    CHECK (fingers ({ -1, 3, 2, 0, 1, 0 }) == std::vector<int> { 0, 3, 2, 0, 1, 0 }); // C
    CHECK (fingers ({ 3, 2, 0, 0, 0, 3 }) == std::vector<int> { 2, 1, 0, 0, 0, 3 });  // G
    CHECK (fingers ({ -1, -1, 0, 2, 3, 2 }) == std::vector<int> { 0, 0, 0, 1, 3, 2 }); // D: no barre over a higher note
    CHECK (fingers ({ -1, 0, 2, 2, 2, 0 }) == std::vector<int> { 0, 0, 1, 2, 3, 0 }); // A: the open high E forbids a barre
    CHECK_FALSE (fingerVoicing ({ -1, 0, 2, 2, 2, 0 })->barre);
}

TEST_CASE ("Barre chords")
{
    const auto f = fingerVoicing ({ 1, 3, 3, 2, 1, 1 });
    REQUIRE (f);
    CHECK (f->barre == Barre { 1, 0, 5 });
    CHECK (f->fingers == std::vector<int> { 1, 3, 4, 2, 1, 1 });
    CHECK (f->fingersUsed == 4);

    const auto bMinor = fingerVoicing ({ -1, 2, 4, 4, 3, 2 });
    REQUIRE (bMinor);
    CHECK (bMinor->fingers == std::vector<int> { 0, 1, 3, 4, 2, 1 });

    // Five notes to press and an open string above the lowest fret: no hand can hold it.
    CHECK_FALSE (fingerVoicing ({ 1, 3, 3, 2, 0, 1 }));
    CHECK_FALSE (fingerVoicing ({ 1, 2, 3, 4, 5, -1 }));
}

TEST_CASE ("Every shape found can be held")
{
    for (const auto* quality : theory::chords::all())
        for (int root = 0; root < 12; ++root)
        {
            const auto request = requestFor (root, *quality);
            const auto shapes = frettedShapes (guitar, request);
            REQUIRE_FALSE (shapes.empty());
            CHECK (shapes.front().bassKept);
            for (const auto& s : shapes)
            {
                CHECK (fingerVoicing (s.voicing.frets).has_value());
                CHECK (s.voicing.highestFret() - s.voicing.lowestFret() <= 3);
            }
        }
}

TEST_CASE ("A large chord loses its fifth first, never its third or seventh")
{
    // C13 with every tone: seven notes for six strings.
    const theory::Chord c7 (theory::PitchClass (0), theory::chords::dominant7);
    const auto request = frettingRequest (c7, { 48, 52, 55, 58, 62, 65, 69 });
    CHECK (request.classes.size() == 7);
    REQUIRE_FALSE (request.droppable.empty());
    CHECK (request.droppable.front() == 7);
    CHECK (request.degreeOf (9, 12) == "13");

    const auto shapes = frettedShapes (guitar, request);
    REQUIRE_FALSE (shapes.empty());
    const auto& dropped = shapes.front().dropped;
    CHECK_FALSE (dropped.empty());
    CHECK (std::find (dropped.begin(), dropped.end(), 4) == dropped.end());
    CHECK (std::find (dropped.begin(), dropped.end(), 10) == dropped.end());
}

TEST_CASE ("A tone left out by the user is not fretted")
{
    const theory::Chord c (theory::PitchClass (0), theory::chords::major);
    const auto request = frettingRequest (c, { 48, 52 }, { 7 });
    CHECK (request.classes == std::vector<int> { 0, 4 });
}

TEST_CASE ("The shape picked by the user is kept while it plays the chord")
{
    const std::vector<int> barre { 8, 10, 10, 9, 8, 8 }; // C, 8th fret
    auto fretted = fretProgression (guitar, { requestFor (0, theory::chords::major, barre) });
    REQUIRE (fretted.front());
    CHECK (fretted.front()->chosen);
    CHECK (fretted.front()->voicing.frets == barre);

    // Another chord, or another instrument: back to an automatic shape.
    fretted = fretProgression (guitar, { requestFor (0, theory::chords::minor, barre) });
    REQUIRE (fretted.front());
    CHECK_FALSE (fretted.front()->chosen);
    fretted = fretProgression (Fretboard::fromPreset (stringTunings::ukulele), { requestFor (0, theory::chords::major, barre) });
    REQUIRE (fretted.front());
    CHECK_FALSE (fretted.front()->chosen);
    CHECK (fretted.front()->voicing.frets.size() == 4);

    // Another inversion: the bass of the shape no longer fits.
    const theory::Chord c (theory::PitchClass (0), theory::chords::major);
    fretted = fretProgression (guitar, { frettingRequest (c, { 52, 55, 60 }, {}, barre) });
    REQUIRE (fretted.front());
    CHECK_FALSE (fretted.front()->chosen);
}

TEST_CASE ("Shapes in 31-TET")
{
    const auto board = Fretboard::fromPreset (stringTunings::guitarStandard, 22, 31);
    const theory::Chord c (theory::PitchClass (0, 31), theory::chords::major);
    const auto shapes = frettedShapes (board, frettingRequest (c, c.voicing (4 * 31)));
    REQUIRE_FALSE (shapes.empty());
    CHECK (fingerVoicing (shapes.front().voicing.frets, 31));
}

TEST_CASE ("A tone rounded a step away by a change of tuning is still that tone")
{
    // Ebm7 in 31-TET: Eb 8, Gb 16, Bb 26, Db 3; its Gb converted from 12-TET is a F# (15).
    const theory::Chord chord (theory::PitchClass (8, 31), theory::chords::minor7);
    const auto request = frettingRequest (chord, { 132, 139, 150, 158 });
    CHECK (request.classes.size() == 4);
    CHECK (std::find (request.classes.begin(), request.classes.end(), 16) != request.classes.end());
    CHECK (std::find (request.classes.begin(), request.classes.end(), 15) == request.classes.end());
}

TEST_CASE ("The ukulele plays its usual open shapes, whatever the bass")
{
    const auto ukulele = Fretboard::fromPreset (stringTunings::ukulele);
    CHECK (frettedShapes (ukulele, requestFor (9, theory::chords::minor7)).front().voicing.frets == std::vector<int> { 0, 0, 0, 0 });
    CHECK (frettedShapes (ukulele, requestFor (0, theory::chords::major)).front().voicing.frets == std::vector<int> { 0, 0, 0, 3 });
    CHECK (frettedShapes (ukulele, requestFor (5, theory::chords::major)).front().voicing.frets == std::vector<int> { 2, 0, 1, 0 });

    // An all-open shape needs no move of the hand.
    const auto fretted = fretProgression (ukulele, { requestFor (0, theory::chords::major), requestFor (9, theory::chords::minor7) });
    REQUIRE (fretted.back());
    CHECK (fretted.back()->voicing.frets == std::vector<int> { 0, 0, 0, 0 });
}

TEST_CASE ("Shapes close to the written notes")
{
    const auto shapeFor = [] (const Fretboard& board, int root, const theory::ChordQuality& quality, const std::vector<int>& notes)
    {
        auto request = frettingRequest (theory::Chord (theory::PitchClass (root), quality), notes);
        request.written = notes;
        const auto fretted = fretProgression (board, { request });
        REQUIRE (fretted.front());
        return *fretted.front();
    };
    const auto pitches = [] (const Fretboard& board, const FrettedChord& c)
    {
        auto p = c.voicing.pitches (board);
        std::sort (p.begin(), p.end());
        return p;
    };

    // The same notes, in the same octaves, when a hand can take them.
    for (const std::vector<int>& notes : { std::vector<int> { 48, 52, 55 }, { 60, 64, 67 }, { 48, 55, 64 }, { 52, 55, 60 }, { 55, 60, 64, 72 } })
    {
        const auto c = shapeFor (guitar, 0, theory::chords::major, notes);
        CHECK (pitches (guitar, c) == notes);
        CHECK (c.distance == 0);
        CHECK (c.bassKept);
    }
    CHECK (shapeFor (guitar, 0, theory::chords::major, { 48, 52, 55 }).voicing.frets == std::vector<int> { -1, 3, 2, 0, -1, -1 });

    // A bass under the lowest string: the other notes stay.
    const auto low = pitches (guitar, shapeFor (guitar, 0, theory::chords::major, { 36, 55, 60, 64 }));
    CHECK (low.front() == 48);
    CHECK (std::vector<int> (low.end() - 3, low.end()) == std::vector<int> { 55, 60, 64 });

    // Five notes for a wide hand: the bass and the top note stay, rather than the neighbours of each note.
    const auto wide = pitches (guitar, shapeFor (guitar, 0, theory::chords::major7, { 48, 60, 64, 67, 71 }));
    CHECK (wide.front() == 48);
    CHECK (wide.back() == 71);

    // Under the range of the ukulele: the same chord an octave higher.
    const auto ukulele = Fretboard::fromPreset (stringTunings::ukulele);
    CHECK (pitches (ukulele, shapeFor (ukulele, 0, theory::chords::major, { 48, 52, 55 })) == std::vector<int> { 60, 64, 67 });
}

TEST_CASE ("Distance from the written notes")
{
    CHECK (writtenDistance ({ 48, 52, 55 }, { 55, 48, 52 }, 12) == 0);
    CHECK (writtenDistance ({ 48, 52, 55 }, {}, 12) == 0);
    const int inner = writtenDistance ({ 48, 55, 60 }, { 48, 52, 55, 60 }, 12);
    const int top = writtenDistance ({ 48, 52, 55 }, { 48, 52, 55, 60 }, 12);
    CHECK (inner > 0);
    CHECK (top > inner); // the melody note matters more
    CHECK (writtenDistance ({ 60, 64, 67 }, { 48, 52, 55 }, 12) < writtenDistance ({ 55, 60, 64 }, { 48, 52, 55 }, 12));
}

TEST_CASE ("With written notes, the hand only chooses between equally close shapes, and the user's shape is kept")
{
    const theory::Chord c (theory::PitchClass (0), theory::chords::major);
    auto high = frettingRequest (c, { 60, 64, 67 });
    high.written = { 60, 64, 67 };
    auto low = frettingRequest (c, { 48, 52, 55 });
    low.written = { 48, 52, 55 };
    const auto fretted = fretProgression (guitar, { high, low, high });
    for (const auto& f : fretted)
    {
        REQUIRE (f);
        CHECK (f->distance == 0);
    }
    CHECK (fretted[1]->voicing.frets == std::vector<int> { -1, 3, 2, 0, -1, -1 });

    low.chosen = { -1, 3, 2, 0, 1, 0 };
    const auto kept = fretProgression (guitar, { low }).front();
    REQUIRE (kept);
    CHECK (kept->chosen);
    CHECK (kept->voicing.frets == low.chosen);
    CHECK (kept->distance > 0);
}
