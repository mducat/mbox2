#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/MelodyGenerator.h"

#include <cstdlib>
#include <numeric>

using namespace mbox::theory;

namespace
{
    const Scale cMajor (PitchClass (0), scales::major);

    // I - vi - ii - V7 | I - IV - V7 - I, one bar each (8 bars, two phrases).
    std::vector<MelodyChord> eightBars (int divisions = 12, int ticks = 48)
    {
        const auto pc = [divisions] (int semitones) { return PitchClass (edo::fromSemitones (semitones, divisions), divisions); };
        const auto chord = [&] (int root, const ChordQuality& q) { return MelodyChord { Chord (pc (root), q), ticks }; };
        return { chord (0, chords::major), chord (9, chords::minor), chord (2, chords::minor), chord (7, chords::dominant7),
                 chord (0, chords::major), chord (5, chords::major), chord (7, chords::dominant7), chord (0, chords::major) };
    }

    std::vector<int> chordStarts (const std::vector<MelodyChord>& chords)
    {
        std::vector<int> s { 0 };
        for (const auto& c : chords)
            s.push_back (s.back() + c.ticks);
        return s;
    }

    int absoluteStart (const GeneratedMelodyNote& n, const std::vector<int>& starts) { return starts[static_cast<std::size_t> (n.chordIndex)] + n.start; }

    double meanPitch (const std::vector<GeneratedMelodyNote>& m, std::size_t from, std::size_t to)
    {
        double sum = 0.0;
        for (std::size_t i = from; i < to; ++i)
            sum += m[i].note;
        return sum / static_cast<double> (std::max<std::size_t> (1, to - from));
    }

    void checkWellFormed (const std::vector<GeneratedMelodyNote>& m, const std::vector<MelodyChord>& chords, int low, int high)
    {
        const auto starts = chordStarts (chords);
        REQUIRE_FALSE (m.empty());
        int previousEnd = 0;
        std::vector<bool> chordHasDownbeat (chords.size(), false);
        for (const auto& n : m)
        {
            REQUIRE (n.chordIndex >= 0);
            REQUIRE (n.chordIndex < static_cast<int> (chords.size()));
            REQUIRE (n.length > 0);
            REQUIRE (n.start >= 0);
            REQUIRE (n.end() <= chords[static_cast<std::size_t> (n.chordIndex)].ticks); // never over a chord change
            REQUIRE (absoluteStart (n, starts) >= previousEnd);                         // sorted, no overlap
            previousEnd = absoluteStart (n, starts) + n.length;
            REQUIRE (n.note >= low);
            REQUIRE (n.note <= high);
            if (n.start == 0)
                chordHasDownbeat[static_cast<std::size_t> (n.chordIndex)] = true;
        }
        for (bool b : chordHasDownbeat)
            CHECK (b); // every chord change starts a note
        CHECK (previousEnd == starts.back()); // the last note holds to the end
    }
} // namespace

TEST_CASE ("generateMelody writes a well formed melody over the grid", "[melody]")
{
    const auto chords = eightBars();
    const auto [low, high] = defaultMelodyRange (12);
    CHECK (low == 60);
    CHECK (high == 81);

    for (int variant = 0; variant < 6; ++variant)
    {
        MelodySettings s;
        s.variant = variant;
        const auto m = generateMelody (chords, cMajor, TimeSignature {}, s);
        checkWellFormed (m, chords, low, high);

        // Ends on the tonic.
        CHECK (PitchClass::fromNote (m.back().note, 12) == PitchClass (0));

        // Chord tones on the chord changes (an appoggiatura now and then at most).
        int strong = 0, strongTones = 0;
        for (const auto& n : m)
            if (n.start == 0)
            {
                ++strong;
                strongTones += n.chordTone ? 1 : 0;
            }
        CHECK (strongTones * 10 >= strong * 8);

        // Singable intervals: nothing beyond the octave, no sevenths, no tritones.
        for (std::size_t i = 1; i < m.size(); ++i)
        {
            const int leap = std::abs (m[i].note - m[i - 1].note);
            CHECK (leap <= 12);
            CHECK (leap != 6);
            CHECK (leap != 10);
            CHECK (leap != 11);
        }

        // Every note is in the key or in its chord.
        for (const auto& n : m)
        {
            const auto pc = PitchClass::fromNote (n.note, 12);
            CHECK ((cMajor.contains (pc) || chords[static_cast<std::size_t> (n.chordIndex)].chord.pitchClasses().contains (pc)));
        }
    }
}

TEST_CASE ("generateMelody: non-chord tones off the chord change move by step", "[melody]")
{
    const auto chords = eightBars();
    MelodySettings s;
    s.density = 0.8;
    const auto m = generateMelody (chords, cMajor, TimeSignature {}, s);
    int nct = 0, stepwise = 0;
    for (std::size_t i = 1; i + 1 < m.size(); ++i)
        if (! m[i].chordTone && m[i].start != 0)
        {
            ++nct;
            const int in = std::abs (m[i].note - m[i - 1].note), out = std::abs (m[i + 1].note - m[i].note);
            stepwise += (in >= 1 && in <= 2 && out >= 1 && out <= 2) ? 1 : 0;
        }
    CHECK (stepwise * 10 >= nct * 9);
}

TEST_CASE ("generateMelody: density sets the number of notes", "[melody]")
{
    const auto chords = eightBars();
    MelodySettings sparse, dense;
    sparse.density = 0.0;
    dense.density = 1.0;
    const auto a = generateMelody (chords, cMajor, TimeSignature {}, sparse);
    const auto b = generateMelody (chords, cMajor, TimeSignature {}, dense);
    CHECK (a.size() <= 16);
    CHECK (b.size() >= 3 * a.size());
}

TEST_CASE ("generateMelody: the contour shapes the register", "[melody]")
{
    const auto chords = eightBars();
    MelodySettings up, down;
    up.contour = MelodyContour::rising;
    down.contour = MelodyContour::falling;
    const auto a = generateMelody (chords, cMajor, TimeSignature {}, up);
    const auto b = generateMelody (chords, cMajor, TimeSignature {}, down);
    CHECK (meanPitch (a, a.size() / 2, a.size()) > meanPitch (a, 0, a.size() / 2) + 2.0);
    CHECK (meanPitch (b, 0, b.size() / 2) > meanPitch (b, b.size() / 2, b.size()) + 2.0);

    // Arc: the climax in the middle part.
    MelodySettings arc;
    const auto c = generateMelody (chords, cMajor, TimeSignature {}, arc);
    const auto stats = melodyStats (c, 12);
    CHECK (stats.climax > static_cast<int> (c.size()) / 5);
    CHECK (stats.climax < static_cast<int> (c.size()) * 9 / 10);
}

TEST_CASE ("generateMelody follows the tension curve", "[melody]")
{
    const auto chords = eightBars();
    MelodySettings s;
    s.contour = MelodyContour::free;
    s.tension.values.assign (32, 0.1);
    for (int beat = 12; beat < 24; ++beat)
        s.tension.values[static_cast<std::size_t> (beat)] = 0.95; // bars 4-6 tense
    const auto m = generateMelody (chords, cMajor, TimeSignature {}, s);
    const auto starts = chordStarts (chords);

    double calm = 0, tense = 0;
    int calmCount = 0, tenseCount = 0;
    for (const auto& n : m)
    {
        const int at = absoluteStart (n, starts);
        if (at >= 12 * 12 && at < 24 * 12)
            tense += n.note, ++tenseCount;
        else if (at < 8 * 12)
            calm += n.note, ++calmCount;
    }
    REQUIRE (calmCount > 0);
    REQUIRE (tenseCount > 0);
    CHECK (tense / tenseCount > calm / calmCount + 3.0); // higher where it is tense
    CHECK (tenseCount * 8 > calmCount * 12); // denser: more notes per beat
}

TEST_CASE ("generateMelody: variants differ, the same variant repeats", "[melody]")
{
    const auto chords = eightBars();
    MelodySettings s;
    const auto a = generateMelody (chords, cMajor, TimeSignature {}, s);
    CHECK (a == generateMelody (chords, cMajor, TimeSignature {}, s));
    s.variant = 3;
    const auto b = generateMelody (chords, cMajor, TimeSignature {}, s);
    CHECK (a != b);
}

TEST_CASE ("generateMelody repeats the motif rhythm in the phrase", "[melody]")
{
    const auto chords = eightBars();
    MelodySettings s;
    s.density = 0.6;
    const auto m = generateMelody (chords, cMajor, TimeSignature {}, s);
    const auto rhythmOf = [&] (int chord)
    {
        std::vector<std::pair<int, int>> r;
        for (const auto& n : m)
            if (n.chordIndex == chord)
                r.emplace_back (n.start, n.length);
        return r;
    };
    CHECK (rhythmOf (2) == rhythmOf (0)); // bar 3 echoes bar 1
    // The cadence bars hold a long note on the downbeat.
    CHECK (rhythmOf (3).front().second >= 24);
    CHECK (rhythmOf (7).front().second >= 24);
}

TEST_CASE ("generateMelody works in 3/4, 6/8 and 7/8", "[melody]")
{
    for (const auto* text : { "3/4", "6/8", "7/8" })
    {
        const auto meter = TimeSignature::fromText (text);
        const auto chords = eightBars (12, meter.barTicks());
        MelodySettings s;
        s.density = 0.7;
        const auto m = generateMelody (chords, cMajor, meter, s);
        checkWellFormed (m, chords, 60, 81);
    }
}

TEST_CASE ("generateMelody works in 19-TET and 31-TET", "[melody][microtonal]")
{
    for (int n : { 19, 31 })
    {
        const Scale key (PitchClass (0, n), scales::major);
        const auto chords = eightBars (n);
        const auto [low, high] = defaultMelodyRange (n);
        MelodySettings s;
        s.density = 0.7;
        const auto m = generateMelody (chords, key, TimeSignature {}, s);
        checkWellFormed (m, chords, low, high);
        CHECK (PitchClass::fromNote (m.back().note, n) == PitchClass (0, n));
        for (const auto& note : m)
        {
            const auto pc = PitchClass::fromNote (note.note, n);
            CHECK ((key.contains (pc) || chords[static_cast<std::size_t> (note.chordIndex)].chord.pitchClasses().contains (pc)));
        }
    }
}

TEST_CASE ("generateMelody starts mid-piece on the bar lines of the composition", "[melody]")
{
    // Two chords starting on beat 3 of a 4/4 bar: the first note of the bar lands on the bar line.
    std::vector<MelodyChord> chords { { Chord (PitchClass (7), chords::dominant7), 24 }, { Chord (PitchClass (0), chords::major), 48 } };
    MelodySettings s;
    s.startTick = 24;
    s.density = 0.5;
    const auto m = generateMelody (chords, cMajor, TimeSignature {}, s);
    checkWellFormed (m, chords, 60, 81);
}

TEST_CASE ("generateMelody stays above the voicings without parallels with their voices", "[melody]")
{
    // Close voicings up to E5 / F5: a melody in C4-A5 has to sit on top of them.
    std::vector<MelodyChord> chords {
        { Chord (PitchClass (0), chords::major), 48, { 48, 64, 67, 72 } },
        { Chord (PitchClass (9), chords::minor), 48, { 45, 64, 69, 72 } },
        { Chord (PitchClass (2), chords::minor7), 48, { 50, 65, 69, 72 } },
        { Chord (PitchClass (7), chords::dominant7), 48, { 43, 65, 71, 74 } },
        { Chord (PitchClass (4), chords::minor), 48, { 40, 67, 71, 76 } },
        { Chord (PitchClass (5), chords::major), 48, { 41, 69, 72, 77 } },
        { Chord (PitchClass (7), chords::dominant7), 48, { 43, 71, 74, 77 } },
        { Chord (PitchClass (0), chords::major), 48, { 48, 67, 72, 76 } },
    };
    for (int variant = 0; variant < 4; ++variant)
    {
        MelodySettings s;
        s.variant = variant;
        s.density = 0.6;
        s.low = 60;
        s.high = 84;
        const auto m = generateMelody (chords, cMajor, TimeSignature {}, s);
        int below = 0;
        for (const auto& n : m)
            below += n.note < chords[static_cast<std::size_t> (n.chordIndex)].notes.back() ? 1 : 0;
        CHECK (below * 10 <= static_cast<int> (m.size()));

        // Chord changes: no parallel fifths / octaves with any voice.
        for (std::size_t i = 1; i < m.size(); ++i)
        {
            if (m[i].chordIndex == m[i - 1].chordIndex || m[i].note == m[i - 1].note)
                continue;
            const auto& v0 = chords[static_cast<std::size_t> (m[i - 1].chordIndex)].notes;
            const auto& v1 = chords[static_cast<std::size_t> (m[i].chordIndex)].notes;
            for (std::size_t v = 0; v < v0.size(); ++v)
            {
                if (v0[v] == v1[v])
                    continue;
                const int i0 = ((m[i - 1].note - v0[v]) % 12 + 12) % 12, i1 = ((m[i].note - v1[v]) % 12 + 12) % 12;
                const bool similar = (m[i].note > m[i - 1].note) == (v1[v] > v0[v]);
                CHECK_FALSE ((i0 == i1 && (i0 == 0 || i0 == 7) && similar));
            }
        }
    }
}
