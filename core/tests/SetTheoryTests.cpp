#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "mbox/theory/SetTheory.h"

#include <set>

using namespace mbox::theory;
using namespace mbox::theory::sets;

namespace
{
    PitchClassSet s12 (std::initializer_list<int> steps) { return PitchClassSet (steps); }
    PitchClassSet sN (int n, std::vector<int> steps) { return makeSet (n, steps); }
    std::string forte (std::initializer_list<int> steps) { return forteName (s12 (steps))->toString(); }
} // namespace

TEST_CASE ("Normal form and prime form")
{
    CHECK (normalForm (s12 ({ 4, 7, 0 })) == std::vector<int> { 0, 4, 7 });
    CHECK (normalForm (s12 ({ 7, 11, 2, 5 })) == std::vector<int> { 11, 2, 5, 7 }); // G7 -> B D F G
    CHECK (primeForm (s12 ({ 0, 4, 7 })) == std::vector<int> { 0, 3, 7 });
    CHECK (primeForm (s12 ({ 9, 0, 4 })) == std::vector<int> { 0, 3, 7 });
    CHECK (primeForm (s12 ({ 0, 4, 7, 10 })) == std::vector<int> { 0, 2, 5, 8 });
    CHECK (primeForm (s12 ({ 0, 2, 4, 5, 7, 9, 11 })) == std::vector<int> { 0, 1, 3, 5, 6, 8, 10 });
    CHECK (primeForm (s12 ({ 0, 4, 8 })) == std::vector<int> { 0, 4, 8 });
    CHECK (primeForm (PitchClassSet::withDivisions (12)).empty());
}

TEST_CASE ("Rahn and Forte packings differ on exactly six classes")
{
    int differences = 0;
    for (int k = 1; k <= 12; ++k)
        for (const auto& c : setClasses (12, k))
            if (primeForm (c, Packing::rahn) != primeForm (c, Packing::forte))
                ++differences;
    CHECK (differences == 6);
    CHECK (primeForm (*fromForteName ("5-20"), Packing::forte) == std::vector<int> { 0, 1, 3, 7, 8 });
    CHECK (primeForm (*fromForteName ("5-20"), Packing::rahn) == std::vector<int> { 0, 1, 5, 6, 8 });
    CHECK (primeForm (*fromForteName ("6-Z29"), Packing::forte) == std::vector<int> { 0, 1, 3, 6, 8, 9 });
}

TEST_CASE ("Interval vectors")
{
    CHECK (intervalVector (s12 ({ 0, 4, 7 })) == std::vector<int> { 0, 0, 1, 1, 1, 0 });
    CHECK (formatVector (intervalVector (s12 ({ 0, 2, 4, 5, 7, 9, 11 }))) == "<254361>");
    CHECK (intervalVector (s12 ({ 0, 1, 4, 6 })) == std::vector<int> { 1, 1, 1, 1, 1, 1 });
    CHECK (intervalVector (sN (19, { 0, 6, 11 })).size() == 9);
    CHECK (formatPrimeForm ({ 0, 1, 4, 10, 11 }, 12) == "(014te)");
    CHECK (formatPrimeForm ({ 0, 5, 11 }, 19) == "(0 5 11)");
}

TEST_CASE ("Forte catalogue")
{
    CHECK (forte ({ 0, 4, 7 }) == "3-11");
    CHECK (forte ({ 0, 3, 6, 9 }) == "4-28");
    CHECK (forte ({ 0, 4, 7, 10 }) == "4-27");
    CHECK (forte ({ 0, 1, 4, 6 }) == "4-Z15");
    CHECK (forte ({ 0, 1, 3, 7 }) == "4-Z29");
    CHECK (forte ({ 0, 2, 4, 5, 7, 9, 11 }) == "7-35");
    CHECK (forte ({ 0, 2, 4, 7, 9 }) == "5-35");
    CHECK (forte ({ 0, 1, 3, 4, 6, 7, 9, 10 }) == "8-28");
    CHECK (forte ({ 0, 2, 4, 6, 8, 10 }) == "6-35");
    CHECK (forte ({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }) == "12-1");
    CHECK (! forteName (sN (19, { 0, 6, 11 })));

    // Sizes of the rows and of the whole catalogue.
    const std::vector<int> sizes { 1, 6, 12, 29, 38, 50, 38, 29, 12, 6, 1, 1 };
    int total = 1; // the empty set
    for (int k = 1; k <= 12; ++k)
    {
        const auto row = setClasses (12, k);
        CHECK (static_cast<int> (row.size()) == sizes[static_cast<std::size_t> (k - 1)]);
        total += static_cast<int> (row.size());
        std::set<std::vector<int>> distinct;
        for (const auto& c : row)
        {
            CHECK (c.size() == k);
            distinct.insert (primeForm (c));
        }
        CHECK (static_cast<int> (distinct.size()) == static_cast<int> (row.size()));
    }
    CHECK (total == 224);

    // Complements share Forte's number, except the Z hexachords.
    for (int k = 1; k <= 11; ++k)
        for (const auto& c : setClasses (12, k))
        {
            const auto a = *forteName (c);
            const auto b = *forteName (complement (c));
            CHECK (b.cardinality == 12 - k);
            if (! (k == 6 && a.z))
                CHECK (b.index == a.index);
        }

    CHECK (fromForteName ("6-z44") == fromForteName ("6-Z44"));
    CHECK (primeForm (*fromForteName ("4-Z15")) == std::vector<int> { 0, 1, 4, 6 });
    CHECK (! fromForteName ("3-13"));
    CHECK (! fromForteName ("abc"));
}

TEST_CASE ("Z relation")
{
    const auto z = zPartners (s12 ({ 0, 1, 4, 6 }));
    REQUIRE (z.partners.size() == 1);
    CHECK (forteName (z.partners.front())->toString() == "4-Z29");

    CHECK (zPartners (s12 ({ 0, 4, 7 })).partners.empty());

    // Every Z flag of the catalogue has a partner and the other way round, also for large sets.
    for (int k = 2; k <= 10; ++k)
        for (const auto& c : setClasses (12, k))
        {
            const auto partners = zPartners (c).partners;
            CHECK (forteName (c)->z == ! partners.empty());
            for (const auto& p : partners)
                CHECK (intervalVector (p) == intervalVector (c));
        }

    // Z hexachords: the partner is the complement's class.
    const auto r = relate (*fromForteName ("6-Z44"), *fromForteName ("6-Z19"));
    CHECK (r.zRelated);
    CHECK (r.label() == "relation Z");

    // Z relations exist in other tunings too (all-interval tetrachords of 19-TET are not unique).
    const auto z19 = zPartners (sN (19, { 0, 1, 3, 7 }));
    for (const auto& p : z19.partners)
        CHECK (intervalVector (p) == intervalVector (sN (19, { 0, 1, 3, 7 })));
}

TEST_CASE ("Symmetry and common tones")
{
    const auto aug = symmetryOf (s12 ({ 0, 4, 8 }));
    CHECK (aug.transpositions == std::vector<int> { 0, 4, 8 });
    CHECK (aug.inversions == std::vector<int> { 0, 4, 8 });
    CHECK (aug.classSize (12) == 4);

    const auto triad = symmetryOf (s12 ({ 0, 4, 7 }));
    CHECK (triad.transpositions == std::vector<int> { 0 });
    CHECK (triad.inversions.empty());
    CHECK (triad.classSize (12) == 24);

    CHECK (symmetryOf (s12 ({ 0, 3, 6, 9 })).classSize (12) == 3);
    CHECK (symmetryOf (s12 ({ 0, 2, 4, 5, 7, 9, 11 })).inversions == std::vector<int> { 4 }); // axis D / G#

    const auto tct = transpositionCommonTones (s12 ({ 0, 2, 4, 5, 7, 9, 11 }));
    CHECK (tct[0] == 7);
    CHECK (tct[7] == 6); // C major -> G major: 6 common tones
    CHECK (tct[6] == 2);

    const auto ict = inversionCommonTones (s12 ({ 0, 4, 7 }));
    CHECK (ict[7] == 2); // T7I: C E G -> G Eb C
    CHECK (ict[4] == 2); // T4I: C E G -> E C A
    CHECK (ict[1] == 0);
}

TEST_CASE ("Relations between sets")
{
    const auto c = s12 ({ 0, 4, 7 });
    CHECK (relate (c, s12 ({ 5, 9, 0 })).label() == "T5");
    CHECK (relate (c, s12 ({ 9, 0, 4 })).tni == std::vector<int> { 4 }); // C -> Am
    CHECK (relate (c, s12 ({ 9, 0, 4 })).label() == "T4I");
    CHECK (relate (s12 ({ 0, 4, 8 }), s12 ({ 0, 4, 8 })).tn == std::vector<int> { 0, 4, 8 });
    CHECK (relate (c, s12 ({ 0, 4, 7, 10 })).subset);
    CHECK (relate (s12 ({ 0, 3, 7 }), s12 ({ 0, 2, 4, 5, 7, 9, 11 })).abstractSubset);
    CHECK (relate (s12 ({ 0, 2, 4, 6, 8, 10 }), s12 ({ 1, 3, 5, 7, 9, 11 })).complementary);
    CHECK (relate (s12 ({ 0, 4, 7, 10 }), s12 ({ 0, 4, 7, 11 })).label().empty());

    const auto steps = analyseSteps ({ c, s12 ({ 5, 9, 0 }), s12 ({ 2, 5, 9 }) });
    REQUIRE (steps.size() == 2);
    CHECK (steps[0].relation.label() == "T5");
    CHECK (steps[0].moved == 2);
    CHECK (steps[1].relation.label() == "T2I"); // F -> Dm
}

TEST_CASE ("Counting set classes in N-TET")
{
    CHECK (classCount (12, 3) == 12);
    CHECK (classCount (12, 6) == 50);
    CHECK (classCount (12) == 224);
    for (const int n : { 7, 12, 19 })
        for (int k = 0; k <= n; ++k)
        {
            const auto listed = setClasses (n, k);
            if (k > 0 && ! listed.empty())
                CHECK (static_cast<double> (listed.size()) == classCount (n, k));
        }
    CHECK (classCount (19, 3) == 30);
    CHECK (classCount (31, 3) == 80);
}

TEST_CASE ("Catalogue names in other tunings")
{
    const auto name = catalogueName (sN (19, { 0, 6, 11 }));
    CHECK (name.cardinality == 3);
    CHECK (name.classesOfSize == 30);
    CHECK (name.index >= 1);
    CHECK (! name.forte);

    // Two sets of one class share the name, prime forms are ranked.
    CHECK (catalogueName (sN (19, { 3, 9, 14 })).index == name.index);
    CHECK (catalogueName (sN (31, { 0, 1, 2 })).index == 1);
    CHECK (catalogueName (s12 ({ 0, 4, 7 })).toString() == "3-11");
}

TEST_CASE ("Common names")
{
    CHECK (commonName (s12 ({ 2, 6, 9 })) == "Accord parfait majeur / mineur");
    CHECK (commonName (s12 ({ 7, 11, 2, 5 })) == "7e de dominante / semi-diminuée");
    CHECK (commonName (s12 ({ 0, 2, 4, 6, 9, 10 })) == "Accord mystique (Scriabine)");
    CHECK (commonName (s12 ({ 0, 1, 3, 4, 6, 7, 9, 10 })) == "Octatonique (mode 2 de Messiaen)");
    CHECK (commonName (s12 ({ 0, 1, 2, 4, 9 })).empty());
    CHECK (commonName (sN (19, { 0, 6, 11 })).empty());
}

TEST_CASE ("Subset classes")
{
    const auto trichords = subsetClasses (s12 ({ 0, 2, 4, 5, 7, 9, 11 }), 3);
    REQUIRE (! trichords.empty());
    int total = 0;
    for (const auto& t : trichords)
        total += t.count;
    CHECK (total == 35);
    // 3-11 (6 triads) and 3-7, 3-9 are among the most frequent.
    bool triads = false;
    for (const auto& t : trichords)
        if (forteName (t.primeForm)->toString() == "3-11")
            triads = t.count == 6;
    CHECK (triads);
    CHECK (trichords.front().count >= 6);
}

TEST_CASE ("Fourier coefficients")
{
    // The whole-tone scale is perfectly even for k = 6 and has nothing at k = 1..5.
    const auto wt = fourierMagnitudes (s12 ({ 0, 2, 4, 6, 8, 10 }));
    REQUIRE (wt.size() == 6);
    CHECK (wt[5] == Catch::Approx (6.0));
    for (int k = 0; k < 5; ++k)
        CHECK (wt[static_cast<std::size_t> (k)] == Catch::Approx (0.0).margin (1e-9));

    // The diatonic scale maximises |F5| among heptachords.
    const auto dia = fourierMagnitudes (s12 ({ 0, 2, 4, 5, 7, 9, 11 }));
    CHECK (dia[4] == Catch::Approx (maxFourierMagnitude (12, 7, 5)));
    for (const auto& c : setClasses (12, 7))
        CHECK (fourierMagnitudes (c)[4] <= dia[4] + 1e-9);

    // Magnitudes are invariant under Tn / TnI and shared by Z partners.
    const auto a = fourierMagnitudes (s12 ({ 0, 1, 4, 6 }));
    const auto b = fourierMagnitudes (s12 ({ 0, 1, 3, 7 }));
    for (std::size_t k = 0; k < a.size(); ++k)
        CHECK (a[k] == Catch::Approx (b[k]));

    // The bound is reached and never exceeded, in other divisions too.
    for (const int n : { 12, 19 })
        for (int size = 1; size <= 5; ++size)
            for (const auto& c : setClasses (n, size))
                for (int k = 1; k <= n / 2; ++k)
                    CHECK (fourierMagnitudes (c)[static_cast<std::size_t> (k - 1)] <= maxFourierMagnitude (n, size, k) + 1e-9);
}
