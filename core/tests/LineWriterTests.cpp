#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/LineWriter.h"

#include <cstdlib>

using namespace mbox::theory;

namespace
{
    // I - vi - ii - V7 - I in C major, with simple keyboard voicings.
    std::vector<LineChord> cadence (int beats = 4)
    {
        return {
            { Chord (PitchClass (0), chords::major),     { 48, 64, 67, 72 }, beats },
            { Chord (PitchClass (9), chords::minor),     { 45, 64, 69, 72 }, beats },
            { Chord (PitchClass (2), chords::minor),     { 50, 65, 69, 74 }, beats },
            { Chord (PitchClass (7), chords::dominant7), { 43, 65, 71, 74 }, beats },
            { Chord (PitchClass (0), chords::major),     { 48, 64, 67, 72 }, beats },
        };
    }

    const Scale cMajor (PitchClass (0), scales::major);

    bool isChordTone (const Chord& c, int note)
    {
        return c.pitchClasses().contains (PitchClass::fromNote (note, c.divisions()));
    }

    // Absolute start beat of every note.
    std::vector<int> starts (const std::vector<LineNote>& line, const std::vector<LineChord>& prog)
    {
        std::vector<int> chordStart;
        int t = 0;
        for (const auto& c : prog)
        {
            chordStart.push_back (t);
            t += c.beats;
        }
        std::vector<int> out;
        for (const auto& n : line)
            out.push_back (chordStart[static_cast<std::size_t> (n.chordIndex)] + n.beat);
        return out;
    }

    // Parallel fifths / octaves between two voices sampled at the same points.
    int parallels (const std::vector<int>& a, const std::vector<int>& b, int divisions = 12)
    {
        const int fifth = edo::fifth (divisions);
        int count = 0;
        for (std::size_t i = 1; i < a.size(); ++i)
        {
            const int i0 = std::abs (a[i - 1] - b[i - 1]) % divisions, i1 = std::abs (a[i] - b[i]) % divisions;
            const int da = a[i] - a[i - 1], db = b[i] - b[i - 1];
            if (i0 == i1 && (i0 == 0 || i0 == fifth) && da != 0 && db != 0 && (da > 0) == (db > 0))
                ++count;
        }
        return count;
    }
} // namespace

TEST_CASE ("Bass line, one note per chord: the voicing's bass, under the chords, ending on the root")
{
    const auto prog = cadence();
    const auto line = writeLine (prog, cMajor, { LineRole::bass, LineRhythm::perChord });
    REQUIRE (line.size() == prog.size());

    const auto [low, high] = defaultLineRange (LineRole::bass, 12);
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        CHECK (line[i].chordIndex == static_cast<int> (i));
        CHECK (line[i].beats == 4);
        CHECK (line[i].chordTone);
        CHECK (line[i].note >= low);
        CHECK (line[i].note <= high);
        CHECK (line[i].note <= prog[i].notes.front());
        CHECK (PitchClass::fromMidi (line[i].note) == PitchClass::fromMidi (prog[i].notes.front()));
    }
    CHECK (PitchClass::fromMidi (line.back().note) == PitchClass (0));

    std::vector<int> bassNotes, sopranoNotes;
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        bassNotes.push_back (line[i].note);
        sopranoNotes.push_back (prog[i].notes.back());
    }
    CHECK (parallels (bassNotes, sopranoNotes) == 0);
}

TEST_CASE ("Bass line keeps the inversion of the voicing")
{
    std::vector<LineChord> prog {
        { Chord (PitchClass (0), chords::major), { 52, 60, 67, 72 }, 4 }, // C/E
        { Chord (PitchClass (5), chords::major), { 53, 60, 65, 69 }, 4 }, // F
        { Chord (PitchClass (7), chords::major), { 50, 59, 67, 71 }, 4 }, // G/D
        { Chord (PitchClass (0), chords::major), { 48, 64, 67, 72 }, 4 },
    };
    const auto line = writeLine (prog, cMajor, { LineRole::bass, LineRhythm::perChord });
    REQUIRE (line.size() == 4);
    CHECK (PitchClass::fromMidi (line[0].note) == PitchClass (4));
    CHECK (PitchClass::fromMidi (line[2].note) == PitchClass (2));
}

TEST_CASE ("Counter-melody: chord tones above the voicing, no parallel fifths or octaves with the outer voices")
{
    const auto prog = cadence();
    const auto line = writeLine (prog, cMajor, { LineRole::counterMelody, LineRhythm::perChord });
    REQUIRE (line.size() == prog.size());

    std::vector<int> melody, bassNotes, top;
    for (std::size_t i = 0; i < line.size(); ++i)
    {
        CHECK (isChordTone (prog[i].chord, line[i].note));
        CHECK (line[i].note >= prog[i].notes.back());
        melody.push_back (line[i].note);
        bassNotes.push_back (prog[i].notes.front());
        top.push_back (prog[i].notes.back());
    }
    CHECK (parallels (melody, bassNotes) == 0);
    CHECK (parallels (melody, top) == 0);

    // Ends on the root or the third of the tonic.
    const auto lastPc = PitchClass::fromMidi (line.back().note);
    CHECK ((lastPc == PitchClass (0) || lastPc == PitchClass (4)));

    // Leading tone over V7 rises to the tonic; the seventh falls.
    const auto onV = PitchClass::fromMidi (line[3].note);
    if (onV == PitchClass (11))
        CHECK (line[4].note == line[3].note + 1);
    if (onV == PitchClass (5))
        CHECK (line[4].note == line[3].note - 1);
}

TEST_CASE ("Walking bass: four quarters per bar, chord tones on the beat, non-chord tones resolve by step")
{
    const auto prog = cadence();
    const auto line = writeLine (prog, cMajor, { LineRole::bass, LineRhythm::quarters });
    REQUIRE (line.size() == 4 * prog.size());

    for (std::size_t i = 0; i < line.size(); ++i)
    {
        const auto& note = line[i];
        CHECK (note.beats == 1);
        CHECK (note.beat == static_cast<int> (i % 4));
        CHECK (note.chordTone == isChordTone (prog[static_cast<std::size_t> (note.chordIndex)].chord, note.note));
        if (note.beat == 0)
            CHECK (note.chordTone);
        if (i > 0)
            CHECK (std::abs (note.note - line[i - 1].note) <= 12);
        if (! note.chordTone)
        {
            REQUIRE (i + 1 < line.size());
            const int step = std::abs (line[i + 1].note - note.note);
            CHECK (step >= 1);
            CHECK (step <= 2);
        }
    }
    CHECK (line.back().chordTone);
}

TEST_CASE ("Half notes: a 3-beat chord gets a half and a quarter")
{
    auto prog = cadence();
    prog[1].beats = 3;
    const auto line = writeLine (prog, cMajor, { LineRole::counterMelody, LineRhythm::halves });
    int beatsOfSecond = 0, notesOfSecond = 0;
    for (const auto& n : line)
        if (n.chordIndex == 1)
        {
            beatsOfSecond += n.beats;
            ++notesOfSecond;
        }
    CHECK (notesOfSecond == 2);
    CHECK (beatsOfSecond == 3);
}

TEST_CASE ("Counter-melody written against a generated bass line has no parallels with it")
{
    const auto prog = cadence();
    const auto bassLine = writeLine (prog, cMajor, { LineRole::bass, LineRhythm::halves });
    const auto melody = writeLine (prog, cMajor, { LineRole::counterMelody, LineRhythm::halves }, bassLine);
    REQUIRE (bassLine.size() == melody.size());

    const auto sb = starts (bassLine, prog), sm = starts (melody, prog);
    CHECK (sb == sm);

    std::vector<int> b, m;
    for (std::size_t i = 0; i < melody.size(); ++i)
    {
        b.push_back (bassLine[i].note);
        m.push_back (melody[i].note);
    }
    CHECK (parallels (m, b) == 0);
}

TEST_CASE ("Melodic rules: no tritone, seventh or compound leaps in the best line")
{
    for (const auto role : { LineRole::bass, LineRole::counterMelody })
        for (const auto rhythm : { LineRhythm::perChord, LineRhythm::halves, LineRhythm::quarters })
        {
            const auto line = writeLine (cadence(), cMajor, { role, rhythm });
            REQUIRE_FALSE (line.empty());
            for (std::size_t i = 1; i < line.size(); ++i)
            {
                const int leap = std::abs (line[i].note - line[i - 1].note);
                CHECK (leap != 6);
                CHECK (leap != 10);
                CHECK (leap != 11);
                CHECK (leap <= 12);
            }
        }
}

TEST_CASE ("Variants are deterministic and differ from the best line")
{
    const auto prog = cadence();
    const LineSettings best { LineRole::counterMelody, LineRhythm::halves };
    const auto reference = writeLine (prog, cMajor, best);

    bool someDiffer = false;
    for (int v = 1; v <= 6; ++v)
    {
        LineSettings s = best;
        s.variant = v;
        const auto a = writeLine (prog, cMajor, s);
        const auto b = writeLine (prog, cMajor, s);
        CHECK (a == b);
        CHECK (a.size() == reference.size());
        someDiffer |= a != reference;
    }
    CHECK (someDiffer);
}

TEST_CASE ("Lines in 19-TET use the steps of 19-TET")
{
    constexpr int n = 19;
    auto noteOf = [] (int octave, int semitones) { return octave * n + edo::fromSemitones (semitones, n); };
    const PitchClass c (0, n), f = PitchClass (edo::fromSemitones (5, n), n), g = PitchClass (edo::fromSemitones (7, n), n);
    const std::vector<LineChord> prog {
        { Chord (c, chords::major), { noteOf (4, 0), noteOf (5, 4), noteOf (5, 7), noteOf (6, 0) }, 4 },
        { Chord (f, chords::major), { noteOf (4, 5), noteOf (5, 5), noteOf (5, 9), noteOf (6, 0) }, 4 },
        { Chord (g, chords::dominant7), { noteOf (3, 7), noteOf (5, 5), noteOf (5, 11), noteOf (6, 2) }, 4 },
        { Chord (c, chords::major), { noteOf (4, 0), noteOf (5, 4), noteOf (5, 7), noteOf (6, 0) }, 4 },
    };
    const Scale key (c, scales::major);

    for (const auto role : { LineRole::bass, LineRole::counterMelody })
    {
        const auto line = writeLine (prog, key, { role, LineRhythm::halves });
        REQUIRE (line.size() == 8);
        const auto [low, high] = defaultLineRange (role, n);
        for (const auto& note : line)
        {
            CHECK (note.note >= low);
            CHECK (note.note <= high);
            if (note.beat == 0)
                CHECK (isChordTone (prog[static_cast<std::size_t> (note.chordIndex)].chord, note.note));
        }
        if (role == LineRole::bass)
            CHECK (PitchClass::fromNote (line.back().note, n) == c);
    }
}

TEST_CASE ("Empty progression gives an empty line")
{
    CHECK (writeLine ({}, cMajor, {}).empty());
}
