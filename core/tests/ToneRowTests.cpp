#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/NoteNaming.h"
#include "mbox/theory/ToneRow.h"

#include <algorithm>

using namespace mbox::theory;

namespace
{
    // Berg, violin concerto: G Bb D F# A C E G# B C# D# F.
    const ToneRow berg ({ 7, 10, 2, 6, 9, 0, 4, 8, 11, 1, 3, 5 });

    // Schoenberg, Suite op. 25: E F G Db Gb Eb Ab D B C A Bb.
    const ToneRow op25 ({ 4, 5, 7, 1, 6, 3, 8, 2, 11, 0, 9, 10 });

    bool contains (const std::vector<RowFormId>& ids, RowFormId id)
    {
        return std::find (ids.begin(), ids.end(), id) != ids.end();
    }
} // namespace

TEST_CASE ("Parsing a row from numbers and note names", "[tonerow]")
{
    const auto numbers = ToneRow::parse ("0 11 7 8 3 1 2 10 6 5 4 9", 12);
    REQUIRE (numbers);
    CHECK (numbers->steps() == std::vector<int> { 0, 11, 7, 8, 3, 1, 2, 10, 6, 5, 4, 9 });
    CHECK (numbers->isComplete());

    const auto te = ToneRow::parse ("0, e, 7, 8, 3, 1, 2, t, 6, 5, 4, 9", 12);
    REQUIRE (te);
    CHECK (*te == *numbers);

    const auto names = ToneRow::parse ("G Bb D F# A C E G# B C# D# F", 12);
    REQUIRE (names);
    CHECK (*names == berg);

    const auto solfege = ToneRow::parse ("Sol Sib Ré Fa# La Do Mi Sol# Si Do# Ré# Fa", 12);
    REQUIRE (solfege);
    CHECK (*solfege == berg);

    // Names map to the closest step of N-TET: E = 6 in 19-TET, 10 in 31-TET.
    const auto in19 = ToneRow::parse ("C E", 19);
    REQUIRE (in19);
    CHECK (in19->steps() == std::vector<int> { 0, 6 });

    // Numbers are taken modulo N.
    const auto wrapped = ToneRow::parse ("0 18 19", 19);
    REQUIRE (wrapped);
    CHECK (wrapped->steps() == std::vector<int> { 0, 18, 0 });

    CHECK_FALSE (ToneRow::parse ("", 12));
    CHECK_FALSE (ToneRow::parse ("0 1 x", 12));
    CHECK_FALSE (ToneRow::parse ("C Hmm", 12));
}

TEST_CASE ("Completeness, missing and repeated steps", "[tonerow]")
{
    CHECK (berg.isComplete());
    CHECK (berg.missing().empty());
    CHECK (ToneRow::chromatic (31).isComplete());

    const ToneRow partial ({ 0, 4, 4, 7 }, 12);
    CHECK_FALSE (partial.isComplete());
    CHECK (partial.repeated() == std::vector<int> { 4 });
    CHECK (partial.missing().size() == 9);
    CHECK (partial.withoutRepeats().steps() == std::vector<int> { 0, 4, 7 });
}

TEST_CASE ("The four forms with absolute labels", "[tonerow]")
{
    // P0 of the Berg row starts on C, keeps its intervals.
    const auto p0 = berg.form ({ RowForm::prime, 0 });
    CHECK (p0.steps() == std::vector<int> { 0, 3, 7, 11, 2, 5, 9, 1, 4, 6, 8, 10 });
    CHECK (p0.intervals() == berg.intervals());

    // R n ends on n.
    const auto r7 = berg.form ({ RowForm::retrograde, 7 });
    CHECK (r7 == berg.retrograde());
    CHECK (r7.steps().back() == 7);

    // I7: mirrored intervals from G.
    const auto i7 = berg.form ({ RowForm::inversion, 7 });
    CHECK (i7.steps() == std::vector<int> { 7, 4, 0, 8, 5, 2, 10, 6, 3, 1, 11, 9 });

    // RI n ends on n.
    const auto ri7 = berg.form ({ RowForm::retrogradeInversion, 7 });
    CHECK (ri7 == i7.retrograde());

    CHECK (berg.label ({ RowForm::prime, 7 }) == "P7");
    CHECK (berg.label ({ RowForm::prime, 7 }, true) == "P0");
    CHECK (berg.label ({ RowForm::retrogradeInversion, 9 }, true) == "RI2");
    CHECK (berg.absoluteIndex (2) == 9);
}

TEST_CASE ("Forms in 19 and 31-TET", "[tonerow]")
{
    const ToneRow row ({ 0, 3, 11, 7, 14 }, 19);
    CHECK (row.form ({ RowForm::inversion, 0 }).steps() == std::vector<int> { 0, 16, 8, 12, 5 });
    CHECK (row.form ({ RowForm::prime, 18 }).steps() == std::vector<int> { 18, 2, 10, 6, 13 });

    const auto chromatic = ToneRow::chromatic (31);
    CHECK (chromatic.inverted().steps()[1] == 30);
    CHECK (chromatic.isAllInterval() == false);
}

TEST_CASE ("Serial matrix", "[tonerow]")
{
    const auto m = rowMatrix (op25);
    REQUIRE (m.size() == 12);

    // First row = the row, first column = its inversion, diagonal = first note.
    CHECK (m.line (RowForm::prime, 0) == op25);
    CHECK (m.line (RowForm::inversion, 0) == op25.inverted());
    for (int k = 0; k < 12; ++k)
        CHECK (m.at (k, k) == op25[0]);

    // Every line is a form, and lineOf finds it back.
    for (int r = 0; r < 12; ++r)
    {
        const RowFormId p { RowForm::prime, m.at (r, 0) };
        CHECK (m.line (RowForm::prime, r) == op25.form (p));
        CHECK (m.lineOf (p) == r);

        const RowFormId ri { RowForm::retrogradeInversion, m.at (0, r) };
        CHECK (m.line (RowForm::retrogradeInversion, r) == op25.form (ri));
        CHECK (m.lineOf (ri) == r);
    }

    // Every row and column of a complete row's matrix is a complete row.
    for (int k = 0; k < 12; ++k)
    {
        CHECK (m.line (RowForm::prime, k).isComplete());
        CHECK (m.line (RowForm::inversion, k).isComplete());
    }

    // A shorter row (5 of 19 steps) still gives a square matrix of its forms.
    const ToneRow short19 ({ 0, 3, 11, 7, 14 }, 19);
    const auto m19 = rowMatrix (short19);
    REQUIRE (m19.size() == 5);
    CHECK (m19.line (RowForm::inversion, 0) == short19.inverted());
    CHECK (m19.line (RowForm::retrograde, 2) == short19.form ({ RowForm::retrograde, m19.at (2, 0) }));
}

TEST_CASE ("All-interval rows", "[tonerow]")
{
    // Berg, Lyric Suite (Klein's Mutterakkord) is all-interval; the violin concerto is not.
    const ToneRow lyric ({ 5, 4, 0, 9, 7, 2, 8, 1, 3, 6, 10, 11 });
    CHECK (lyric.isAllInterval());
    CHECK_FALSE (berg.isAllInterval());

    for (int n : { 12, 24, 22 })
        for (unsigned seed = 1; seed <= 3; ++seed)
        {
            const auto r = ToneRow::random (n, seed, true);
            REQUIRE (r);
            CHECK (r->isComplete());
            CHECK (r->isAllInterval());
        }

    // Impossible for a complete row of an odd N, possible for a shorter one.
    CHECK_FALSE (ToneRow::random (19, 1, true));
    const auto shorter = ToneRow::random (31, 7, true, 12);
    REQUIRE (shorter);
    CHECK (shorter->size() == 12);
    CHECK (shorter->hasNoRepeats());
    CHECK (shorter->isAllInterval());
}

TEST_CASE ("Random rows are reproducible and complete", "[tonerow]")
{
    const auto a = ToneRow::random (31, 42);
    const auto b = ToneRow::random (31, 42);
    REQUIRE (a);
    REQUIRE (b);
    CHECK (*a == *b);
    CHECK (a->isComplete());
    CHECK (a->divisions() == 31);
}

TEST_CASE ("Symmetries and hexachordal combinatoriality", "[tonerow]")
{
    // Every row is its own P of its first note.
    CHECK (contains (berg.symmetries(), { RowForm::prime, 7 }));

    // Webern op. 21 is its own retrograde (transposed): R of some index equals P.
    const ToneRow op21 ({ 9, 6, 7, 8, 4, 5, 11, 10, 2, 1, 0, 3 });
    const auto sym = op21.symmetries();
    CHECK (std::any_of (sym.begin(), sym.end(), [] (RowFormId id) { return id.form == RowForm::retrograde; }));

    // Schoenberg's op. 25 row: I-combinatorial with I11 (first hexachord {4,5,7,1,6,3}).
    const auto comb = op25.combinatorialForms();
    CHECK (contains (comb, { RowForm::inversion, 11 }));
    for (const auto id : comb)
    {
        const auto f = op25.form (id);
        for (int k = 0; k < 6; ++k)
            for (int j = 0; j < 6; ++j)
                CHECK (f[k] != op25[j]);
    }

    // The chromatic scale is combinatorial with P6 (and more).
    CHECK (contains (ToneRow::chromatic (12).combinatorialForms(), { RowForm::prime, 6 }));

    // Odd N: no hexachords.
    CHECK (ToneRow::chromatic (19).combinatorialForms().empty());
}

TEST_CASE ("Finding the forms that contain a fragment", "[tonerow]")
{
    // G Bb D: the start of P7, and inside other forms.
    const auto forms = berg.formsContaining ({ 7, 10, 2 });
    CHECK (contains (forms, { RowForm::prime, 7 }));

    // Reversed: the end of R7.
    CHECK (contains (berg.formsContaining ({ 2, 10, 7 }), { RowForm::retrograde, 7 }));

    // Inverted: start of I7.
    CHECK (contains (berg.formsContaining ({ 7, 4, 0 }), { RowForm::inversion, 7 }));

    CHECK (berg.formsContaining ({}).empty());
}

TEST_CASE ("Famous rows are complete twelve-tone rows", "[tonerow]")
{
    for (const auto& named : famousRows())
        CHECK (ToneRow (named.steps, 12).isComplete());
}
