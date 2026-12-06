#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/NeoRiemannian.h"

#include <set>

using namespace mbox::theory;
using namespace mbox::theory::neo;

namespace
{
    Triad major (int root, int n = 12) { return { PitchClass (root, n), true }; }
    Triad minor (int root, int n = 12) { return { PitchClass (root, n), false }; }
} // namespace

TEST_CASE ("P, L, R on 12-TET triads")
{
    CHECK (apply (Op::P, major (0)) == minor (0));  // C -> Cm
    CHECK (apply (Op::L, major (0)) == minor (4));  // C -> Em
    CHECK (apply (Op::R, major (0)) == minor (9));  // C -> Am
    CHECK (apply (Op::P, minor (9)) == major (9));  // Am -> A
    CHECK (apply (Op::L, minor (9)) == major (5));  // Am -> F
    CHECK (apply (Op::R, minor (9)) == major (0));  // Am -> C

    CHECK (major (0).symbol() == "C");
    CHECK (apply (Op::R, major (7)).symbol() == "Em");
}

TEST_CASE ("P, L, R are involutions that keep two notes")
{
    for (const int n : { 12, 19, 31, 53 })
    {
        for (int root = 0; root < n; ++root)
            for (const bool isMajor : { true, false })
            {
                const Triad t { PitchClass (root, n), isMajor };
                for (const auto op : { Op::P, Op::L, Op::R })
                {
                    const auto u = apply (op, t);
                    REQUIRE (apply (op, u) == t);
                    CHECK (u.major != t.major);

                    int common = 0;
                    for (const auto pc : t.notes())
                        common += u.pitchClasses().contains (pc) ? 1 : 0;
                    CHECK (common == 2);
                }
            }
    }
}

TEST_CASE ("Compound words")
{
    CHECK (*applyWord ("N", major (0)) == minor (5));  // C -> Fm
    CHECK (*applyWord ("S", major (0)) == minor (1));  // C -> C#m
    CHECK (*applyWord ("H", major (0)) == minor (8));  // C -> Abm
    CHECK (*applyWord ("RLP", major (0)) == *applyWord ("N", major (0)));
    CHECK (*applyWord ("p l", major (0)) == major (8)); // C -> Cm -> Ab
    CHECK (! applyWord ("PX", major (0)));
    CHECK (*applyWord ("", major (2)) == major (2));

    // LR walks down by fifths: C -> Am -> F
    CHECK (*applyWord ("RL", major (0)) == major (5));
    CHECK (abbreviate ("RLPP") == "NP");
    CHECK (abbreviate ("LPLR") == "HR");
}

TEST_CASE ("Single voice motion")
{
    const auto p = motion (Op::P, major (0));
    CHECK (p.from == PitchClass (4));
    CHECK (p.to == PitchClass (3));
    CHECK (p.steps == -1);

    const auto l = motion (Op::L, major (0));
    CHECK (l.from == PitchClass (0));
    CHECK (l.to == PitchClass (11));
    CHECK (l.steps == -1);

    const auto r = motion (Op::R, major (0));
    CHECK (r.from == PitchClass (7));
    CHECK (r.to == PitchClass (9));
    CHECK (r.steps == 2);

    // 19-TET: P moves the third by one diesis, L by two steps, R by three.
    CHECK (motion (Op::P, major (0, 19)).steps == -1);
    CHECK (motion (Op::L, major (0, 19)).steps == -2);
    CHECK (motion (Op::R, major (0, 19)).steps == 3);
    // 31-TET: P = 2 steps, L = 3, R = 5.
    CHECK (motion (Op::P, major (0, 31)).steps == -2);
    CHECK (motion (Op::L, major (0, 31)).steps == -3);
    CHECK (motion (Op::R, major (0, 31)).steps == 5);
}

TEST_CASE ("Shortest P/L/R path between triads")
{
    CHECK (shortestPath (major (0), major (0)) == "");
    CHECK (shortestPath (major (0), minor (9)) == "R");
    CHECK (shortestPath (major (0), major (5)) == "RL");
    CHECK (shortestPath (major (0), major (4)) == "LP");
    CHECK (shortestPath (major (0), minor (8))->size() == 3); // hexatonic pole

    // In 12-TET the PLR group acts simply transitively: every triad is reachable.
    for (int root = 0; root < 12; ++root)
        for (const bool isMajor : { true, false })
        {
            const Triad target { PitchClass (root), isMajor };
            const auto word = shortestPath (major (0), target);
            REQUIRE (word);
            CHECK (*applyWord (*word, major (0)) == target);
        }

    // 19 and 31-TET: still all connected (the fifth generates every step).
    for (const int n : { 19, 31 })
        for (int root = 0; root < n; ++root)
            CHECK (shortestPath (major (0, n), minor (root, n)));

    // 24-TET: the triads split into two families of quarter-tone transpositions.
    CHECK (shortestPath (major (0, 24), major (2, 24)));
    CHECK (! shortestPath (major (0, 24), major (1, 24)));
}

TEST_CASE ("Supported divisions and chord round trip")
{
    for (const int n : { 12, 17, 19, 24, 31, 41, 53 })
        CHECK (triadSteps (n));
    for (const int n : { 7, 10, 13, 22, 23 })
        CHECK (! triadSteps (n)); // no distinct triads, or M + m != F

    CHECK (triadSteps (19)->majorThird == 6);
    CHECK (triadSteps (31)->minorThird == 8);

    for (const int n : { 12, 19, 31 })
        for (int root = 0; root < n; ++root)
            for (const bool isMajor : { true, false })
            {
                const Triad t { PitchClass (root, n), isMajor };
                CHECK (triadOf (t.chord()) == t);
                CHECK (triadOf (t.pitchClasses()) == t);
                // The rest of the library names the same chord.
                const auto found = identifyChords (t.pitchClasses());
                REQUIRE_FALSE (found.empty());
                CHECK (triadOf (found.front()) == t);
            }

    CHECK (! triadOf (Chord (PitchClass (0), chords::diminished)));
    CHECK (! triadOf (PitchClassSet { 0, 4, 7, 10 }));
}

TEST_CASE ("Tonnetz triangles")
{
    const Tonnetz t12 (12);
    CHECK (t12.noteAt ({ 0, 0 }) == PitchClass (0));
    CHECK (t12.noteAt ({ 1, 0 }) == PitchClass (7));
    CHECK (t12.noteAt ({ 0, 1 }) == PitchClass (4));
    CHECK (t12.noteAt ({ -1, -1 }) == PitchClass (1));

    for (const int n : { 12, 19, 31 })
    {
        const Tonnetz tz (n);
        for (int root = 0; root < n; ++root)
            for (const bool isMajor : { true, false })
            {
                const Triad t { PitchClass (root, n), isMajor };
                const auto at = tz.occurrences (t.root, -n, n, 0, 0);
                REQUIRE_FALSE (at.empty());
                std::set<int> onLattice;
                for (const auto c : tz.triangle (isMajor, at.front()))
                    onLattice.insert (tz.noteAt (c).value());
                std::set<int> expected;
                for (const auto pc : t.notes())
                    expected.insert (pc.value());
                CHECK (onLattice == expected);
            }
    }

    // P, L and R flip a triangle over one of its edges: C and Cm share C-G, C and Am share C-E.
    const auto c = t12.triangle (true, { 0, 0 });
    const auto cm = t12.triangle (false, { 0, 0 });
    CHECK (c[0] == cm[0]);
    CHECK (c[1] == cm[1]);
}
