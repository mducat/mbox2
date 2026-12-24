#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/StyleProgression.h"
#include "mbox/theory/VoiceLeadingCheck.h"

#include <algorithm>
#include <functional>
#include <set>

using namespace mbox::theory;

namespace
{
    constexpr ProgressionColour kColours[] = { ProgressionColour::Simple, ProgressionColour::Usual, ProgressionColour::Rich };

    void forEachGrid (int variants, const std::function<void (const StyleProgressionSettings&, const StyleProgression&)>& check)
    {
        for (const auto style : kProgressionStyles)
            for (const auto* mode : progressionModes (style))
                for (const int bars : kProgressionLengths)
                    for (const auto colour : kColours)
                        for (int v = 0; v < variants; ++v)
                        {
                            const StyleProgressionSettings s { style, mode, bars, colour, v };
                            check (s, generateStyleProgression (s));
                        }
    }

    std::string describe (const StyleProgression& p)
    {
        std::string text = std::string (progressionStyleName (p.style)) + " " + std::string (p.mode->name) + ":";
        for (const auto& c : p.chords)
            text += " " + c.numeral;
        return text;
    }
}

TEST_CASE ("Style progressions: every grid is complete and every chord is readable", "[styleprogression]")
{
    const ScopedNoteNaming naming (NoteNaming::English);
    forEachGrid (12, [] (const StyleProgressionSettings& s, const StyleProgression& p)
    {
        INFO (describe (p));
        REQUIRE (p.bars == s.bars);
        REQUIRE_FALSE ((p.ideas.empty() && s.style != ProgressionStyle::Jazz));

        std::set<int> bars;
        for (std::size_t i = 0; i < p.chords.size(); ++i)
        {
            bars.insert (p.chords[i].bar);
            REQUIRE_FALSE (p.chords[i].numeral.empty());
            REQUIRE ((i == 0 || p.chords[i].bar >= p.chords[i - 1].bar));
        }
        REQUIRE (static_cast<int> (bars.size()) == s.bars);

        const auto symbols = p.symbols (PitchClass (0));
        for (std::size_t i = 0; i < symbols.size(); ++i)
        {
            INFO (symbols[i]);
            const auto read = parseChordSymbol (symbols[i], nullptr, NoteNaming::English);
            REQUIRE (read.has_value());
            REQUIRE (read->root.value() == p.chords[i].root.semitones());
            REQUIRE (read->bass.value_or (read->root).value() == p.chords[i].bass.semitones());
        }
    });
}

TEST_CASE ("Style progressions: grids end where their style wants", "[styleprogression]")
{
    forEachGrid (12, [] (const StyleProgressionSettings& s, const StyleProgression& p)
    {
        INFO (describe (p));
        const auto& last = p.chords.back();
        if (s.style == ProgressionStyle::Baroque)
        {
            // Perfect cadence, both chords in root position.
            const auto& before = p.chords[p.chords.size() - 2];
            CHECK (last.root.semitones() == 0);
            CHECK (last.bass.semitones() == 0);
            CHECK (before.root.semitones() == 7);
            CHECK (before.bass.semitones() == 7);
        }
        else if (s.bars == 16 || s.bars == 32)
            CHECK (last.root.semitones() == 0);
        else if (s.style == ProgressionStyle::Jazz && s.bars == 8)
            CHECK (last.root.semitones() == 0);
    });
}

TEST_CASE ("Style progressions: the modal style stays in its mode", "[styleprogression]")
{
    for (const auto* mode : progressionModes (ProgressionStyle::Modal))
        for (const auto colour : kColours)
            for (int v = 0; v < 30; ++v)
            {
                const auto p = generateStyleProgression ({ ProgressionStyle::Modal, mode, 16, colour, v });
                const Scale scale (PitchClass (0), *mode);
                for (const auto& symbol : p.symbols (PitchClass (0)))
                {
                    INFO (describe (p) << " / " << symbol);
                    const auto read = parseChordSymbol (symbol, nullptr, NoteNaming::English);
                    REQUIRE (read.has_value());
                    for (const int i : read->intervals)
                        CHECK (scale.contains (read->root.transposed (i)));
                }
            }
}

TEST_CASE ("Style progressions: a simple pop grid is diatonic", "[styleprogression]")
{
    for (const auto* mode : progressionModes (ProgressionStyle::Pop))
        for (int v = 0; v < 30; ++v)
            for (const auto& symbol : generateStyleProgression ({ ProgressionStyle::Pop, mode, 32, ProgressionColour::Simple, v }).symbols (PitchClass (0)))
            {
                INFO (symbol);
                const auto read = parseChordSymbol (symbol, nullptr, NoteNaming::English);
                REQUIRE (read.has_value());
                for (const int i : read->intervals)
                    CHECK (Scale (PitchClass (0), *mode).contains (read->root.transposed (i)));
            }
}

TEST_CASE ("Style progressions: applied chords, substitutes and inversions", "[styleprogression]")
{
    bool subV = false, applied = false, inverted = false, neapolitan = false;
    forEachGrid (30, [&] (const StyleProgressionSettings&, const StyleProgression& p)
    {
        const bool minor = p.mode == &scales::naturalMinor;
        for (const auto& c : p.chords)
        {
            if (c.numeral.rfind ("subV", 0) == 0 && c.numeral.find ('/') == std::string::npos)
            {
                subV = true;
                CHECK (c.root == GridChord::Degree { 1, -1 }); // Db7 for G7
            }
            if (c.numeral == "V7/ii" && ! minor)
            {
                applied = true;
                CHECK (c.root == GridChord::Degree { 5, 0 }); // A7
            }
            if (c.numeral == "V6/5" )
            {
                inverted = true;
                CHECK (c.root == GridChord::Degree { 4, 0 });
                CHECK (c.bass == GridChord::Degree { 6, 0 });
            }
            if (c.numeral == "N6")
            {
                neapolitan = true;
                CHECK (c.root == GridChord::Degree { 1, -1 });
                CHECK (c.bass == GridChord::Degree { 3, 0 });
            }
        }
    });
    CHECK (subV);
    CHECK (applied);
    CHECK (inverted);
    CHECK (neapolitan);
}

TEST_CASE ("Style progressions: deterministic, varied, and the colour keeps the skeleton", "[styleprogression]")
{
    for (const auto style : kProgressionStyles)
        for (const auto* mode : progressionModes (style))
        {
            INFO (progressionStyleName (style) << " " << mode->name);
            const StyleProgressionSettings s { style, mode, 8, ProgressionColour::Usual, 5 };
            CHECK (generateStyleProgression (s).chords == generateStyleProgression (s).chords);

            const auto several = generateStyleProgressions (s, 6);
            REQUIRE (several.size() == 6);
            for (std::size_t i = 0; i < several.size(); ++i)
                for (std::size_t j = i + 1; j < several.size(); ++j)
                    CHECK_FALSE (several[i].chords == several[j].chords);
        }

    for (int v = 0; v < 20; ++v)
    {
        const auto plain = generateStyleProgression ({ ProgressionStyle::Modal, &scales::dorian, 8, ProgressionColour::Simple, v });
        const auto rich = generateStyleProgression ({ ProgressionStyle::Modal, &scales::dorian, 8, ProgressionColour::Rich, v });
        REQUIRE (plain.chords.size() == rich.chords.size());
        for (std::size_t i = 0; i < plain.chords.size(); ++i)
            CHECK (plain.chords[i].root == rich.chords[i].root);
    }
}

TEST_CASE ("Style progressions: spelling follows the key", "[styleprogression]")
{
    const ScopedNoteNaming naming (NoteNaming::English);
    StyleProgression p;
    p.mode = &scales::major;
    p.chords = { { 0, { 0, 0 }, { 0, 0 }, "maj7", "IM7" }, { 1, { 1, -1 }, { 1, -1 }, "7", "subV7" }, { 2, { 3, 1 }, { 3, 1 }, "dim7", "#iv" } };
    CHECK (p.symbols (PitchClass (0)) == std::vector<std::string> { "Cmaj7", "Db7", "F#dim7" });
    CHECK (p.symbols (PitchClass (4)) == std::vector<std::string> { "Emaj7", "F7", "A#dim7" });
    CHECK (p.symbols (PitchClass (1)) == std::vector<std::string> { "Dbmaj7", "D7", "Gdim7" }); // not Ebb7

    const ScopedNoteNaming solfege (NoteNaming::Solfege);
    CHECK (p.symbols (PitchClass (0)).front() == "Domaj7");
}

TEST_CASE ("Style progressions: realised in 12, 19 and 31 divisions", "[styleprogression]")
{
    const GridChord::Degree flatThree { 2, -1 }, sharpTwo { 1, 1 };
    CHECK (flatThree.in (PitchClass (0)) == sharpTwo.in (PitchClass (0)));
    CHECK (flatThree.in (PitchClass (0, 31)).value() == 8);
    CHECK (sharpTwo.in (PitchClass (0, 31)).value() == 7);
    CHECK (flatThree.in (PitchClass (0, 19)).value() == 5);
    CHECK (sharpTwo.in (PitchClass (0, 19)).value() == 4);

    for (const int n : { 12, 19, 24, 31 })
        for (const auto style : kProgressionStyles)
            for (const auto* mode : progressionModes (style))
                for (int tonic = 0; tonic < n; tonic += 5)
                {
                    const auto p = generateStyleProgression ({ style, mode, 16, ProgressionColour::Rich, tonic });
                    const auto chords = realiseStyleProgression (p, PitchClass (tonic, n), {});
                    INFO (describe (p) << " in " << n);
                    REQUIRE (chords.size() == p.chords.size());
                    int ticks = 0;
                    for (std::size_t i = 0; i < chords.size(); ++i)
                    {
                        const auto& c = chords[i];
                        ticks += c.ticks;
                        REQUIRE (c.notes.size() >= 3);
                        CHECK (std::is_sorted (c.notes.begin(), c.notes.end()));
                        CHECK (c.chord.divisions() == n);
                        CHECK (PitchClass (c.notes.front(), n) == p.chords[i].bass.in (PitchClass (tonic, n)));
                        CHECK (c.notes.front() >= 3 * n);
                        CHECK (c.notes.back() < 8 * n);
                    }
                    CHECK (ticks == 16 * TimeSignature {}.barTicks());
                }
}

TEST_CASE ("Style progressions: a baroque grid is written without parallel fifths or octaves", "[styleprogression]")
{
    int errors = 0, chordsWritten = 0;
    for (const auto* mode : progressionModes (ProgressionStyle::Baroque))
        for (const auto colour : kColours)
            for (int v = 0; v < 6; ++v)
            {
                const auto p = generateStyleProgression ({ ProgressionStyle::Baroque, mode, 16, colour, v });
                std::vector<VoicedChord> voiced;
                for (const auto& c : realiseStyleProgression (p, PitchClass (0), {}))
                {
                    CHECK (c.notes.size() == 4);
                    voiced.push_back ({ c.notes, c.chord });
                }
                chordsWritten += static_cast<int> (voiced.size());
                for (const auto& issue : checkVoiceLeading (voiced, 12))
                    if (issue.rule == VoiceLeadingRule::parallelFifths || issue.rule == VoiceLeadingRule::parallelOctaves)
                    {
                        ++errors;
                        UNSCOPED_INFO (describe (p) << " at " << issue.chord << " " << issue.title);
                    }
            }
    INFO (chordsWritten << " chords");
    CHECK (errors == 0);
}

TEST_CASE ("Style progressions: any meter is filled, sections start on their bar", "[styleprogression]")
{
    for (const auto& meter : commonTimeSignatures())
    {
        const auto p = generateStyleProgression ({ ProgressionStyle::Baroque, &scales::naturalMinor, 16, ProgressionColour::Rich, 3 });
        int ticks = 0;
        for (const auto& c : realiseStyleProgression (p, PitchClass (9), meter))
        {
            CHECK (c.ticks > 0);
            ticks += c.ticks;
        }
        INFO (meter.text());
        CHECK (ticks == 16 * meter.barTicks());
    }

    const auto aaba = generateStyleProgression ({ ProgressionStyle::Jazz, &scales::major, 32, ProgressionColour::Usual, 1 });
    const auto sections = formSections (aaba);
    REQUIRE (sections.size() == 4);
    CHECK (sections[2].label == "B");
    for (std::size_t i = 0; i < sections.size(); ++i)
        CHECK (aaba.chords[static_cast<std::size_t> (sections[i].first)].bar == static_cast<int> (i) * 8);
}

TEST_CASE ("Style progressions: the A sections of an AABA are the same", "[styleprogression]")
{
    const auto bar = [] (const StyleProgression& p, int b)
    {
        std::vector<std::string> out;
        for (const auto& c : p.chords)
            if (c.bar == b)
                out.push_back (c.numeral);
        return out;
    };
    for (const auto* mode : progressionModes (ProgressionStyle::Jazz))
        for (int v = 0; v < 30; ++v)
        {
            const auto p = generateStyleProgression ({ ProgressionStyle::Jazz, mode, 32, ProgressionColour::Rich, v });
            INFO (describe (p));
            for (int b = 0; b < 6; ++b)
            {
                CHECK (bar (p, b) == bar (p, 8 + b));
                CHECK (bar (p, b) == bar (p, 24 + b));
            }
        }
}

TEST_CASE ("Style progressions: the mode follows the key", "[styleprogression]")
{
    CHECK (&closestProgressionMode (ProgressionStyle::Jazz, scales::harmonicMinor) == &scales::naturalMinor);
    CHECK (&closestProgressionMode (ProgressionStyle::Pop, scales::mixolydian) == &scales::major);
    CHECK (&closestProgressionMode (ProgressionStyle::Modal, scales::lydian) == &scales::lydian);
    CHECK (&closestProgressionMode (ProgressionStyle::Modal, scales::harmonicMinor) == &scales::dorian);
    CHECK (generateStyleProgression ({ ProgressionStyle::Jazz, &scales::dorian, 9, ProgressionColour::Usual, 0 }).bars == 8);
}
