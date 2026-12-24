#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/NegativeHarmony.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };
    const Key aMinor { PitchClass (9), Mode::Minor };

    NegativeChord negative (int root, const ChordQuality& q, const Key& key = cMajor, std::vector<int> notes = {})
    {
        return negativeChord (Chord (PitchClass (root), q), notes, key);
    }

    PitchClassSet notesOf (const NegativeChord& c)
    {
        auto set = PitchClassSet::withDivisions (c.chord.divisions());
        for (const int s : c.steps)
            set.insert (c.chord.root().transposed (s));
        return set;
    }

    PitchClassSet reflected (const PitchClassSet& notes, PitchClass tonic)
    {
        auto set = PitchClassSet::withDivisions (notes.divisions());
        for (const auto pc : notes.toVector())
            set.insert (negativePitchClass (pc, tonic));
        return set;
    }
}

TEST_CASE ("The tonic and the fifth swap", "[negative]")
{
    const PitchClass c (0);
    CHECK (negativePitchClass (PitchClass (0), c) == PitchClass (7));
    CHECK (negativePitchClass (PitchClass (4), c) == PitchClass (3));
    CHECK (negativePitchClass (PitchClass (2), c) == PitchClass (5));
    CHECK (negativePitchClass (PitchClass (11), c) == PitchClass (8));
    CHECK (negativePitchClass (PitchClass (0, 31), PitchClass (0, 31)) == PitchClass (18, 31));

    CHECK (negativePairs (cMajor) == std::vector<std::string> { "C ↔ G", "Db ↔ F#", "D ↔ F", "Eb ↔ E", "Ab ↔ B", "A ↔ Bb" });
}

TEST_CASE ("The chords of C major reflected", "[negative]")
{
    CHECK (negative (0, chords::major).symbol == "Cm");
    CHECK (negative (2, chords::minor).symbol == "Bb");
    CHECK (negative (4, chords::minor).symbol == "Ab");
    CHECK (negative (5, chords::major).symbol == "Gm");
    CHECK (negative (7, chords::major).symbol == "Fm");
    CHECK (negative (9, chords::minor).symbol == "Eb");
    CHECK (negative (11, chords::diminished).symbol == "Ddim");

    CHECK (negative (7, chords::dominant7).symbol == "Fm6");
    CHECK (negative (2, chords::minor7).symbol == "Gm7");
    CHECK (negative (0, chords::major7).symbol == "Abmaj7");
    CHECK (negative (11, chords::halfDiminished7).symbol == "Bb7");
    CHECK (negative (7, chords::dominant7).numeral == "iv(6)");
    CHECK (negative (0, chords::major).numeral == "i");
}

TEST_CASE ("A minor key reflects to its parallel major", "[negative]")
{
    CHECK (negative (9, chords::minor, aMinor).symbol == "A");
    CHECK (negative (4, chords::dominant7, aMinor).symbol == "Dm6");
    CHECK (negative (5, chords::major, aMinor).symbol == "C#m");
    CHECK (negative (5, chords::major, aMinor).numeral == "#iii");
    CHECK (negative (0, chords::major, aMinor).numeral == "#vi");
}

TEST_CASE ("Every quality reflects exactly, twice gives the original", "[negative]")
{
    for (const auto* q : chords::all())
        for (int root = 0; root < 12; ++root)
        {
            const PitchClass tonic (2);
            const Key key { tonic, Mode::Major };
            const Chord chord (PitchClass (root), *q);
            const auto once = negativeChord (chord, {}, key);
            INFO (q->name << " " << root << " -> " << once.symbol);
            CHECK (notesOf (once) == reflected (chord.pitchClasses(), tonic));
            CHECK (once.steps.front() == 0);

            std::vector<int> notes;
            for (const int s : once.steps)
                notes.push_back (60 + once.chord.root().value() + s);
            CHECK (notesOf (negativeChord (once.chord, notes, key)) == chord.pitchClasses());
        }
}

TEST_CASE ("In other tunings the reflected chords are the tuning's own chords", "[negative]")
{
    const std::vector<std::pair<int, const ChordQuality*>> diatonic {
        { 0, &chords::major }, { 2, &chords::minor }, { 4, &chords::minor }, { 5, &chords::major }, { 7, &chords::major },
        { 9, &chords::minor }, { 11, &chords::diminished }, { 0, &chords::major7 }, { 2, &chords::minor7 },
        { 7, &chords::dominant7 }, { 11, &chords::halfDiminished7 }, { 11, &chords::diminished7 }
    };
    for (const int n : { 12, 19, 31 })
        for (const auto& [root, q] : diatonic)
        {
            const auto in12 = negative (root, *q);
            const auto c = negativeChord (Chord (PitchClass (root).convertedTo (n), *q), {}, cMajor);
            INFO (n << " " << root << q->symbol << " -> " << c.symbol << " " << c.chord.root().value());
            CHECK (c.symbol == in12.symbol);
            CHECK (c.chord.root() == in12.chord.root().convertedTo (n));
            CHECK (notesOf (c) == c.chord.pitchClasses());
        }

    // Triads and most sevenths are also the exact reflection.
    for (const int n : { 12, 19, 31 })
        for (const auto* q : { &chords::major, &chords::minor, &chords::minor7, &chords::major7 })
        {
            const Chord chord (PitchClass (5, n), *q);
            CHECK (notesOf (negativeChord (chord, {}, cMajor)) == reflected (chord.pitchClasses(), PitchClass (0, n)));
        }
}

TEST_CASE ("Added notes are reflected exactly in other tunings", "[negative]")
{
    // C(add9) in 31-TET.
    const Chord chord (PitchClass (0, 31), chords::major);
    const std::vector<int> notes { 155, 165, 173, 191 };
    const auto c = negativeChord (chord, notes, cMajor);
    CHECK (notesOf (c) == reflected (PitchClassSet::fromNotes (notes, 31), PitchClass (0, 31)));
}

TEST_CASE ("Extensions in the voicing are reflected too", "[negative]")
{
    // G9 = G B D F A -> C Ab F D Bb.
    const auto c = negative (7, chords::dominant7, cMajor, { 43, 59, 62, 65, 69 });
    CHECK (c.symbol == "Bb9");
    CHECK (c.chord == Chord (PitchClass (10), chords::dominant7));
    CHECK (notesOf (c) == PitchClassSet { 0, 8, 5, 2, 10 });

    // An incomplete voicing is still the plain chord.
    CHECK (negative (7, chords::dominant7, cMajor, { 43, 59, 65 }).symbol == "Fm6");
}

TEST_CASE ("Reflected chords are voiced over their root, near the previous chord", "[negative]")
{
    const auto c = negative (7, chords::dominant7, cMajor, { 43, 59, 62, 65, 69 });
    const auto notes = voiceNegativeChord (c, { 48, 60, 63, 67 });
    REQUIRE (notes.size() >= 5);
    CHECK (std::is_sorted (notes.begin(), notes.end()));
    CHECK (PitchClass::fromMidi (notes.front()) == PitchClass (10));
    CHECK (PitchClassSet::fromMidiNotes (notes) == notesOf (c));
}

TEST_CASE ("A line is turned upside down in its register", "[negative]")
{
    const PitchClass c (0);
    // C D E G around E4: G F Eb C.
    CHECK (negativeNote (60, c, 63.5) == 67);
    CHECK (negativeNote (62, c, 63.5) == 65);
    CHECK (negativeNote (64, c, 63.5) == 63);
    CHECK (negativeNote (67, c, 63.5) == 60);
    // An octave higher, the mirror follows.
    CHECK (negativeNote (72, c, 75.5) == 79);
    for (int note = 40; note < 90; ++note)
        CHECK (negativeNote (negativeNote (note, c, 63.0), c, 63.0) == note);
}
