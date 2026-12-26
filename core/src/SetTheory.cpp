#include "mbox/theory/SetTheory.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <numbers>
#include <numeric>
#include <set>
#include <utility>

namespace mbox::theory::sets
{

namespace
{
    // Forte's catalogue of 12-TET set classes, in Forte's order, one bit mask
    // (bit k = step k) per class, holding its Rahn prime form. Index 0 = size 1.
    // Built from music21's chord tables (Forte numbers) and checked by the
    // tests: every class appears once, complements share their number except
    // the Z hexachords.
    const std::vector<std::vector<std::uint16_t>>& forteTable()
    {
        static const std::vector<std::vector<std::uint16_t>> table {
        /*  1 */ { 0x001 },
        /*  2 */ { 0x003, 0x005, 0x009, 0x011, 0x021, 0x041 },
        /*  3 */ { 0x007, 0x00B, 0x013, 0x023, 0x043, 0x015, 0x025, 0x045, 0x085, 0x049, 0x089, 0x111 },
        /*  4 */ { 0x00F, 0x017, 0x01B, 0x027, 0x047, 0x087, 0x033, 0x063, 0x0C3, 0x02D, 0x02B, 0x04D, 0x04B, 0x08D, 0x053, 0x0A3, 0x099, 0x093, 0x113, 0x123, 0x055, 0x095, 0x0A5, 0x115, 0x145, 0x129, 0x125, 0x249, 0x08B },
        /*  5 */ { 0x01F, 0x02F, 0x037, 0x04F, 0x08F, 0x067, 0x0C7, 0x05D, 0x057, 0x05B, 0x09D, 0x06B, 0x117, 0x0A7, 0x147, 0x09B, 0x11B, 0x0B3, 0x0CB, 0x163, 0x133, 0x193, 0x0AD, 0x0AB, 0x12D, 0x135, 0x12B, 0x14D, 0x14B, 0x153, 0x24B, 0x253, 0x155, 0x255, 0x295, 0x097, 0x139, 0x127 },
        /*  6 */ { 0x03F, 0x05F, 0x06F, 0x077, 0x0CF, 0x0E7, 0x1C7, 0x0BD, 0x0AF, 0x0BB, 0x0B7, 0x0D7, 0x0DB, 0x13B, 0x137, 0x173, 0x197, 0x1A7, 0x19B, 0x333, 0x15D, 0x157, 0x16D, 0x15B, 0x16B, 0x1AB, 0x25B, 0x26B, 0x2CD, 0x2CB, 0x2B3, 0x2B5, 0x2AD, 0x2AB, 0x555, 0x09F, 0x11F, 0x18F, 0x13D, 0x12F, 0x14F, 0x24F, 0x167, 0x267, 0x25D, 0x257, 0x297, 0x2A7, 0x29B, 0x2D3 },
        /*  7 */ { 0x07F, 0x0BF, 0x13F, 0x0DF, 0x0EF, 0x19F, 0x1CF, 0x17D, 0x15F, 0x25F, 0x17B, 0x29F, 0x177, 0x1AF, 0x1D7, 0x26F, 0x277, 0x2F3, 0x2CF, 0x2E7, 0x337, 0x367, 0x2BD, 0x2AF, 0x2DD, 0x2BB, 0x2B7, 0x2EB, 0x2D7, 0x357, 0x2DB, 0x35B, 0x557, 0x55B, 0x56B, 0x16F, 0x1BB, 0x1B7 },
        /*  8 */ { 0x0FF, 0x17F, 0x27F, 0x1BF, 0x1DF, 0x1EF, 0x33F, 0x39F, 0x3CF, 0x2FD, 0x2BF, 0x2FB, 0x2DF, 0x2F7, 0x35F, 0x3AF, 0x37B, 0x36F, 0x377, 0x3B7, 0x55F, 0x56F, 0x5AF, 0x577, 0x5D7, 0x5BB, 0x5B7, 0x6DB, 0x2EF },
        /*  9 */ { 0x1FF, 0x2FF, 0x37F, 0x3BF, 0x3DF, 0x57F, 0x5BF, 0x5DF, 0x5EF, 0x6DF, 0x6EF, 0x777 },
        /* 10 */ { 0x3FF, 0x5FF, 0x6FF, 0x77F, 0x7BF, 0x7DF },
        /* 11 */ { 0x7FF },
        /* 12 */ { 0xFFF },
        };
        return table;
    }

    using Steps = std::vector<int>;

    /** Key compared to rank the rotations / inversions (smaller = more packed). */
    Steps packingKey (const Steps& rotation, int n, Packing packing)
    {
        const std::size_t k = rotation.size();
        Steps d (k);
        for (std::size_t j = 0; j < k; ++j)
            d[j] = modN (rotation[j] - rotation[0], n);

        Steps key;
        key.reserve (k);
        if (k < 2)
            return key;
        key.push_back (d[k - 1]);
        if (packing == Packing::rahn)
            for (std::size_t j = k - 1; j-- > 1;)
                key.push_back (d[j]);
        else
            for (std::size_t j = 1; j + 1 < k; ++j)
                key.push_back (d[j]);
        return key;
    }

    Steps normalFormOf (const Steps& sorted, int n, Packing packing)
    {
        const std::size_t k = sorted.size();
        if (k == 0)
            return {};
        Steps best, bestKey;
        for (std::size_t r = 0; r < k; ++r)
        {
            Steps rot (k);
            for (std::size_t j = 0; j < k; ++j)
                rot[j] = sorted[(r + j) % k];
            auto key = packingKey (rot, n, packing);
            // Ties (symmetric sets) keep the rotation starting on the lowest step.
            if (best.empty() || key < bestKey)
            {
                best = std::move (rot);
                bestKey = std::move (key);
            }
        }
        return best;
    }

    Steps zeroBased (const Steps& form, int n)
    {
        Steps out;
        out.reserve (form.size());
        for (const int x : form)
            out.push_back (modN (x - form.front(), n));
        return out;
    }

    Steps sortedSteps (Steps s, int n)
    {
        for (auto& x : s)
            x = modN (x, n);
        std::sort (s.begin(), s.end());
        s.erase (std::unique (s.begin(), s.end()), s.end());
        return s;
    }

    Steps primeFormOf (const Steps& sorted, int n, Packing packing)
    {
        if (sorted.empty())
            return {};
        Steps inv;
        for (const int x : sorted)
            inv.push_back (-x);
        const auto a = zeroBased (normalFormOf (sorted, n, packing), n);
        const auto b = zeroBased (normalFormOf (sortedSteps (inv, n), n, packing), n);
        return packingKey (b, n, packing) < packingKey (a, n, packing) ? b : a;
    }

    Steps intervalVectorOf (const Steps& s, int n)
    {
        Steps v (static_cast<std::size_t> (n / 2), 0);
        for (std::size_t i = 0; i < s.size(); ++i)
            for (std::size_t j = i + 1; j < s.size(); ++j)
            {
                const int d = modN (s[j] - s[i], n);
                const int ic = std::min (d, n - d);
                if (ic > 0)
                    ++v[static_cast<std::size_t> (ic - 1)];
            }
        return v;
    }

    bool isSubset (const PitchClassSet& a, const PitchClassSet& b)
    {
        for (const auto pc : a.toVector())
            if (! b.contains (pc))
                return false;
        return true;
    }

    double binomial (int n, int k)
    {
        if (k < 0 || n < 0 || k > n)
            return 0.0;
        k = std::min (k, n - k);
        double r = 1.0;
        for (int i = 1; i <= k; ++i)
            r = r * (n - k + i) / i;
        return std::round (r);
    }

    int totient (int n)
    {
        int r = n;
        for (int p = 2; p * p <= n; ++p)
            if (n % p == 0)
            {
                while (n % p == 0)
                    n /= p;
                r -= r / p;
            }
        if (n > 1)
            r -= r / n;
        return r;
    }

    std::uint16_t maskOf (const Steps& s)
    {
        std::uint16_t m = 0;
        for (const int x : s)
            m = static_cast<std::uint16_t> (m | (1u << x));
        return m;
    }

    Steps stepsOfMask (std::uint16_t m)
    {
        Steps s;
        for (int k = 0; k < 12; ++k)
            if (m & (1u << k))
                s.push_back (k);
        return s;
    }

    struct ForteEntry
    {
        int cardinality = 0, index = 0;
        bool z = false;
    };

    /** Rahn prime-form mask -> Forte number, Z flags computed from the interval vectors. */
    const std::map<std::uint16_t, ForteEntry>& forteIndex()
    {
        static const auto index = []
        {
            std::map<std::uint16_t, ForteEntry> out;
            const auto& table = forteTable();
            for (std::size_t c = 0; c < table.size(); ++c)
            {
                const auto& row = table[c];
                for (std::size_t i = 0; i < row.size(); ++i)
                {
                    const auto iv = intervalVectorOf (stepsOfMask (row[i]), 12);
                    bool z = false;
                    for (std::size_t j = 0; j < row.size(); ++j)
                        if (j != i && intervalVectorOf (stepsOfMask (row[j]), 12) == iv)
                            z = true;
                    out[row[i]] = { static_cast<int> (c) + 1, static_cast<int> (i) + 1, z };
                }
            }
            return out;
        }();
        return index;
    }

    constexpr long long kCatalogueLimit = 1'000'000;

    /** Classes of one size of N-TET (prime forms, lexicographic), cached; empty if too many. */
    const std::vector<Steps>& catalogue (int n, int k)
    {
        static std::mutex mutex;
        static std::map<std::pair<int, int>, std::vector<Steps>> cache;
        const std::lock_guard lock (mutex);

        auto [it, inserted] = cache.try_emplace ({ n, k });
        if (! inserted)
            return it->second;

        auto& out = it->second;
        if (n == 12)
        {
            if (k >= 1 && k <= 12)
                for (const auto m : forteTable()[static_cast<std::size_t> (k - 1)])
                    out.push_back (stepsOfMask (m));
            return out;
        }
        if (k == 0 || k > n || binomial (n - 1, k - 1) > static_cast<double> (kCatalogueLimit))
            return out;

        std::set<Steps> classes;
        Steps current { 0 };
        std::function<void (int)> rec = [&] (int next)
        {
            if (static_cast<int> (current.size()) == k)
            {
                classes.insert (primeFormOf (current, n, Packing::rahn));
                return;
            }
            for (int x = next; x <= n - (k - static_cast<int> (current.size())); ++x)
            {
                current.push_back (x);
                rec (x + 1);
                current.pop_back();
            }
        };
        rec (1);
        out.assign (classes.begin(), classes.end());
        return out;
    }

    std::string stepText (int x, int n)
    {
        if (n == 12 && x == 10) return "t";
        if (n == 12 && x == 11) return "e";
        return std::to_string (x);
    }

    struct NamedSet
    {
        const char* name;
        std::vector<int> steps; // 12-TET example
    };

    // Usual names of 12-TET classes (examples, the class is computed). Several
    // entries of one class are joined with " / ".
    const std::vector<NamedSet>& namedSets()
    {
        static const std::vector<NamedSet> list {
            { "Cluster chromatique", { 0, 1, 2 } },
            { "Fragment par tons", { 0, 2, 4 } },
            { "Trichorde viennois", { 0, 1, 6 } },
            { "Accord quartal / sus", { 0, 2, 7 } },
            { "Triade diminuée", { 0, 3, 6 } },
            { "Accord parfait majeur / mineur", { 0, 4, 7 } },
            { "Triade augmentée", { 0, 4, 8 } },
            { "7e sans quinte / sixte italienne", { 0, 4, 10 } },
            { "7e de dominante / semi-diminuée", { 0, 4, 7, 10 } },
            { "7e mineure / 6te majeure", { 0, 3, 7, 10 } },
            { "7e majeure", { 0, 4, 7, 11 } },
            { "7e diminuée", { 0, 3, 6, 9 } },
            { "Mineur-majeur 7 / 7e majeure augmentée", { 0, 3, 7, 11 } },
            { "Sixte française", { 0, 4, 6, 10 } },
            { "7e de dominante quinte augmentée", { 0, 4, 8, 10 } },
            { "Accord add9", { 0, 2, 4, 7 } },
            { "Tétracorde quartal", { 0, 2, 5, 7 } },
            { "Tétracorde tous-intervalles", { 0, 1, 4, 6 } },
            { "Tétracorde tous-intervalles", { 0, 1, 3, 7 } },
            { "Tétracorde chromatique", { 0, 1, 2, 3 } },
            { "Gamme pentatonique", { 0, 2, 4, 7, 9 } },
            { "9e de dominante", { 0, 4, 7, 10, 2 } },
            { "9e majeure", { 0, 4, 7, 11, 2 } },
            { "Gamme par tons", { 0, 2, 4, 6, 8, 10 } },
            { "Hexatonique (augmentée)", { 0, 1, 4, 5, 8, 9 } },
            { "Hexacorde diatonique", { 0, 2, 4, 5, 7, 9 } },
            { "Accord mystique (Scriabine)", { 0, 6, 10, 4, 9, 2 } },
            { "Accord de Petrouchka", { 0, 4, 7, 6, 10, 1 } },
            { "Mode 5 de Messiaen", { 0, 1, 5, 6, 7, 11 } },
            { "Gamme diatonique", { 0, 2, 4, 5, 7, 9, 11 } },
            { "Mineur mélodique (acoustique)", { 0, 2, 3, 5, 7, 9, 11 } },
            { "Mineur / majeur harmonique", { 0, 2, 3, 5, 7, 8, 11 } },
            { "Double harmonique", { 0, 1, 4, 5, 7, 8, 11 } },
            { "Octatonique (mode 2 de Messiaen)", { 0, 1, 3, 4, 6, 7, 9, 10 } },
            { "Mode 4 de Messiaen", { 0, 1, 2, 5, 6, 7, 8, 11 } },
            { "Mode 6 de Messiaen", { 0, 2, 4, 5, 6, 8, 10, 11 } },
            { "Mode 3 de Messiaen", { 0, 2, 3, 4, 6, 7, 8, 10, 11 } },
            { "Mode 7 de Messiaen", { 0, 1, 2, 3, 5, 6, 7, 8, 9, 11 } },
            { "Agrégat chromatique", { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } },
        };
        return list;
    }

    /** French names of each class, by mask. */
    const std::map<std::uint16_t, std::vector<const char*>>& commonNames()
    {
        static const auto names = []
        {
            std::map<std::uint16_t, std::vector<const char*>> out;
            for (const auto& named : namedSets())
            {
                const auto mask = maskOf (primeFormOf (sortedSteps (named.steps, 12), 12, Packing::rahn));
                auto& classNames = out[mask];
                if (std::none_of (classNames.begin(), classNames.end(), [&named] (const char* n) { return std::string_view (n) == named.name; }))
                    classNames.push_back (named.name);
            }
            return out;
        }();
        return names;
    }
} // namespace

// ---------------------------------------------------------------------------
std::vector<int> stepsOf (const PitchClassSet& set)
{
    std::vector<int> out;
    for (const auto pc : set.toVector())
        out.push_back (pc.value());
    return out;
}

PitchClassSet makeSet (int divisions, const std::vector<int>& steps)
{
    auto s = PitchClassSet::withDivisions (divisions);
    for (const int x : steps)
        s.insert (PitchClass (x, divisions));
    return s;
}

std::vector<int> normalForm (const PitchClassSet& set, Packing packing)
{
    return normalFormOf (stepsOf (set), set.divisions(), packing);
}

std::vector<int> primeForm (const PitchClassSet& set, Packing packing)
{
    return primeFormOf (stepsOf (set), set.divisions(), packing);
}

PitchClassSet primeFormSet (const PitchClassSet& set, Packing packing)
{
    return makeSet (set.divisions(), primeForm (set, packing));
}

std::vector<int> intervalVector (const PitchClassSet& set)
{
    return intervalVectorOf (stepsOf (set), set.divisions());
}

std::string formatVector (const std::vector<int>& vector)
{
    const bool spaced = std::any_of (vector.begin(), vector.end(), [] (int v) { return v > 9; });
    std::string out = "<";
    for (std::size_t i = 0; i < vector.size(); ++i)
    {
        if (spaced && i > 0)
            out += ' ';
        out += std::to_string (vector[i]);
    }
    return out + ">";
}

std::string formatPrimeForm (const std::vector<int>& prime, int divisions)
{
    std::string out = "(";
    for (std::size_t i = 0; i < prime.size(); ++i)
    {
        if (divisions != 12 && i > 0)
            out += ' ';
        out += stepText (prime[i], divisions);
    }
    return out + ")";
}

PitchClassSet complement (const PitchClassSet& set)
{
    const int n = set.divisions();
    auto out = PitchClassSet::withDivisions (n);
    for (int x = 0; x < n; ++x)
        if (! set.contains (PitchClass (x, n)))
            out.insert (PitchClass (x, n));
    return out;
}

PitchClassSet transpose (const PitchClassSet& set, int n)
{
    return set.transposed (n);
}

PitchClassSet invert (const PitchClassSet& set, int n)
{
    return set.inverted().transposed (n);
}

// ---------------------------------------------------------------------------
int Symmetry::classSize (int divisions) const noexcept
{
    const int d = degree();
    return d == 0 ? 0 : 2 * divisions / d;
}

Symmetry symmetryOf (const PitchClassSet& set)
{
    Symmetry s;
    if (set.empty())
        return s;
    const int n = set.divisions();
    for (int k = 0; k < n; ++k)
    {
        if (transpose (set, k) == set)
            s.transpositions.push_back (k);
        if (invert (set, k) == set)
            s.inversions.push_back (k);
    }
    return s;
}

std::vector<int> transpositionCommonTones (const PitchClassSet& set)
{
    const int n = set.divisions();
    std::vector<int> out (static_cast<std::size_t> (n), 0);
    for (int k = 0; k < n; ++k)
        for (const auto pc : transpose (set, k).toVector())
            out[static_cast<std::size_t> (k)] += set.contains (pc) ? 1 : 0;
    return out;
}

std::vector<int> inversionCommonTones (const PitchClassSet& set)
{
    const int n = set.divisions();
    std::vector<int> out (static_cast<std::size_t> (n), 0);
    for (int k = 0; k < n; ++k)
        for (const auto pc : invert (set, k).toVector())
            out[static_cast<std::size_t> (k)] += set.contains (pc) ? 1 : 0;
    return out;
}

// ---------------------------------------------------------------------------
std::string Relation::label() const
{
    std::string out;
    auto add = [&out] (const std::string& s)
    {
        if (! out.empty())
            out += tr (" ou ");
        out += s;
    };
    for (const int k : tn)
        add ("T" + std::to_string (k));
    for (const int k : tni)
        add ("T" + std::to_string (k) + "I");
    if (! out.empty())
        return out;
    if (zRelated)
        return tr ("relation Z");
    if (complementary)
        return tr ("complément");
    if (complementClass)
        return tr ("classe complémentaire");
    if (subset)
        return tr ("sous-ensemble");
    if (superset)
        return tr ("sur-ensemble");
    if (abstractSubset)
        return tr ("inclus à Tn/TnI près");
    return {};
}

Relation relate (const PitchClassSet& a, const PitchClassSet& b)
{
    Relation r;
    if (a.divisions() != b.divisions())
        return r;
    const int n = a.divisions();
    for (int k = 0; k < n; ++k)
    {
        if (transpose (a, k) == b)
            r.tn.push_back (k);
        if (invert (a, k) == b)
            r.tni.push_back (k);
    }
    r.sameClass = ! r.tn.empty() || ! r.tni.empty();

    const auto av = stepsOf (a), bv = stepsOf (b);
    r.zRelated = ! r.sameClass && av.size() == bv.size() && ! av.empty()
              && intervalVectorOf (av, n) == intervalVectorOf (bv, n);

    const auto comp = complement (a);
    r.complementary = comp == b;
    r.complementClass = ! b.empty() && primeForm (comp) == primeForm (b);
    r.subset = isSubset (a, b);
    r.superset = isSubset (b, a);
    for (const auto pc : a.toVector())
        r.commonTones += b.contains (pc) ? 1 : 0;

    if (! a.empty() && av.size() <= bv.size())
        for (int k = 0; k < n && ! r.abstractSubset; ++k)
            r.abstractSubset = isSubset (transpose (a, k), b) || isSubset (invert (a, k), b);
    return r;
}

// ---------------------------------------------------------------------------
double classCount (int n, int k)
{
    n = clampDivisions (n);
    if (k < 0 || k > n)
        return 0.0;
    if (k == 0 || k == n)
        return 1.0;

    // Rotations: sum over d | gcd (n, k) of phi(d) C(n/d, k/d).
    double rotations = 0.0;
    const int g = std::gcd (n, k);
    for (int d = 1; d <= g; ++d)
        if (g % d == 0)
            rotations += totient (d) * binomial (n / d, k / d);

    // Reflections.
    double reflections = 0.0;
    if (n % 2 == 1)
        reflections = n * binomial ((n - 1) / 2, k / 2);
    else
    {
        const int h = n / 2;
        // h axes through two steps, h axes through none.
        const double through = (k % 2 == 0) ? binomial (h - 1, k / 2) + binomial (h - 1, (k - 2) / 2)
                                            : 2.0 * binomial (h - 1, (k - 1) / 2);
        const double between = (k % 2 == 0) ? binomial (h, k / 2) : 0.0;
        reflections = h * (through + between);
    }
    return std::round ((rotations + reflections) / (2.0 * n));
}

double classCount (int n)
{
    double total = 0.0;
    for (int k = 0; k <= clampDivisions (n); ++k)
        total += classCount (n, k);
    return total;
}

std::string ForteName::toString() const
{
    return std::to_string (cardinality) + "-" + (z ? "Z" : "") + std::to_string (index);
}

std::optional<ForteName> forteName (const PitchClassSet& set)
{
    if (set.divisions() != 12 || set.empty())
        return std::nullopt;
    const auto& index = forteIndex();
    const auto it = index.find (maskOf (primeForm (set)));
    if (it == index.end())
        return std::nullopt;
    return ForteName { it->second.cardinality, it->second.index, it->second.z };
}

std::optional<PitchClassSet> fromForteName (std::string_view name)
{
    std::size_t i = 0;
    auto number = [&] () -> int
    {
        int v = 0, digits = 0;
        while (i < name.size() && std::isdigit (static_cast<unsigned char> (name[i])))
        {
            v = v * 10 + (name[i++] - '0');
            ++digits;
        }
        return digits == 0 ? -1 : v;
    };
    while (i < name.size() && name[i] == ' ')
        ++i;
    const int card = number();
    if (i < name.size() && (name[i] == '-' || name[i] == '.'))
        ++i;
    if (i < name.size() && (name[i] == 'z' || name[i] == 'Z'))
        ++i;
    const int index = number();
    if (card < 1 || card > 12 || index < 1)
        return std::nullopt;
    const auto& row = forteTable()[static_cast<std::size_t> (card - 1)];
    if (index > static_cast<int> (row.size()))
        return std::nullopt;
    return makeSet (12, stepsOfMask (row[static_cast<std::size_t> (index - 1)]));
}

std::string CatalogueName::toString() const
{
    std::string out = std::to_string (cardinality) + "-" + (z ? "Z" : "");
    return out + (index > 0 ? std::to_string (index) : std::string ("?"));
}

CatalogueName catalogueName (const PitchClassSet& set)
{
    CatalogueName c;
    c.divisions = set.divisions();
    c.cardinality = set.size();
    if (set.empty())
        return c;

    if (const auto forte = forteName (set))
    {
        c.index = forte->index;
        c.z = forte->z;
        c.forte = true;
        c.classesOfSize = static_cast<int> (forteTable()[static_cast<std::size_t> (c.cardinality - 1)].size());
        return c;
    }

    const auto& list = catalogue (c.divisions, c.cardinality);
    if (! list.empty())
    {
        const auto prime = primeForm (set);
        const auto it = std::lower_bound (list.begin(), list.end(), prime);
        if (it != list.end() && *it == prime)
            c.index = static_cast<int> (it - list.begin()) + 1;
        c.classesOfSize = static_cast<int> (list.size());
    }
    c.z = ! zPartners (set, 400'000).partners.empty();
    return c;
}

std::string commonName (const PitchClassSet& set)
{
    if (set.divisions() != 12 || set.empty())
        return {};
    const auto& names = commonNames();
    const auto it = names.find (maskOf (primeForm (set)));
    std::string text;
    if (it != names.end())
        for (const char* name : it->second)
            text += (text.empty() ? "" : " / ") + std::string (tr (name));
    return text;
}

std::vector<PitchClassSet> setClasses (int divisions, int cardinality)
{
    std::vector<PitchClassSet> out;
    for (const auto& steps : catalogue (clampDivisions (divisions), cardinality))
        out.push_back (makeSet (divisions, steps));
    return out;
}

// ---------------------------------------------------------------------------
ZSearch zPartners (const PitchClassSet& set, long long budget)
{
    ZSearch result;
    const int n = set.divisions();
    const int size = set.size();
    if (size < 2 || size > n - 2)
        return result;

    // Large sets: search among the complements (same Z relation).
    const bool useComplement = 2 * size > n;
    const auto searched = useComplement ? complement (set) : set;
    const int k = searched.size();
    const auto target = intervalVector (searched);
    const auto ownPrime = primeForm (searched);

    std::set<Steps> found;
    Steps current { 0 };
    std::vector<int> counts (target.size(), 0);
    long long nodes = 0;

    std::function<void (int)> rec = [&] (int next)
    {
        if (static_cast<int> (current.size()) == k)
        {
            if (counts == target)
                if (auto prime = primeFormOf (current, n, Packing::rahn); prime != ownPrime)
                    found.insert (std::move (prime));
            return;
        }
        for (int x = next; x <= n - (k - static_cast<int> (current.size())); ++x)
        {
            if (++nodes > budget)
            {
                result.complete = false;
                return;
            }
            // Add the intervals x makes with the notes already chosen; prune on excess.
            bool ok = true;
            std::size_t added = 0;
            for (; added < current.size(); ++added)
            {
                const int d = x - current[added];
                const auto ic = static_cast<std::size_t> (std::min (d, n - d) - 1);
                if (++counts[ic] > target[ic])
                {
                    ok = false;
                    ++added;
                    break;
                }
            }
            if (ok)
            {
                current.push_back (x);
                rec (x + 1);
                current.pop_back();
            }
            for (std::size_t j = 0; j < added; ++j)
            {
                const int d = x - current[j];
                --counts[static_cast<std::size_t> (std::min (d, n - d) - 1)];
            }
            if (! result.complete)
                return;
        }
    };
    rec (1);

    for (const auto& prime : found)
    {
        auto partner = makeSet (n, prime);
        result.partners.push_back (useComplement ? primeFormSet (complement (partner)) : partner);
    }
    return result;
}

// ---------------------------------------------------------------------------
std::vector<SubsetClass> subsetClasses (const PitchClassSet& set, int size, int maxSubsets)
{
    const auto steps = stepsOf (set);
    const int n = set.divisions();
    const int total = static_cast<int> (steps.size());
    if (size < 1 || size > total || binomial (total, size) > maxSubsets)
        return {};

    std::map<Steps, int> counts;
    Steps current;
    std::function<void (int)> rec = [&] (int from)
    {
        if (static_cast<int> (current.size()) == size)
        {
            ++counts[primeFormOf (current, n, Packing::rahn)];
            return;
        }
        for (int i = from; i <= total - (size - static_cast<int> (current.size())); ++i)
        {
            current.push_back (steps[static_cast<std::size_t> (i)]);
            rec (i + 1);
            current.pop_back();
        }
    };
    rec (0);

    std::vector<std::pair<SubsetClass, int>> ranked; // (class, catalogue rank)
    for (const auto& [prime, count] : counts)
    {
        auto s = makeSet (n, prime);
        const auto name = catalogueName (s);
        ranked.push_back ({ { s, count }, name.index > 0 ? name.index : 1'000'000 });
    }
    std::stable_sort (ranked.begin(), ranked.end(), [] (const auto& x, const auto& y)
    {
        if (x.first.count != y.first.count)
            return x.first.count > y.first.count;
        return x.second < y.second;
    });

    std::vector<SubsetClass> out;
    for (auto& r : ranked)
        out.push_back (r.first);
    return out;
}

// ---------------------------------------------------------------------------
std::vector<std::complex<double>> fourier (const PitchClassSet& set)
{
    const int n = set.divisions();
    const auto steps = stepsOf (set);
    std::vector<std::complex<double>> out;
    for (int k = 0; k <= n / 2; ++k)
    {
        std::complex<double> sum;
        for (const int x : steps)
            sum += std::polar (1.0, -2.0 * std::numbers::pi * k * x / n);
        out.push_back (sum);
    }
    return out;
}

std::vector<double> fourierMagnitudes (const PitchClassSet& set)
{
    const auto f = fourier (set);
    std::vector<double> out;
    for (std::size_t k = 1; k < f.size(); ++k)
        out.push_back (std::abs (f[k]));
    return out;
}

double maxFourierMagnitude (int n, int size, int k)
{
    n = clampDivisions (n);
    if (size <= 0 || k <= 0)
        return 0.0;
    // The notes land on the d = n / g roots of unity, g steps on each: the
    // best set fills a run of consecutive roots.
    const int g = std::gcd (n, k);
    const int d = n / g;
    size = std::min (size, n);
    const int full = size / g, part = size % g;
    double best = 0.0;
    std::complex<double> sum;
    for (int j = 0; j < full; ++j)
        sum += std::polar (static_cast<double> (g), 2.0 * std::numbers::pi * j / d);
    if (part > 0)
        sum += std::polar (static_cast<double> (part), 2.0 * std::numbers::pi * full / d);
    best = std::abs (sum);
    return std::max (best, 1e-9);
}

std::string fourierQuality (int divisions, int k)
{
    if (divisions != 12)
        return {};
    switch (k)
    {
        case 1: return tr ("chromatique");
        case 2: return tr ("dyadique (tritons)");
        case 3: return tr ("hexatonique (augmentée)");
        case 4: return tr ("octatonique (diminuée)");
        case 5: return tr ("diatonique (quintes)");
        case 6: return tr ("par tons");
        default: return {};
    }
}

// ---------------------------------------------------------------------------
SetDescription describe (const PitchClassSet& set)
{
    SetDescription d;
    d.set = set;
    d.normalForm = normalForm (set);
    d.primeForm = primeForm (set);
    d.forteOrderPrimeForm = primeForm (set, Packing::forte);
    d.intervalVector = intervalVector (set);
    d.name = catalogueName (set);
    d.commonName = commonName (set);
    d.symmetry = symmetryOf (set);
    return d;
}

std::vector<ProgressionStep> analyseSteps (const std::vector<PitchClassSet>& chords)
{
    std::vector<ProgressionStep> out;
    for (std::size_t i = 1; i < chords.size(); ++i)
    {
        ProgressionStep step;
        step.relation = relate (chords[i - 1], chords[i]);
        step.moved = chords[i].size() - step.relation.commonTones;
        out.push_back (std::move (step));
    }
    return out;
}

} // namespace mbox::theory::sets
