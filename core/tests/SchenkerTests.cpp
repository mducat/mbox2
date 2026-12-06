#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Schenker.h"

using namespace mbox::theory;

namespace
{
    const Scale cMajor (PitchClass (0), scales::major);

    const Chord C { PitchClass (0), chords::major };
    const Chord Dm { PitchClass (2), chords::minor };
    const Chord F { PitchClass (5), chords::major };
    const Chord G { PitchClass (7), chords::major };
    const Chord G7 { PitchClass (7), chords::dominant7 };

    // Chords one after the other, `beats` each.
    std::vector<ReductionChord> progression (std::vector<Chord> chords, double beats = 4.0)
    {
        std::vector<ReductionChord> out;
        double t = 0.0;
        for (const auto& c : chords)
        {
            out.push_back ({ c, std::nullopt, t, beats });
            t += beats;
        }
        return out;
    }

    // Notes one after the other: { note, beats }.
    std::vector<ReductionNote> line (std::initializer_list<std::pair<int, double>> notes)
    {
        std::vector<ReductionNote> out;
        double t = 0.0;
        for (const auto& [note, beats] : notes)
        {
            out.push_back ({ note, t, beats, -1 });
            t += beats;
        }
        return out;
    }

    NoteRole roleOf (const SchenkerAnalysis& a, int i) { return a.notes[static_cast<std::size_t> (i)].role; }
} // namespace

TEST_CASE ("Ursatz: 3-2-1 over I-V-I")
{
    const auto a = analyseSchenker (line ({ { 64, 4 }, { 62, 4 }, { 60, 4 } }), progression ({ C, G, C }), cMajor);

    REQUIRE (a.urlinie);
    CHECK (a.urlinie->head == 3);
    CHECK (a.urlinie->notes == std::vector<int> { 0, 1, 2 });
    CHECK_FALSE (a.urlinie->interrupted);
    CHECK (a.notes[0].urlinieDegree == 3);
    CHECK (a.notes[1].urlinieDegree == 2);
    CHECK (a.notes[2].urlinieDegree == 1);
    for (const auto& n : a.notes)
        CHECK (n.level == ReductionLevel::background);

    CHECK (a.bass.openingTonic == 0);
    CHECK (a.bass.dominant == 1);
    CHECK (a.bass.closingTonic == 2);
    CHECK (a.ursatzComplete);
    REQUIRE_FALSE (a.remarks.empty());
}

TEST_CASE ("Ursatz: a 5-line over I-ii-I-V-I")
{
    const auto a = analyseSchenker (line ({ { 67, 4 }, { 65, 4 }, { 64, 4 }, { 62, 4 }, { 60, 4 } }),
                                    progression ({ C, Dm, C, G, C }), cMajor);
    REQUIRE (a.urlinie);
    CHECK (a.urlinie->head == 5);
    CHECK (a.urlinie->notes == std::vector<int> { 0, 1, 2, 3, 4 });
    CHECK (a.ursatzComplete);
}

TEST_CASE ("Foreground: passing notes and consonant skips prolong the structural notes")
{
    // E F G E | D B C D | C
    const auto melody = line ({ { 64, 1 }, { 65, 1 }, { 67, 1 }, { 64, 1 },
                                { 62, 1 }, { 59, 1 }, { 60, 1 }, { 62, 1 },
                                { 60, 4 } });
    const auto a = analyseSchenker (melody, progression ({ C, G7, C }), cMajor);

    REQUIRE (a.urlinie);
    CHECK (a.urlinie->head == 3);
    CHECK (a.urlinie->notes == std::vector<int> { 0, 4, 8 });
    CHECK (a.ursatzComplete);

    CHECK (roleOf (a, 1) == NoteRole::passing); // F between E and G
    CHECK (a.notes[1].level == ReductionLevel::foreground);
    CHECK (a.notes[1].prolongs == 0);
    CHECK (roleOf (a, 6) == NoteRole::passing); // C between B and D, over G7
    CHECK (a.notes[2].level == ReductionLevel::middleground); // G on beat 3
    CHECK (roleOf (a, 3) == NoteRole::arpeggiation); // E leaps back down within the C chord
    CHECK (a.notes[3].prolongs == 2);
}

TEST_CASE ("Foreground: neighbour, suspension, anticipation, appoggiatura")
{
    SECTION ("neighbour note")
    {
        const auto a = analyseSchenker (line ({ { 64, 1 }, { 65, 1 }, { 64, 2 }, { 62, 4 }, { 60, 4 } }), progression ({ C, G, C }), cMajor);
        CHECK (roleOf (a, 1) == NoteRole::neighbour);
        CHECK (a.notes[1].prolongs == 0);
        CHECK (a.notes[2].level != ReductionLevel::foreground); // the return of the neighboured note
    }
    SECTION ("suspension")
    {
        // C held from the C chord into the G chord, resolving down to B.
        const auto a = analyseSchenker (line ({ { 64, 2 }, { 72, 2 }, { 72, 2 }, { 71, 2 }, { 72, 4 } }), progression ({ C, G, C }), cMajor);
        CHECK (roleOf (a, 2) == NoteRole::suspension);
        CHECK (a.notes[2].prolongs == 3);
    }
    SECTION ("anticipation")
    {
        // D, then C sounded early over G before the C chord.
        const auto a = analyseSchenker (line ({ { 64, 4 }, { 62, 3 }, { 60, 1 }, { 60, 4 } }), progression ({ C, G, C }), cMajor);
        CHECK (roleOf (a, 2) == NoteRole::anticipation);
        CHECK (a.notes[2].prolongs == 3);
    }
    SECTION ("appoggiatura")
    {
        // E leaps up to B on the downbeat of the F chord, which resolves to A.
        const auto a = analyseSchenker (line ({ { 64, 4 }, { 71, 2 }, { 69, 2 }, { 67, 4 }, { 60, 4 } }), progression ({ C, F, G, C }), cMajor);
        CHECK (roleOf (a, 1) == NoteRole::appoggiatura);
        CHECK (a.notes[1].prolongs == 2);
    }
}

TEST_CASE ("Initial ascent to the head tone")
{
    // C D E | D | C: the line rises to its head tone E, then descends.
    const auto a = analyseSchenker (line ({ { 60, 1 }, { 62, 1 }, { 64, 2 }, { 62, 4 }, { 60, 4 } }), progression ({ C, G, C }), cMajor);
    REQUIRE (a.urlinie);
    CHECK (a.urlinie->notes == std::vector<int> { 2, 3, 4 });
    CHECK (a.ascent == std::vector<int> { 0, 1 });
    CHECK (roleOf (a, 0) == NoteRole::ascent);
}

TEST_CASE ("Interruption: the line stops on 2 over the dominant")
{
    const auto a = analyseSchenker (line ({ { 64, 4 }, { 62, 4 } }), progression ({ C, G }), cMajor);
    REQUIRE (a.urlinie);
    CHECK (a.urlinie->interrupted);
    CHECK (a.urlinie->notes == std::vector<int> { 0, 1 });
    CHECK (a.bass.dominant == 1);
    CHECK (a.bass.closingTonic < 0);
    CHECK_FALSE (a.ursatzComplete);
}

TEST_CASE ("Linear progression: a descending fourth inside one harmony")
{
    // C5 B A G over C (a Quartzug), then D and C.
    const auto a = analyseSchenker (line ({ { 72, 1 }, { 71, 1 }, { 69, 1 }, { 67, 1 }, { 62, 4 }, { 60, 4 } }), progression ({ C, G, C }), cMajor);
    REQUIRE_FALSE (a.progressions.empty());
    const auto& p = a.progressions.front();
    CHECK (p.notes == std::vector<int> { 0, 1, 2, 3 });
    CHECK (p.span == 4);
    CHECK (p.descending);
    CHECK (std::string (linearProgressionName (p.span)) == "Quartzug");
}

TEST_CASE ("Bass arpeggiation with a predominant, mapped to the bass line")
{
    const auto chords = progression ({ C, F, G7, C });
    const auto bassLine = line ({ { 48, 4 }, { 53, 4 }, { 43, 4 }, { 48, 4 } });
    const auto a = analyseSchenker (line ({ { 64, 4 }, { 65, 4 }, { 62, 4 }, { 60, 4 } }), chords, cMajor, bassLine);
    CHECK (a.bass.openingTonic == 0);
    CHECK (a.bass.predominant == 1);
    CHECK (a.bass.dominant == 2);
    CHECK (a.bass.closingTonic == 3);
    CHECK (a.bassNotes == std::vector<int> { 0, 2, 3 });
    CHECK (a.ursatzComplete);
}

TEST_CASE ("Ursatz in 19-TET")
{
    constexpr int n = 19;
    const Scale key (PitchClass (0, n), scales::major);
    const Chord c19 { PitchClass (0, n), chords::major };
    const Chord g19 { PitchClass (11, n), chords::major };
    // E4, D4, C4 in 19-TET (octave 5, steps 6, 3, 0).
    const auto a = analyseSchenker (line ({ { 5 * n + 6, 4 }, { 5 * n + 3, 4 }, { 5 * n, 4 } }), progression ({ c19, g19, c19 }), key);
    REQUIRE (a.urlinie);
    CHECK (a.urlinie->head == 3);
    CHECK (a.ursatzComplete);
}

TEST_CASE ("No Urlinie without a 7-degree key or without a descent")
{
    const Scale pentatonic (PitchClass (0), scales::majorPentatonic);
    const auto a = analyseSchenker (line ({ { 64, 4 }, { 62, 4 }, { 60, 4 } }), progression ({ C, G, C }), pentatonic);
    CHECK_FALSE (a.urlinie);
    CHECK_FALSE (a.remarks.empty());

    const auto rising = analyseSchenker (line ({ { 60, 4 }, { 62, 4 }, { 64, 4 } }), progression ({ C, G, C }), cMajor);
    CHECK_FALSE (rising.urlinie);
    CHECK (rising.notes.size() == 3);
}
