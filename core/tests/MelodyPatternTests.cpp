#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/MelodyPattern.h"

using namespace mbox::theory;

namespace
{
    constexpr int q = kTicksPerQuarter;
    const Scale cMajor (PitchClass (0), scales::major);

    std::vector<int> pitches (const Motif& m)
    {
        std::vector<int> out;
        for (const auto& n : m)
            out.push_back (n.note);
        return out;
    }

    std::vector<int> starts (const Motif& m)
    {
        std::vector<int> out;
        for (const auto& n : m)
            out.push_back (n.start);
        return out;
    }

    // C E G E in eighth notes, taken at bar 2 over a C chord.
    MelodyPattern arpeggioOfC()
    {
        return makePattern ({ { 60, 4 * q, q / 2 }, { 64, 4 * q + 6, 6 }, { 67, 5 * q, 6 }, { 64, 5 * q + 6, 6 } },
                            "Bloc 1", PitchClass (0));
    }

    // C (bar 1), F (bar 2), G7 (bar 3), Am (bar 4), Ab (bar 5) in 4/4.
    std::vector<PatternChord> chordsInC (int n = 12)
    {
        const auto pc = [n] (int semitones) { return PitchClass (semitones, 12).convertedTo (n); };
        return { { 0, 4 * q, Chord (pc (0), chords::major) },     { 4 * q, 8 * q, Chord (pc (5), chords::major) },
                 { 8 * q, 12 * q, Chord (pc (7), chords::dominant7) }, { 12 * q, 16 * q, Chord (pc (9), chords::minor) },
                 { 16 * q, 20 * q, Chord (pc (8), chords::major) } };
    }
} // namespace

TEST_CASE ("makePattern starts at 0, is monophonic and rounds its length to beats", "[pattern]")
{
    const auto p = makePattern ({ { 64, 30, 12 }, { 60, 24, 12 }, { 67, 36, 3 }, { 72, 36, 6 } }, "x", std::nullopt);
    CHECK (starts (p.notes) == std::vector<int> { 0, 6, 12 });
    CHECK (pitches (p.notes) == std::vector<int> { 60, 64, 67 });
    CHECK (p.notes[0].length == 6);  // cut where E starts
    CHECK (p.notes[1].length == 6);  // cut where G starts
    CHECK (p.span() == 15);
    CHECK (p.length == 2 * q);       // 15 ticks -> two quarter-note beats

    const auto dotted = makePattern ({ { 60, 0, 9 } }, "x", std::nullopt, 18); // beats of a dotted quarter (6/8)
    CHECK (dotted.length == 18);
}

TEST_CASE ("exact and real transpositions", "[pattern]")
{
    const auto p = arpeggioOfC();
    PatternPlacement at { 8 * q, 62, PatternTransposition::exact };
    const auto exact = placePattern (p, at, cMajor, {});
    CHECK (pitches (exact) == std::vector<int> { 60, 64, 67, 64 });
    CHECK (starts (exact) == std::vector<int> { 8 * q, 8 * q + 6, 9 * q, 9 * q + 6 });

    at.transposition = PatternTransposition::real;
    CHECK (pitches (placePattern (p, at, cMajor, {})) == std::vector<int> { 62, 66, 69, 66 }); // D major arpeggio
}

TEST_CASE ("diatonic transposition stays in the key", "[pattern]")
{
    const auto p = arpeggioOfC();
    PatternPlacement at { 0, 62, PatternTransposition::diatonic };
    CHECK (pitches (placePattern (p, at, cMajor, {})) == std::vector<int> { 62, 65, 69, 65 }); // D F A: D minor

    at.anchorNote = 63; // Eb: the scale note below is D
    CHECK (placePattern (p, at, cMajor, {}).front().note == 62);
    CHECK (placedTransposition (p, at, cMajor, {}) == 2);
}

TEST_CASE ("followChord takes the pattern to the chord it is pasted on", "[pattern]")
{
    const auto p = arpeggioOfC();
    const auto chords = chordsInC();

    PatternPlacement at { 4 * q, 64, PatternTransposition::followChord }; // over F, anchor E4
    CHECK (pitches (placePattern (p, at, cMajor, chords)) == std::vector<int> { 65, 69, 72, 69 }); // F A C

    at.anchorNote = 55; // the octave below
    CHECK (pitches (placePattern (p, at, cMajor, chords)) == std::vector<int> { 53, 57, 60, 57 });

    at = { 12 * q, 60, PatternTransposition::followChord }; // over Am: A C E
    CHECK (pitches (placePattern (p, at, cMajor, chords)) == std::vector<int> { 57, 60, 64, 60 });

    at = { 16 * q, 67, PatternTransposition::followChord }; // over Ab, outside the key: the exact interval
    CHECK (pitches (placePattern (p, at, cMajor, chords)) == std::vector<int> { 68, 72, 75, 72 });

    // No chord there, or no chord root: in the key from the anchor.
    at = { 40 * q, 62, PatternTransposition::followChord };
    CHECK (pitches (placePattern (p, at, cMajor, chords)) == std::vector<int> { 62, 65, 69, 65 });
}

TEST_CASE ("fitToChords moves the notes on the beats to chord tones", "[pattern]")
{
    // D E F G in quarter notes: D and F on the beats are not in C.
    const auto p = makePattern ({ { 62, 0, q }, { 64, q, q }, { 65, 2 * q, q }, { 67, 3 * q, q } }, "x", std::nullopt);
    PatternPlacement at { 0, 62, PatternTransposition::exact, true };
    CHECK (pitches (placePattern (p, at, cMajor, chordsInC())) == std::vector<int> { 60, 64, 64, 67 });

    // Off the beat, a passing note stays.
    const auto offBeat = makePattern ({ { 60, 0, 6 }, { 62, 6, 6 } }, "x", std::nullopt);
    CHECK (pitches (placePattern (offBeat, at, cMajor, chordsInC())) == std::vector<int> { 60, 62 });
}

TEST_CASE ("patterns work in 31-TET", "[pattern][microtonal]")
{
    const Scale c31 (PitchClass (0, 31), scales::major);
    const int c4 = 5 * 31; // middle C
    // C E G (steps 0, 10, 18) over C, pasted over G7: G B D.
    const auto p = makePattern ({ { c4, 0, 6 }, { c4 + 10, 6, 6 }, { c4 + 18, 12, 6 } }, "x", PitchClass (0, 31));
    PatternPlacement at { 8 * q, c4 + 18, PatternTransposition::followChord };
    CHECK (pitches (placePattern (p, at, c31, chordsInC (31))) == std::vector<int> { c4 + 18, c4 + 28, c4 + 31 + 5 });

    // Real: neutral steps kept exactly.
    at.transposition = PatternTransposition::real;
    at.anchorNote = c4 + 1;
    CHECK (pitches (placePattern (p, at, c31, {})) == std::vector<int> { c4 + 1, c4 + 11, c4 + 19 });
}

TEST_CASE ("pasteIntoLine clears the region and cuts the note sounding into it", "[pattern]")
{
    const Motif line { { 60, 0, 2 * q }, { 62, 2 * q, q }, { 64, 3 * q, q }, { 65, 4 * q, q } };
    const Motif placed { { 72, q, q / 2 }, { 71, q + 6, q / 2 } };
    const auto out = pasteIntoLine (line, placed, 3 * q); // region: beats 2 and 3
    CHECK (pitches (out) == std::vector<int> { 60, 72, 71, 64, 65 });
    CHECK (out.front().length == q); // the long C is cut

    // Without a region, only the placed notes' span.
    CHECK (pitches (pasteIntoLine (line, placed)) == std::vector<int> { 60, 72, 71, 62, 64, 65 });
}

TEST_CASE ("pattern names and descriptions", "[pattern]")
{
    std::vector<MelodyPattern> patterns { arpeggioOfC() };
    CHECK (nextPatternName (patterns) == "Bloc 2");
    patterns.front().name = "Basse";
    CHECK (nextPatternName (patterns) == "Bloc 1");

    CHECK (describePattern (arpeggioOfC(), cMajor) == "4 notes \xc2\xb7 2 temps \xc2\xb7 ambitus quinte");
    const auto half = makePattern ({ { 60, 0, 18 } }, "x", std::nullopt, 12);
    CHECK (describePattern (half, cMajor) == "1 note \xc2\xb7 2 temps");
}
