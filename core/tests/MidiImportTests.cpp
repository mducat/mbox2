#include <catch2/catch_test_macros.hpp>

#include <mbox/analysis/MidiImport.h>
#include <mbox/theory/Chord.h>
#include <mbox/theory/Tuning.h>

using namespace mbox;
using namespace mbox::analysis;

namespace
{
    void block (std::vector<ScoreNote>& out, double start, double length, std::initializer_list<int> notes, int part = 0)
    {
        for (const int n : notes)
            out.push_back ({ start, start + length, n, part });
    }

    std::string symbols (const ScoreImport& r)
    {
        std::string s;
        for (const auto& c : r.chords)
            s += (s.empty() ? "" : " ") + c.chord.symbol() + ":" + std::to_string (c.beats);
        return s;
    }
} // namespace

TEST_CASE ("MIDI import: a piano chorale gives its chords, key, melody and bass", "[midiimport]")
{
    // C - F - G7 - C, one bar each, melody E F F E on top.
    std::vector<ScoreNote> notes;
    block (notes, 0, 4, { 48, 55, 64, 72 });
    block (notes, 4, 4, { 53, 57, 65, 72 });
    block (notes, 8, 4, { 43, 59, 65, 74 });
    block (notes, 12, 4, { 48, 55, 64, 72 });

    const auto r = analyseScore (notes);
    CHECK (symbols (r) == "C:4 F:4 G7:4 C:4");
    CHECK (r.keyTonic == theory::PitchClass (0));
    CHECK (r.keyMode == theory::Mode::Major);
    CHECK (r.totalBeats == 16);

    REQUIRE (r.melody.size() == 4);
    CHECK (r.melody[0].note == 72);
    CHECK (r.melody[2].note == 74);
    REQUIRE (r.bass.size() == 4);
    CHECK (r.bass[2].note == 43);

    // Voicing as played, without the melody.
    CHECK (r.chords[0].notes == std::vector<int> { 48, 55, 64 });
    CHECK (r.chords[2].bass == theory::PitchClass (7));
}

TEST_CASE ("MIDI import: separate parts, passing notes in the melody", "[midiimport]")
{
    // Am - Dm - E7 - Am in A minor; part 0 melody in eighths, part 1 chords, part 2 bass.
    std::vector<ScoreNote> notes;
    const std::vector<std::vector<int>> chords { { 60, 64, 69 }, { 62, 65, 69 }, { 59, 62, 64, 68 }, { 60, 64, 69 } };
    const std::vector<int> basses { 45, 50, 40, 45 };
    const std::vector<std::vector<int>> tunes { { 76, 74, 72, 71, 72, 74, 76, 77 }, { 77, 76, 74, 72, 74, 76, 77, 74 },
                                                { 71, 72, 74, 76, 74, 72, 71, 68 }, { 69, 71, 72, 71, 69, 69, 69, 69 } };
    for (int bar = 0; bar < 4; ++bar)
    {
        for (int i = 0; i < 8; ++i)
            notes.push_back ({ bar * 4 + i * 0.5, bar * 4 + i * 0.5 + 0.5, tunes[static_cast<std::size_t> (bar)][static_cast<std::size_t> (i)], 0 });
        for (const int n : chords[static_cast<std::size_t> (bar)])
            notes.push_back ({ bar * 4.0, bar * 4.0 + 4.0, n, 1 });
        notes.push_back ({ bar * 4.0, bar * 4.0 + 2.0, basses[static_cast<std::size_t> (bar)], 2 });
        notes.push_back ({ bar * 4.0 + 2.0, bar * 4.0 + 4.0, basses[static_cast<std::size_t> (bar)] + 12, 2 });
    }

    const auto r = analyseScore (notes);
    CHECK (symbols (r) == "Am:4 Dm:4 E7:4 Am:4");
    CHECK (r.keyTonic == theory::PitchClass (9));
    CHECK (r.keyMode == theory::Mode::Minor);
    CHECK (r.melodyPart == 0);
    CHECK (r.bassPart == 2);
    CHECK (r.melody.size() == 32);
    CHECK (r.bass.size() == 8);
}

TEST_CASE ("MIDI import: two chords per bar, leading empty bar dropped", "[midiimport]")
{
    std::vector<ScoreNote> notes;
    // Bar 0 is empty; then C G | Am F, half notes.
    block (notes, 4, 2, { 48, 60, 64, 67 });
    block (notes, 6, 2, { 43, 59, 62, 67 });
    block (notes, 8, 2, { 45, 60, 64, 69 });
    block (notes, 10, 2, { 41, 60, 65, 69 });

    const auto r = analyseScore (notes);
    CHECK (r.origin == 4.0);
    CHECK (r.totalBeats == 8);
    CHECK (symbols (r) == "C:2 G:2 Am:2 F:2");

    ScoreImportOptions perBar;
    perBar.rhythm = ChordRhythm::bar;
    const auto bars = analyseScore (notes, 12, perBar);
    REQUIRE (bars.chords.size() == 2);
    CHECK (bars.chords[0].beats == 4);
}

TEST_CASE ("MIDI import: identical bars become one chord of two bars, silences extend the chord", "[midiimport]")
{
    std::vector<ScoreNote> notes;
    block (notes, 0, 4, { 48, 52, 55 });
    block (notes, 4, 4, { 48, 52, 55 });
    block (notes, 8, 2, { 41, 53, 57 }); // F, then two silent beats
    block (notes, 12, 4, { 43, 50, 55, 59 });

    const auto r = analyseScore (notes);
    CHECK (symbols (r) == "C:8 F:4 G:4");
    CHECK (r.chords.back().endBeat() == r.totalBeats);
}

TEST_CASE ("MIDI import: an arpeggio is voiced from its notes", "[midiimport]")
{
    // Alberti bass C G E G under a melody.
    std::vector<ScoreNote> notes;
    for (int bar = 0; bar < 2; ++bar)
    {
        const int pattern[] { 48, 55, 52, 55, 48, 55, 52, 55 };
        for (int i = 0; i < 8; ++i)
            notes.push_back ({ bar * 4 + i * 0.5, bar * 4 + i * 0.5 + 0.5, pattern[i], 1 });
        notes.push_back ({ bar * 4.0, bar * 4.0 + 4.0, 72, 0 });
    }
    const auto r = analyseScore (notes);
    REQUIRE (r.chords.size() == 1);
    CHECK (r.chords[0].chord.symbol() == "C");
    CHECK (r.chords[0].notes == std::vector<int> { 48, 52, 55 });
}

TEST_CASE ("MIDI import: notes converted to 19-TET give 19-TET chords", "[midiimport]")
{
    const theory::Tuning twelve, nineteen = theory::Tuning::equal (19);
    auto conv = [&] (int midi) { return nineteen.convertNote (midi, twelve); };

    std::vector<ScoreNote> notes;
    for (const int n : { 48, 55, 64, 72 })
        notes.push_back ({ 0, 4, conv (n), 0 });
    for (const int n : { 43, 55, 62, 71 })
        notes.push_back ({ 4, 8, conv (n), 0 });

    const auto r = analyseScore (notes, 19);
    REQUIRE (r.chords.size() == 2);
    CHECK (r.chords[0].chord.divisions() == 19);
    CHECK (r.chords[0].chord == theory::Chord (theory::PitchClass (0, 19), theory::chords::major));
    CHECK (r.chords[1].chord == theory::Chord (theory::PitchClass (11, 19), theory::chords::major));
}

TEST_CASE ("MIDI import: top and bottom voices", "[midiimport]")
{
    std::vector<ScoreNote> notes;
    block (notes, 0, 2, { 48, 64, 67 });
    notes.push_back ({ 1, 2, 65, 0 });   // inner voice under the held top note: hidden
    block (notes, 2, 2, { 47, 62, 65 });
    const auto top = topVoice (notes);
    REQUIRE (top.size() == 2);
    CHECK (top[0].note == 67);
    CHECK (top[1].note == 65);
    const auto low = bottomVoice (notes);
    REQUIRE (low.size() == 2);
    CHECK (low[1].note == 47);
}

TEST_CASE ("MIDI import: empty input", "[midiimport]")
{
    const auto r = analyseScore ({});
    CHECK (r.chords.empty());
    CHECK (r.totalBeats == 0);
}
