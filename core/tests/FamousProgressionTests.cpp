#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/FamousProgressions.h"

#include <set>

using namespace mbox::theory;

namespace
{
    std::string symbols (const ParsedProgression& p)
    {
        std::string s;
        for (const auto& c : p.chords)
            s += (s.empty() ? "" : " ") + c.symbol.text;
        return s;
    }

    std::vector<FamousMatch> recognise (std::string_view text, int divisions = 12, const TimeSignature& meter = {})
    {
        const auto parsed = parseChordProgression (text, meter, NoteNaming::English);
        REQUIRE (parsed.errors.empty());
        std::vector<Chord> chords;
        std::vector<int> ticks;
        for (const auto& c : parsed.chords)
        {
            chords.push_back (c.symbol.chordIn (divisions));
            ticks.push_back (c.ticks);
        }
        return recogniseFamous (chords, ticks, meter);
    }

    /** "id key bars xN" of every match, for readable failures. */
    std::string summary (const std::vector<FamousMatch>& matches)
    {
        std::string s;
        for (const auto& m : matches)
            s += (s.empty() ? "" : ", ") + m.progression->id + " " + m.key.name() + " " + std::to_string (m.first) + "-"
               + std::to_string (m.last) + " x" + std::to_string (m.repeats) + (m.exact ? "" : " ~");
        return s;
    }
}

TEST_CASE ("Famous progressions: the library is well formed", "[famous]")
{
    std::set<std::string> ids;
    for (const auto& p : famousProgressions())
    {
        INFO (p.id);
        CHECK (ids.insert (p.id).second);
        CHECK (findFamousProgression (p.id) == &p);
        CHECK_FALSE (p.name.empty());
        CHECK_FALSE (p.numerals.empty());
        CHECK_FALSE (p.description.empty());

        for (const auto& text : p.variants)
            CHECK (parseChordProgression (text, {}, NoteNaming::English).errors.empty());

        for (const TimeSignature meter : { TimeSignature { 4, 4 }, TimeSignature { 3, 4 }, TimeSignature { 6, 8 }, TimeSignature { 7, 8 } })
        {
            const auto written = realiseFamous (p, PitchClass (0), meter);
            CHECK (written.errors.empty());
            CHECK (written.chords.size() >= 3);
            int total = 0;
            for (const auto& c : written.chords)
            {
                CHECK (c.ticks > 0);
                total += c.ticks;
            }
            CHECK (total % meter.barTicks() == 0);
        }
    }
    CHECK (findFamousProgression ("nothing") == nullptr);
}

TEST_CASE ("Famous progressions: written in any key, spelled by degree", "[famous]")
{
    const auto in = [] (const char* id, int tonic) { return symbols (realiseFamous (*findFamousProgression (id), PitchClass (tonic))); };
    CHECK (in ("pachelbel", 2) == "D A Bm F#m G D G A");
    CHECK (in ("mixolydian", 0) == "C Bb F");
    CHECK (in ("mixolydian", 2) == "D C G");
    CHECK (in ("mixolydian", 9) == "A G D");
    CHECK (in ("andalusian", 9) == "Am G F E");
    CHECK (in ("andalusian", 0) == "Cm Bb Ab G");
    CHECK (in ("andalusian", 6) == "F#m E D C#");
    CHECK (in ("ii-V-I", 3) == "Fm7 Bb7 Ebmaj7 Ebmaj7");
    CHECK (in ("coltrane", 11) == "Bmaj7 D7 Gmaj7 A#7 D#maj7 F#7 Bmaj7");

    const ScopedNoteNaming solfege (NoteNaming::Solfege);
    CHECK (in ("andalusian", 0) == "Dom Sib Lab Sol");
}

TEST_CASE ("Famous progressions: the key follows the mode of the piece", "[famous]")
{
    const Key cMajor { PitchClass (0), Mode::Major }, dMinor { PitchClass (2), Mode::Minor };
    const auto& pachelbel = *findFamousProgression ("pachelbel");
    const auto& andalusian = *findFamousProgression ("andalusian");
    CHECK (keyForProgression (pachelbel, cMajor) == cMajor);
    CHECK (keyForProgression (andalusian, cMajor) == Key { PitchClass (9), Mode::Minor });
    CHECK (keyForProgression (pachelbel, dMinor) == Key { PitchClass (5), Mode::Major });
}

TEST_CASE ("Famous progressions: every one is recognised in every key", "[famous]")
{
    for (const auto& p : famousProgressions())
        for (int tonic = 0; tonic < 12; ++tonic)
        {
            std::vector<Chord> chords;
            std::vector<int> ticks;
            for (int k = 0; k < p.minRepeats; ++k)
                for (const auto& c : realiseFamous (p, PitchClass (tonic)).chords)
                {
                    chords.push_back (c.symbol.chordIn (12));
                    ticks.push_back (c.ticks);
                }
            const auto matches = recogniseFamous (chords, ticks);
            INFO (p.id << " on " << tonic << ": " << summary (matches));
            REQUIRE (matches.size() == 1);
            CHECK (matches[0].progression == &p);
            CHECK (matches[0].key == Key { PitchClass (tonic), p.mode });
            CHECK (matches[0].first == 0);
            CHECK (matches[0].last == static_cast<int> (chords.size()) - 1);
            CHECK (matches[0].repeats == p.minRepeats);
            CHECK (matches[0].exact);
        }
}

TEST_CASE ("Famous progressions: recognised inside a piece, whatever the durations", "[famous]")
{
    CHECK (summary (recognise ("| Ebm | D | A | Bm | F#m | G | D | G | A | D | % |")) == "pachelbel D major 1-8 x1");
    CHECK (summary (recognise ("| C G Am F | C G Am F | C |")) == "axis C major 0-7 x2");
    CHECK (summary (recognise ("| Am G | F E | Am G | F E | Am |")) == "andalusian A minor 0-7 x2");
    // Sevenths for triads, and the other way round.
    CHECK (summary (recognise ("| Dm | G | C |")) == "ii-V-I C major 0-2 x1");
    CHECK (summary (recognise ("| Cmaj7 | G7 | Am7 | Fmaj7 |")) == "axis C major 0-3 x1");
    // Towards other degrees of the piece.
    CHECK (summary (recognise ("| Dm7 G7 | Cmaj7 | Gm7 C7 | Fmaj7 |")) == "ii-V-I C major 0-2 x1, ii-V-I F major 3-5 x1");
}

TEST_CASE ("Famous progressions: a chord replaced or added in a long one", "[famous]")
{
    CHECK (summary (recognise ("| D | A | Bm | F#m | G | D/F# | Em | A |")) == "pachelbel D major 0-7 x1");
    CHECK (summary (recognise ("| D | A | Bm | F#m | G | B7 | G | A |")) == "pachelbel D major 0-7 x1 ~");
    CHECK (summary (recognise ("| D | A | Bm | F#m | F | G | D | G | A |")) == "pachelbel D major 0-8 x1 ~");
    // Not in a short one.
    CHECK (summary (recognise ("| C | G | Am | D |")).empty());
}

TEST_CASE ("Famous progressions: forms", "[famous]")
{
    // Turnaround and substitutions of its own.
    CHECK (summary (recognise ("| Bb7 | Eb7 | Bb7 | Fm7 Bb7 | Eb7 | Edim7 | Bb7 | Dm7 G7 | Cm7 | F7 | Bb7 G7 | Cm7 F7 |"))
           == "blues-jazz Bb major 0-15 x1 ~");
    // Two choruses.
    CHECK (summary (recognise ("| A7 | % | % | % | D7 | % | A7 | % | E7 | D7 | A7 | E7 | A7 | % | % | % | D7 | % | A7 | % | E7 | D7 | A7 | % |"))
           == "blues A major 0-23 x2");
    // Half the length, plain triads.
    CHECK (summary (recognise ("| C | C | F | C | G F | C |")) == "blues C major 0-6 x1");
    // One chord, or a song that only shares its chords.
    CHECK (summary (recognise ("| C7 | % | % | % | % | % | % | % | % | % | % | % |")).empty());
}

TEST_CASE ("Famous progressions: whole songs", "[famous]")
{
    CHECK (summary (recognise ("| Am | G | Am | E | Am | G | Am E | Am | C | G | Am | E | C | G | Am E | Am |"))
           == "passamezzo A minor 0-8 x1, romanesca A minor 9-17 x1");
    CHECK (summary (recognise ("| D A | Bm F#m | G D | G A | D A | Bm F#m | G B7 | G A | D A | Bm F#m | G D | G A |"))
           == "pachelbel D major 0-23 x3 ~");
    // Rhythm changes with other turnarounds: one form, not a list of anatoles.
    CHECK (summary (recognise ("| Bb6 G7 | Cm7 F7 | Dm7 G7 | Cm7 F7 | Fm7 Bb7 | Eb6 Ebm6 | Dm7 G7 | Cm7 F7 |"
                               "| Bb6 G7 | Cm7 F7 | Dm7 G7 | Cm7 F7 | Fm7 Bb7 | Eb6 Ebm6 | Cm7 F7 | Bb6 |"
                               "| D7 | % | G7 | % | C7 | % | F7 | % |"
                               "| Bb6 G7 | Cm7 F7 | Dm7 G7 | Cm7 F7 | Fm7 Bb7 | Eb6 Ebm6 | Cm7 F7 | Bb6 |"))
           == "rhythm-changes Bb major 0-53 x1 ~");
}

TEST_CASE ("Famous progressions: three-chord loops only when repeated", "[famous]")
{
    CHECK (summary (recognise ("| C | F | G | C |")).empty());
    CHECK (summary (recognise ("| C F | G | C F | G | C F | G |")) == "la-bamba C major 0-8 x3");
    CHECK (summary (recognise ("| D C | G | D C | G | D C | G |")) == "mixolydian D major 0-8 x3");
    CHECK (summary (recognise ("| G F | C | G F | C |")).empty()); // V - IV - I in C as well
}

TEST_CASE ("Famous progressions: other tunings and meters", "[famous]")
{
    CHECK (summary (recognise ("| D | A | Bm | F#m | G | D | G | A |", 31)) == "pachelbel D major 0-7 x1");
    CHECK (summary (recognise ("| D | A | Bm | F#m | G | D | G | A |", 19)) == "pachelbel D major 0-7 x1");
    CHECK (summary (recognise ("| Am | % | % | % | Dm | % | Am | % | F7 | E7 | Am | % |", 12, { 6, 8 })) == "blues-minor A minor 0-11 x1");
    CHECK (recogniseFamous ({}, {}).empty());
}
