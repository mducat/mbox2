#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/Form.h"

using namespace mbox::theory;

namespace
{
    const Key cMajor { PitchClass (0), Mode::Major };

    struct Piece
    {
        std::vector<Chord> chords;
        std::vector<int> beats;

        Piece& add (int root, const ChordQuality& q, int b = 4)
        {
            chords.emplace_back (PitchClass (root), q);
            beats.push_back (b);
            return *this;
        }

        FormAnalysis analyse (const std::vector<FormSection>& sections, int phraseBars = 4) const
        {
            std::vector<AnalysisChord> in;
            for (const auto& c : chords)
                in.push_back ({ c, std::nullopt });
            return analyseForm (chords, beats, analyseFunctions (in, cMajor), sections, phraseBars);
        }
    };

    // I vi ii V (half cadence) | I vi V I (perfect cadence): an 8-bar period in C.
    Piece period()
    {
        Piece p;
        p.add (0, chords::major).add (9, chords::minor).add (2, chords::minor).add (7, chords::major);
        p.add (0, chords::major).add (9, chords::minor).add (7, chords::major).add (0, chords::major);
        return p;
    }

    bool contains (const std::vector<std::string>& remarks, const std::string& text)
    {
        for (const auto& r : remarks)
            if (r.find (text) != std::string::npos)
                return true;
        return false;
    }
} // namespace

TEST_CASE ("normaliseSections sorts, clamps and keeps one section per chord")
{
    const auto s = normaliseSections ({ { "B", 4, 0 }, { "A", 0, 12 }, { "X", 9, 1 }, { "C", 4, 2 }, { "", 6, 1 } }, 8);
    REQUIRE (s.size() == 3);
    CHECK (s[0] == FormSection { "A", 0, FormSection::kMaxRepeats });
    CHECK (s[1] == FormSection { "C", 4, 2 }); // the last one given on chord 4 wins
    CHECK (s[2].first == 6);
    CHECK (s[2].label == "D"); // after A and C
    CHECK (sectionLast (s, 0, 8) == 3);
    CHECK (sectionLast (s, 2, 8) == 7);
    CHECK (sectionOf (s, 5) == 1);
    CHECK (sectionOf (normaliseSections ({ { "A", 2, 1 } }, 4), 1) == -1);
}

TEST_CASE ("suggestSectionLabel takes the next letter")
{
    CHECK (suggestSectionLabel ({}, 0) == "A");
    CHECK (suggestSectionLabel ({ { "A", 0, 1 }, { "Pont", 4, 1 } }, 8) == "B");
    CHECK (suggestSectionLabel ({ { "A", 0, 1 }, { "B'", 4, 1 } }, 8) == "C");
}

TEST_CASE ("playOrder writes the repeats out")
{
    const std::vector<FormSection> s { { "A", 1, 2 }, { "B", 3, 1 } };
    CHECK (playOrder (s, 5) == std::vector<int> { 0, 1, 2, 1, 2, 3, 4 });
    CHECK (playOrder ({}, 3) == std::vector<int> { 0, 1, 2 });
}

TEST_CASE ("remapSections follows inserted and removed chords")
{
    const std::vector<FormSection> s { { "A", 0, 1 }, { "B", 2, 1 }, { "C", 3, 1 } };
    // Chord 2 (all of B) removed: B and C land on the same chord, C wins.
    const auto removed = remapSections (s, 4, [] (int i) { return i > 2 ? i - 1 : i; });
    REQUIRE (removed.size() == 2);
    CHECK (removed[1].label == "C");
    CHECK (removed[1].first == 2);

    // A chord inserted at 2 joins A (the end of the section before).
    const auto inserted = remapSections (s, 6, [] (int i) { return i >= 2 && i != 0 ? i + 1 : i; });
    CHECK (inserted[1].first == 3);
    CHECK (inserted[2].first == 4);
}

TEST_CASE ("analyseForm cuts a section into 4-bar phrases and finds the period")
{
    const auto a = period().analyse ({ { "A", 0, 1 } });
    REQUIRE (a.sections.size() == 1);
    const auto& s = a.sections[0];
    CHECK (s.bars == 8.0);
    REQUIRE (s.phrases.size() == 2);
    CHECK (s.phrases[0].first == 0);
    CHECK (s.phrases[0].last == 3);
    CHECK (s.phrases[0].cadence == CadenceKind::Half);
    CHECK (s.phrases[1].cadence == CadenceKind::Perfect);
    CHECK (s.phrases[0].role == "ant\xC3\xA9" "c\xC3\xA9" "dent");
    CHECK (s.phrases[1].role == "cons\xC3\xA9quent");
    CHECK (s.phrases[0].regular);
    CHECK (s.closed);
    CHECK (contains (s.remarks, "p\xC3\xA9riode parall\xC3\xA8le"));
}

TEST_CASE ("analyseForm with 8-bar phrases keeps the period in one phrase")
{
    const auto a = period().analyse ({ { "A", 0, 1 } }, 8);
    REQUIRE (a.sections[0].phrases.size() == 1);
    CHECK (a.sections[0].phrases[0].bars == 8.0);
    CHECK (a.sections[0].phrases[0].cadence == CadenceKind::Perfect);
}

TEST_CASE ("analyseForm names an AABA song form and compares the sections")
{
    auto p = period();
    // B: IV V iii vi  ii V (half cadence), 2 bars each for the last two -> 8 bars
    p.add (5, chords::major).add (7, chords::major).add (4, chords::minor).add (9, chords::minor);
    p.add (2, chords::minor, 8).add (7, chords::major, 8);
    // Last A: the period again.
    const auto again = period();
    for (std::size_t i = 0; i < again.chords.size(); ++i)
        p.add (again.chords[i].root().value(), again.chords[i].quality());

    const auto a = p.analyse ({ { "A", 0, 2 }, { "B", 8, 1 }, { "A", 14, 1 } });
    REQUIRE (a.sections.size() == 3);
    CHECK (a.sequence == "A A B A");
    CHECK (a.name == "forme AABA (chanson)");
    CHECK (a.totalBars == 32);
    CHECK (a.sections[1].ending == CadenceKind::Half);
    CHECK_FALSE (a.sections[1].closed);
    CHECK (contains (a.sections[1].remarks, "demi-cadence"));
    CHECK (contains (a.sections[2].remarks, "Reprend A \xC3\xA0 l'identique"));
    CHECK (a.sections[2].similarTo == 0);
    CHECK (a.remarks.empty());
}

TEST_CASE ("analyseForm flags irregular lengths, open endings and look-alike sections")
{
    Piece p;
    // A: 5 bars, ends on V.
    p.add (0, chords::major).add (5, chords::major).add (9, chords::minor).add (2, chords::minor).add (7, chords::major);
    // B: the same chords, labelled differently.
    p.add (0, chords::major).add (5, chords::major).add (9, chords::minor).add (2, chords::minor).add (7, chords::major);
    const auto a = p.analyse ({ { "A", 0, 1 }, { "B", 5, 1 } });
    CHECK (contains (a.sections[0].remarks, "pas un multiple de 4"));
    CHECK (contains (a.sections[1].remarks, "m\xC3\xAAme lettre (A')"));
    CHECK (contains (a.remarks, "cadence parfaite"));
    CHECK (a.name == "forme binaire (AB)");
}

TEST_CASE ("analyseForm without sections reads the whole piece")
{
    const auto a = period().analyse ({});
    REQUIRE (a.sections.size() == 1);
    CHECK (a.sections[0].phrases.size() == 2);
    CHECK (a.name.empty());
    CHECK (a.sequence.empty());
}

TEST_CASE ("analyseForm names rondos, ternary forms and verse-chorus songs")
{
    Piece p;
    for (int i = 0; i < 7; ++i)
        p.add (0, chords::major).add (7, chords::major).add (0, chords::major).add (0, chords::major);
    CHECK (p.analyse ({ { "A", 0, 1 }, { "B", 4, 1 }, { "A", 8, 1 }, { "C", 12, 1 }, { "A", 16, 1 } }).name == "rondo (ABACA)");
    CHECK (p.analyse ({ { "A", 0, 1 }, { "B", 4, 1 }, { "A'", 8, 1 } }).name == "forme ternaire (ABA)");
    CHECK (p.analyse ({ { "Intro", 0, 1 }, { "Couplet", 4, 1 }, { "Refrain", 8, 1 }, { "Couplet", 12, 1 }, { "Refrain", 16, 2 }, { "Coda", 20, 1 } }).name
           == "forme couplet\xE2\x80\x93refrain, avec introduction et coda");
    CHECK (p.analyse ({ { "A", 0, 2 }, { "Pont", 4, 1 }, { "A", 8, 1 } }).name == "forme AABA (chanson)");
}
