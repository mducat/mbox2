#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/NoteNaming.h"
#include "mbox/theory/SpeciesCounterpoint.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    constexpr int C = 0, D = 1, E = 2, F = 3, G = 4, A = 5, B = 6;

    CounterpointExercise dorian (Species sp, bool above = true)
    {
        const auto& cf = classicCantusFirmi().front();
        return { cf.notes, cf.mode, sp, above };
    }

    /** Notes of the same length, one after the other from `start`. */
    std::vector<CpNote> notes (std::initializer_list<CpPitch> pitches, int length, int start = 0)
    {
        std::vector<CpNote> line;
        int t = start;
        for (const auto& p : pitches)
        {
            line.push_back ({ p, t, length });
            t += length;
        }
        return line;
    }

    bool has (const std::vector<CpIssue>& issues, CpRule rule)
    {
        return std::any_of (issues.begin(), issues.end(), [rule] (const CpIssue& i) { return i.rule == rule; });
    }

    int errorsOf (const std::vector<CpIssue>& issues)
    {
        return static_cast<int> (std::count_if (issues.begin(), issues.end(),
                                                [] (const CpIssue& i) { return i.severity == CpSeverity::error; }));
    }

    // Fux's own first-species answer over the Dorian cantus.
    std::vector<CpNote> fuxDorianFirst()
    {
        return notes ({ cpPitch (A, 4), cpPitch (A, 4), cpPitch (G, 4), cpPitch (A, 4), cpPitch (B, 4), cpPitch (C, 5),
                        cpPitch (C, 5), cpPitch (B, 4), cpPitch (D, 5), cpPitch (C, 5, 1), cpPitch (D, 5) },
                      kCpTicksPerBar);
    }
} // namespace

TEST_CASE ("Counterpoint intervals are told by their spelling", "[counterpoint]")
{
    ScopedNoteNaming english (NoteNaming::English);

    CHECK (intervalBetween (cpPitch (D, 4), cpPitch (A, 4)).isFifth());
    CHECK (intervalBetween (cpPitch (B, 3), cpPitch (F, 4)).isTritone());
    CHECK_FALSE (intervalBetween (cpPitch (B, 3), cpPitch (F, 4)).isConsonant());
    CHECK_FALSE (intervalBetween (cpPitch (C, 4), cpPitch (F, 4)).isConsonant()); // the fourth
    CHECK (intervalBetween (cpPitch (E, 4), cpPitch (C, 5, 1)).isConsonant());   // major sixth
    CHECK (intervalBetween (cpPitch (E, 4), cpPitch (C, 5, 1)).name() == "sixte majeure");
    CHECK (intervalBetween (cpPitch (A, 4), cpPitch (C, 4)).name() == "sixte majeure"); // order does not matter
    CHECK (intervalBetween (cpPitch (D, 4), cpPitch (F, 5)).name() == "dixi\xC3\xA8me mineure");
    CHECK (intervalBetween (cpPitch (D, 4), cpPitch (F, 5)).figure() == "10");
    CHECK (intervalBetween (cpPitch (C, 4), cpPitch (C, 5)).isPerfect());
    CHECK (cpPitch (C, 4, 1).name() == "C#4");
}

TEST_CASE ("Counterpoint notes are placed in any N-TET", "[counterpoint]")
{
    CHECK (cpPitch (C, 4).noteNumber (12) == 60);
    CHECK (cpPitch (D, 4).noteNumber (12) == 62);
    CHECK (cpPitch (C, 4, 1).noteNumber (12) == 61);
    CHECK (cpPitch (B, 3).noteNumber (12) == 59);
    // 19-TET: whole tone = 3 steps, sharp = 1 step; 31-TET: whole tone = 5, sharp = 2.
    CHECK (cpPitch (C, 4).noteNumber (19) == 95);
    CHECK (cpPitch (D, 4).noteNumber (19) == 98);
    CHECK (cpPitch (C, 4, 1).noteNumber (19) == 96);
    CHECK (cpPitch (D, 4, -1).noteNumber (19) == 97); // Db is not C# in 19-TET
    CHECK (cpPitch (D, 4).noteNumber (31) == 160);
    CHECK (cpPitch (C, 4, 1).noteNumber (31) == 157);
}

TEST_CASE ("Fux's first-species answer has no fault", "[counterpoint]")
{
    const auto issues = checkCounterpoint (dorian (Species::first), fuxDorianFirst());
    CHECK (errorsOf (issues) == 0);
    CHECK (has (issues, CpRule::repeatedNote)); // A-A and C-C: allowed, noted
}

TEST_CASE ("First species faults are found", "[counterpoint]")
{
    auto line = fuxDorianFirst();

    SECTION ("parallel fifths")
    {
        line[1].pitch = cpPitch (C, 5); // F-C (fifth)...
        line[2].pitch = cpPitch (B, 4); // ...E-B (fifth), both voices down
        const auto issues = checkCounterpoint (dorian (Species::first), line);
        CHECK (has (issues, CpRule::parallelFifths));
    }
    SECTION ("dissonance")
    {
        line[3].pitch = cpPitch (G, 4); // G over D: a fourth
        CHECK (has (checkCounterpoint (dorian (Species::first), line), CpRule::harmonicDissonance));
    }
    SECTION ("no leading tone at the cadence")
    {
        line[9].pitch = cpPitch (C, 5); // C natural: minor sixth E-C
        const auto issues = checkCounterpoint (dorian (Species::first), line);
        CHECK (has (issues, CpRule::cadence));
    }
    SECTION ("bad start under the cantus")
    {
        auto ex = dorian (Species::first, false);
        auto low = notes ({ cpPitch (G, 3) }, kCpTicksPerBar); // a fifth under D
        CHECK (has (checkCounterpoint (ex, low, false), CpRule::badStart));
    }
    SECTION ("tritone leap")
    {
        line[4].pitch = cpPitch (B, 4);
        line[5].pitch = cpPitch (F, 5);
        CHECK (has (checkCounterpoint (dorian (Species::first), line, false), CpRule::forbiddenLeap));
    }
    SECTION ("incomplete")
    {
        line.resize (5);
        CHECK (has (checkCounterpoint (dorian (Species::first), line, true), CpRule::incomplete));
        CHECK_FALSE (has (checkCounterpoint (dorian (Species::first), line, false), CpRule::incomplete));
    }
}

TEST_CASE ("Weak-beat dissonances: passing notes and neighbours", "[counterpoint]")
{
    const auto second = dorian (Species::second);
    // Over D4: A4 (fifth) then G4 (fourth), then over F4...
    SECTION ("passing note: allowed")
    {
        const std::vector<CpNote> line { { cpPitch (A, 4), 0, 4 }, { cpPitch (G, 4), 4, 4 }, { cpPitch (F, 4), 8, 4 } };
        CHECK_FALSE (has (checkCounterpoint (second, line, false), CpRule::unresolvedDissonance));
    }
    SECTION ("dissonance left by a leap: wrong")
    {
        const std::vector<CpNote> line { { cpPitch (A, 4), 0, 4 }, { cpPitch (G, 4), 4, 4 }, { cpPitch (C, 5), 8, 4 } };
        CHECK (has (checkCounterpoint (second, line, false), CpRule::unresolvedDissonance));
    }
    SECTION ("the next note decides")
    {
        const std::vector<CpNote> line { { cpPitch (A, 4), 0, 4 }, { cpPitch (G, 4), 4, 4 } };
        CHECK_FALSE (has (checkCounterpoint (second, line, false), CpRule::unresolvedDissonance));
        CHECK (has (checkCounterpoint (second, line, true), CpRule::unresolvedDissonance));
    }
    SECTION ("neighbour: not in 2nd species, fine in 3rd")
    {
        const std::vector<CpNote> halves { { cpPitch (A, 4), 0, 4 }, { cpPitch (G, 4), 4, 4 }, { cpPitch (A, 4), 8, 4 } };
        CHECK (has (checkCounterpoint (second, halves, false), CpRule::unresolvedDissonance));

        const std::vector<CpNote> quarters { { cpPitch (A, 4), 0, 2 }, { cpPitch (G, 4), 2, 2 }, { cpPitch (A, 4), 4, 2 },
                                             { cpPitch (B, 4), 6, 2 }, { cpPitch (C, 5), 8, 2 } };
        CHECK_FALSE (has (checkCounterpoint (dorian (Species::third), quarters, false), CpRule::unresolvedDissonance));
    }
    SECTION ("dissonance on the downbeat")
    {
        const std::vector<CpNote> line { { cpPitch (A, 4), 0, 4 }, { cpPitch (A, 4), 4, 4 }, { cpPitch (G, 4), 8, 4 } };
        CHECK (has (checkCounterpoint (second, line, false), CpRule::strongBeatDissonance)); // G over F: a second
    }
}

TEST_CASE ("Fourth species suspensions", "[counterpoint]")
{
    auto ex = dorian (Species::fourth);
    SECTION ("7-6 resolves well")
    {
        // 7-6 over E4 (bar 3): D5 tied from bar 2 (a sixth over F4), resolving to C5 (a sixth over E4).
        std::vector<CpNote> line { { cpPitch (A, 4), 4, 8 },   // over D (5th), tied over F (3rd)
                                   { cpPitch (D, 5), 12, 8 },  // over F (6th), tied over E: seventh
                                   { cpPitch (C, 5), 20, 8 } }; // resolution over E: sixth, tied over D: seventh
        const auto issues = checkCounterpoint (ex, line, false);
        CHECK_FALSE (has (issues, CpRule::badSuspension));
        CHECK_FALSE (has (issues, CpRule::forbiddenSuspension));
        CHECK (errorsOf (issues) == 0);
    }
    SECTION ("a suspension that rises is wrong")
    {
        std::vector<CpNote> line { { cpPitch (A, 4), 4, 8 }, { cpPitch (D, 5), 12, 8 }, { cpPitch (E, 5), 20, 4 } };
        CHECK (has (checkCounterpoint (ex, line, false), CpRule::badSuspension));
    }
    SECTION ("2-1 is forbidden")
    {
        // F4 (unison over F4) tied over E4: a second, resolving to the unison E4.
        std::vector<CpNote> line { { cpPitch (A, 4), 4, 8 }, { cpPitch (F, 4), 12, 8 }, { cpPitch (E, 4), 20, 4 } };
        const auto issues = checkCounterpoint (ex, line, false);
        CHECK (has (issues, CpRule::forbiddenSuspension));
    }
}

TEST_CASE ("The guided exercise suggests notes that make no error", "[counterpoint]")
{
    auto ex = dorian (Species::first);
    const auto first = possibleNextPitches (ex, {}, kCpTicksPerBar);
    REQUIRE_FALSE (first.empty());
    for (const auto& p : first)
    {
        const auto iv = intervalBetween (p, ex.cantus.front());
        CHECK (iv.isPerfect());
    }
    // After Fux's first notes, the suggestion contains Fux's next note.
    auto line = fuxDorianFirst();
    line.resize (4);
    const auto next = possibleNextPitches (ex, line, kCpTicksPerBar);
    CHECK (std::find (next.begin(), next.end(), cpPitch (B, 4)) != next.end());
    CHECK (nextCounterpointLengths (ex, line) == std::vector<int> { kCpTicksPerBar });
    // 4th species: after the opening rest, a half tied over the bar line (or, if need be, a plain half).
    CHECK (counterpointLengthsAt (dorian (Species::fourth), 4) == std::vector<int> { 8, 4 });
    CHECK (counterpointLengthsAt (dorian (Species::fourth), 10 * kCpTicksPerBar) == std::vector<int> { kCpTicksPerBar });
}

TEST_CASE ("A counterpoint is written in every species, mode and position", "[counterpoint]")
{
    for (const auto& cf : classicCantusFirmi())
        for (int sp = 1; sp <= 5; ++sp)
            for (const bool above : { true, false })
            {
                const CounterpointExercise ex { cf.notes, cf.mode, static_cast<Species> (sp), above };
                const auto line = writeCounterpoint (ex);
                INFO (std::string (cf.name) << ", species " << sp << (above ? " above" : " below"));
                REQUIRE_FALSE (line.empty());
                CHECK (line.back().end() == static_cast<int> (cf.notes.size()) * kCpTicksPerBar);
                CHECK (errorsOf (checkCounterpoint (ex, line)) == 0);
            }
}

TEST_CASE ("Other variants give other counterpoints", "[counterpoint]")
{
    const auto ex = dorian (Species::first);
    const auto a = writeCounterpoint (ex, 0);
    const auto b = writeCounterpoint (ex, 1);
    REQUIRE_FALSE (a.empty());
    REQUIRE_FALSE (b.empty());
    CHECK (a != b);
    CHECK (writeCounterpoint (ex, 0) == a);
}
