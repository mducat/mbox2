#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/ChordSymbol.h"
#include "mbox/theory/NoteNaming.h"
#include "mbox/theory/UpperStructures.h"

#include <algorithm>
#include <functional>
#include <set>

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };

    /** Context of the chord `index` of a progression. */
    ChordScaleContext contextOf (std::vector<Chord> chords, std::size_t index, Key home = cMajor)
    {
        ChordScaleRequest r;
        r.chords = std::move (chords);
        r.home = home;
        return progressionChordScales (r)[index].context;
    }

    ChordScaleContext g7ToC()
    {
        return contextOf ({ Chord (PitchClass (7), chords::dominant7), Chord (PitchClass (0), chords::major7) }, 0);
    }

    const StackedChord* find (const std::vector<StackedChord>& list, const std::string& upper)
    {
        const auto it = std::find_if (list.begin(), list.end(), [&] (const StackedChord& s) { return s.upperName == upper; });
        return it != list.end() ? &*it : nullptr;
    }
} // namespace

TEST_CASE ("The classic upper structures of G7", "[upperstructures]")
{
    const auto list = upperStructures (Chord (PitchClass (7), chords::dominant7), g7ToC());

    struct Expected { const char* upper; const char* labels; const char* symbol; };
    const Expected table[] {
        { "A",   "9, #11, 13",  "G13(#11)" },
        { "Bb",  "#9, 5, b7",   "G7(#9)" },
        { "Db",  "#11, b7, b9", "G7(b9,#11)" },
        { "Eb",  "b13, 1, #9",  "G7(#9,b13)" },
        { "E",   "13, b9, 3",   "G13(b9)" },
        { "Gm",  "1, #9, 5",    "G7(#9)" },
        { "G#m", "b9, 3, b13",  "G7(b9,b13)" },
        { "Bbm", "#9, #11, b7", "G7(#9,#11)" },
        { "C#m", "#11, 13, b9", "G13(b9,#11)" },
        { "Dm",  "5, b7, 9",    "G9" },
        { "Em",  "13, 1, 3",    "G13" },
    };
    for (const auto& e : table)
    {
        INFO (e.upper);
        const auto* s = find (list, e.upper);
        REQUIRE (s != nullptr);
        CHECK (s->toneLabels() == e.labels);
        CHECK (s->symbol == e.symbol);
        CHECK_FALSE (s->scaleName.empty());
    }

    // The perfect 11th and the major 7th have no place on a dominant.
    for (const char* upper : { "G", "Ab", "B", "C", "D", "F", "F#", "Gb", "Am", "Cm", "Bm", "Fm" })
        CHECK (find (list, upper) == nullptr);
}

TEST_CASE ("Every symbol reads back as the notes that are played", "[upperstructures]")
{
    for (const auto* quality : { &chords::dominant7, &chords::major7, &chords::minor7, &chords::halfDiminished7, &chords::augmented7,
                                 &chords::minorMajor7, &chords::major6, &chords::minor6, &chords::diminished7, &chords::sus4 })
        for (int root = 0; root < 12; ++root)
        {
            const Chord chord (PitchClass (root), *quality);
            for (const auto& s : upperStructures (chord, contextOf ({ chord }, 0)))
            {
                INFO (s.symbol << " with " << s.upperName);
                const auto parsed = parseChordSymbol (s.symbol);
                REQUIRE (parsed.has_value());
                CHECK (parsed->root == s.lower.root());
                std::set<int> read;
                for (const int i : parsed->intervals)
                    read.insert (i % 12);
                for (const auto& t : s.tones)
                    CHECK (read.count (t.semitones) == 1);
            }
        }
}

TEST_CASE ("Voicings: shell below, triad in close position above", "[upperstructures]")
{
    for (int root = 0; root < 12; ++root)
        for (const auto* quality : { &chords::dominant7, &chords::major7, &chords::minor7, &chords::halfDiminished7 })
        {
            const Chord chord (PitchClass (root), *quality);
            for (const auto& s : upperStructures (chord, contextOf ({ chord }, 0)))
            {
                REQUIRE (s.voicings.size() == 3);
                for (const auto& v : s.voicings)
                {
                    INFO (s.symbol << " with " << s.upperName);
                    CHECK (std::adjacent_find (v.begin(), v.end(), std::greater_equal<int>()) == v.end());
                    CHECK (PitchClass (v.front()) == chord.root());
                    CHECK (v.front() >= 43);
                    CHECK (v.back() <= 88);
                    const std::vector<int> top (v.end() - 3, v.end());
                    CHECK (PitchClassSet::fromMidiNotes (top) == s.upper.pitchClasses());
                    CHECK (top.back() - top.front() < 12);
                    const auto read = upperTriadOf (s.lower, v);
                    REQUIRE (read.has_value());
                    CHECK (read->pitchClasses() == s.upper.pitchClasses());
                }
            }
        }
}

TEST_CASE ("The perfect fifth gives way to the b13", "[upperstructures]")
{
    const auto list = upperStructures (Chord (PitchClass (7), chords::dominant7), g7ToC());
    const auto* eb = find (list, "Eb");
    REQUIRE (eb != nullptr);
    CHECK (eb->omitted == std::vector<int> { 7 });
    for (const auto& v : eb->voicings)
        CHECK (std::none_of (v.begin(), v.end(), [] (int note) { return note % 12 == 2; }));
    CHECK (find (list, "Dm")->omitted.empty()); // the triad brings it back
}

TEST_CASE ("The context ranks the structures", "[upperstructures]")
{
    // G7 -> C minor: Eb (b13, 1, #9) stays closer to the target key than A (9, #11, 13).
    const Key cMinor { PitchClass (0), Mode::Minor };
    const auto toMinor = upperStructures (Chord (PitchClass (7), chords::dominant7),
                                          contextOf ({ Chord (PitchClass (7), chords::dominant7), Chord (PitchClass (0), chords::minor) }, 0, cMinor));
    CHECK (find (toMinor, "Eb")->score > find (toMinor, "A")->score);

    for (const auto& list : { toMinor, upperStructures (Chord (PitchClass (7), chords::dominant7), g7ToC()) })
        CHECK (std::is_sorted (list.begin(), list.end(), [] (const auto& a, const auto& b) { return a.score > b.score; }));

    // A in the melody rubs against Ab (b9), not against the A triad.
    auto withMelody = g7ToC();
    withMelody.melody = { PitchClass (9) };
    const auto list = upperStructures (Chord (PitchClass (7), chords::dominant7), withMelody);
    CHECK (find (list, "E")->melodyClash);
    CHECK_FALSE (find (list, "A")->melodyClash);
    CHECK_FALSE (list.front().melodyClash);
}

TEST_CASE ("Triads take the seventh their function implies", "[upperstructures]")
{
    const std::vector<Chord> chords { Chord (PitchClass (7), chords::major), Chord (PitchClass (0), chords::major) };
    CHECK (&upperStructures (chords[0], contextOf (chords, 0)).front().lower.quality() == &chords::dominant7);
    const auto onC = upperStructures (chords[1], contextOf (chords, 1));
    CHECK (&onC.front().lower.quality() == &chords::major7);
    REQUIRE (find (onC, "D") != nullptr);
    CHECK (find (onC, "D")->symbol == "Cmaj13(#11)");
    REQUIRE (find (onC, "G") != nullptr);
    CHECK (find (onC, "G")->symbol == "Cmaj9");
    CHECK (upperStructures (Chord (PitchClass (0), chords::power5), contextOf (chords, 1)).empty());
}

TEST_CASE ("F over Gsus4 is G9sus4", "[upperstructures]")
{
    const Chord gsus (PitchClass (7), chords::sus4);
    const auto list = upperStructures (gsus, contextOf ({ gsus }, 0));
    REQUIRE (find (list, "F") != nullptr);
    CHECK (find (list, "F")->symbol == "G9sus4");
}

TEST_CASE ("Polychords stack a triad on the complete chord", "[upperstructures]")
{
    const Chord c (PitchClass (0), chords::major);
    const auto list = polychords (c, contextOf ({ c }, 0));
    CHECK (list.size() == 23); // every major and minor triad but C itself
    CHECK (std::is_sorted (list.begin(), list.end(), [] (const auto& a, const auto& b) { return a.score > b.score; }));

    const auto petrushka = std::find_if (list.begin(), list.end(), [] (const StackedChord& s)
                                         { return s.upper == Chord (PitchClass (6), chords::major); });
    REQUIRE (petrushka != list.end());
    CHECK ((petrushka->symbol == "F#|C" || petrushka->symbol == "Gb|C"));
    CHECK (petrushka->reason.find ("trouchka") != std::string::npos);
    CHECK (petrushka->tension > find (list, "Am")->tension);

    // The chord below is complete, the bass is kept.
    const auto inverted = polychords (Chord (PitchClass (7), chords::dominant7), g7ToC(), 47); // B2
    CHECK (find (inverted, "E")->symbol == "E|G7/B");
    for (const auto& s : inverted)
        for (const auto& v : s.voicings)
        {
            CHECK (v.front() == 47);
            CHECK (v.size() == 7);
            CHECK (PitchClassSet::fromMidiNotes ({ v.begin(), v.begin() + 4 }) == s.lower.pitchClasses());
        }
}

TEST_CASE ("Upper structures in N-TET share the chord's own steps", "[upperstructures][microtonal]")
{
    for (const int n : { 19, 22, 24, 31, 53 })
    {
        const Chord g7 (PitchClass (7).convertedTo (n), chords::dominant7);
        const Chord c (PitchClass (0, n), chords::major7);
        const auto context = contextOf ({ g7, c }, 0);
        const auto list = upperStructures (g7, context);
        INFO (n);
        CHECK (list.size() >= 6);
        const auto own = g7.pitchClasses();
        for (const auto& s : list)
        {
            CHECK (s.upper.divisions() == n);
            for (const auto& t : s.tones)
                CHECK (t.chordTone == own.contains (t.pitch));
            for (const auto& v : s.voicings)
                CHECK (std::adjacent_find (v.begin(), v.end(), std::greater_equal<int>()) == v.end());
        }
        const auto* e = find (list, "E");
        REQUIRE (e != nullptr);
        CHECK (e->tones[2].chordTone); // its fifth is the chord's B
        CHECK_FALSE (polychords (g7, context).empty());
    }
}

TEST_CASE ("Reading the triad on top of a voicing", "[upperstructures]")
{
    const Chord g7 (PitchClass (7), chords::dominant7);
    const auto e = upperTriadOf (g7, { 43, 53, 59, 64, 68, 71 });
    REQUIRE (e.has_value());
    CHECK (*e == Chord (PitchClass (4), chords::major));
    CHECK_FALSE (upperTriadOf (g7, { 43, 59, 65, 67, 71, 74 }).has_value()); // plain G7
    CHECK_FALSE (upperTriadOf (g7, { 43, 59, 65, 74 }).has_value());
}

TEST_CASE ("A stacked triad is spelled as a triad", "[upperstructures]")
{
    const auto g = SpelledPitchClass { Letter::G, 0 };
    const auto e = spellUpperTriad (Chord (PitchClass (4), chords::major), g);
    REQUIRE (e.size() == 3);
    CHECK (e[1].name() == "G#");
    CHECK (spellUpperTriad (Chord (PitchClass (8), chords::minor), g).front().name() == "G#");
    CHECK (spellUpperTriad (Chord (PitchClass (8), chords::major), g).front().name() == "Ab");
}

TEST_CASE ("Polychord symbols change naming on both sides of the bar", "[upperstructures][naming]")
{
    CHECK (convertNoteNames ("F#|C", NoteNaming::English, NoteNaming::Solfege) == "Fa#|Do");
    CHECK (convertNoteNames ("Mib|Sol7", NoteNaming::Solfege, NoteNaming::English) == "Eb|G7");
}
