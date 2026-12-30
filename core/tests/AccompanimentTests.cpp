#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Accompaniment.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const std::vector<int> cMajor { 48, 64, 67, 72 }; // C3 E4 G4 C5

    std::vector<int> firstNotes (const std::vector<AccompanimentEvent>& events)
    {
        std::vector<int> out;
        for (const auto& e : events)
            out.push_back (e.notes.front());
        return out;
    }

    bool withinChord (const std::vector<AccompanimentEvent>& events, double beats)
    {
        return std::all_of (events.begin(), events.end(), [beats] (const auto& e)
        {
            return e.start >= 0.0 && e.length > 0.0 && e.start + e.length <= beats + 1e-9;
        });
    }
} // namespace

TEST_CASE ("Block chords keep the old behaviour", "[accompaniment]")
{
    const auto events = realiseAccompaniment (cMajor, 4.0, AccompanimentStyle::block);
    REQUIRE (events.size() == 1);
    CHECK (events[0].notes == cMajor);
    CHECK (events[0].start == 0.0);
    CHECK (events[0].length == 4.0);
}

TEST_CASE ("Arpeggios go up (and down) the voicing in eighth notes", "[accompaniment]")
{
    const auto up = realiseAccompaniment (cMajor, 4.0, AccompanimentStyle::arpeggioUp);
    CHECK (firstNotes (up) == std::vector<int> { 48, 64, 67, 72, 48, 64, 67, 72 });
    CHECK (up[1].start == 0.5);
    // Held "with the pedal" until the same note comes back.
    CHECK (up[0].length == 2.0);
    CHECK (up[4].length == 2.0); // cut at the end of the chord
    CHECK (withinChord (up, 4.0));

    const auto upDown = realiseAccompaniment (cMajor, 4.0, AccompanimentStyle::arpeggioUpDown);
    CHECK (firstNotes (upDown) == std::vector<int> { 48, 64, 67, 72, 67, 64, 48, 64 });
    CHECK (withinChord (upDown, 4.0));
}

TEST_CASE ("Alberti bass: low, high, middle, high", "[accompaniment]")
{
    const std::vector<int> triad { 48, 52, 55 };
    const auto events = realiseAccompaniment (triad, 2.0, AccompanimentStyle::alberti);
    CHECK (firstNotes (events) == std::vector<int> { 48, 55, 52, 55 });
    CHECK (std::all_of (events.begin(), events.end(), [] (const auto& e) { return e.length == 0.5; }));
}

TEST_CASE ("Bass and chords alternate the bass with the fifth below", "[accompaniment]")
{
    const auto events = realiseAccompaniment (cMajor, 4.0, AccompanimentStyle::bassChord, 12);
    REQUIRE (events.size() == 4);
    CHECK (events[0].notes == std::vector<int> { 48 });
    CHECK (events[1].notes == std::vector<int> { 64, 67, 72 });
    CHECK (events[2].notes == std::vector<int> { 43 }); // G2
    CHECK (events[3].notes == std::vector<int> { 64, 67, 72 });

    SECTION ("in 19-TET too")
    {
        // C3 E4 G4 in 19-TET: octave 3 * 19 = 57, E = step 6, G = step 11.
        const std::vector<int> c19 { 57, 76 + 6, 76 + 11 };
        const auto e19 = realiseAccompaniment (c19, 4.0, AccompanimentStyle::bassChord, 19);
        REQUIRE (e19.size() == 4);
        CHECK (e19[2].notes == std::vector<int> { 57 + 11 - 19 });
    }

    SECTION ("no fifth over the bass: the bass is repeated")
    {
        const auto inverted = realiseAccompaniment ({ 52, 60, 67 }, 4.0, AccompanimentStyle::bassChord, 12); // C/E
        CHECK (inverted[2].notes == std::vector<int> { 52 });
    }
}

TEST_CASE ("Comping plays the Charleston rhythm", "[accompaniment]")
{
    const auto events = realiseAccompaniment (cMajor, 8.0, AccompanimentStyle::comping);
    REQUIRE (events.size() == 4);
    CHECK (events[0].start == 0.0);
    CHECK (events[1].start == 1.5);
    CHECK (events[2].start == 4.0);
    CHECK (events[3].start == 5.5);
    CHECK (events[1].velocity > events[0].velocity); // the anticipation is accented
}

TEST_CASE ("Strumming alternates down and up strokes", "[accompaniment]")
{
    const auto events = realiseAccompaniment (cMajor, 4.0, AccompanimentStyle::strumming);
    REQUIRE (events.size() == 6);
    const std::vector<bool> up { false, false, true, true, false, true };
    for (std::size_t i = 0; i < events.size(); ++i)
        CHECK (events[i].upStroke == up[i]);
    CHECK (events[0].notes == cMajor);
    CHECK (events[2].notes == std::vector<int> { 64, 67, 72 }); // up strokes skip the bass
    CHECK (events[0].length == 1.0); // rings until the next stroke
    CHECK (withinChord (events, 4.0));
}

TEST_CASE ("Patterns are cut at the end of short chords", "[accompaniment]")
{
    for (const auto style : kAccompanimentStyles)
    {
        for (const double beats : { 1.0, 2.0, 3.0, 4.0, 8.0 })
        {
            const auto events = realiseAccompaniment (cMajor, beats, style);
            CHECK_FALSE (events.empty());
            CHECK (withinChord (events, beats));
            CHECK (std::is_sorted (events.begin(), events.end(), [] (const auto& a, const auto& b) { return a.start < b.start; }));
        }
    }
    CHECK (realiseAccompaniment ({}, 4.0, AccompanimentStyle::alberti).empty());
    CHECK (realiseAccompaniment ({ 60 }, 4.0, AccompanimentStyle::arpeggioUpDown).size() == 8);
}

TEST_CASE ("Accompaniment ids round-trip", "[accompaniment]")
{
    for (const auto style : kAccompanimentStyles)
    {
        CHECK (accompanimentFromId (accompanimentId (style)) == style);
        CHECK_FALSE (accompanimentName (style).empty());
    }
    CHECK (accompanimentFromId ("unknown") == AccompanimentStyle::block);
}

TEST_CASE ("Written strokes: some notes of the chord, when they are written", "[accompaniment]")
{
    const std::vector<int> chord { 60, 64, 67 };
    const auto events = realiseStrokes (chord, 3.0, { { 12, 24, 0 }, { 0, 48, 0b001 }, { 30, 12, 0b110 }, { 36, 12, 0 } });
    REQUIRE (events.size() == 3); // the last one comes after the end of the chord
    CHECK (events[0].notes == std::vector<int> { 60 });
    CHECK (events[0].start == 0.0);
    CHECK (events[0].length == 4.0); // rings past the chord
    CHECK (events[1].notes == chord);
    CHECK (events[1].start == 1.0);
    CHECK (events[2].notes == std::vector<int> { 64, 67 });
    CHECK (events[2].start == 2.5);

    CHECK (realiseStrokes (chord, 3.0, {}).empty());
    CHECK (realiseStrokes ({}, 3.0, { { 0, 12, 0 } }).empty());
    CHECK (realiseStrokes ({ 60 }, 3.0, { { 0, 12, 0b100 } }).empty()); // a note the chord no longer has
}

TEST_CASE ("Rolled chords and tremolos", "[accompaniment]")
{
    const std::vector<int> chord { 48, 60, 64, 67 };
    const auto rolled = realiseAccompaniment (chord, 4.0, AccompanimentStyle::rolled);
    REQUIRE (rolled.size() == 1);
    CHECK (rolled.front().rolled);
    CHECK (rolled.front().notes == chord);

    // Low and high notes in turn, filling the chord.
    const auto tremolo = realiseAccompaniment (chord, 2.0, AccompanimentStyle::tremolo, 12, 0.125);
    REQUIRE (tremolo.size() == 16);
    CHECK (tremolo[0].notes == std::vector<int> { 48, 60 });
    CHECK (tremolo[1].notes == std::vector<int> { 64, 67 });
    CHECK (tremolo[15].start + tremolo[15].length == 2.0);
    for (const auto& e : realiseTremolo ({ 60 }, 1.0, 1.0, 0.25))
        CHECK (e.notes == std::vector<int> { 60 }); // a note alone is repeated

    // Playable at any tempo.
    for (int tempo = 40; tempo <= 300; tempo += 10)
    {
        const double perSecond = tempo / 60.0 / tremoloStepFor (tempo);
        CHECK ((perSecond >= 4.0 && perSecond <= 15.1));
    }

    const auto strokes = realiseStrokes (chord, 4.0, { { 0, 24, 0b1110, ChordGesture::rolled }, { 24, 24, 0b0011, ChordGesture::tremolo } }, 0.25);
    REQUIRE (strokes.size() == 9);
    CHECK (strokes[0].rolled);
    CHECK_FALSE (strokes[1].rolled);
    CHECK (strokes[2].notes == std::vector<int> { 60 });
    CHECK (strokes[2].start == 2.25);
}
