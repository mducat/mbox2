#include "mbox/theory/JustIntonation.h"
#include "mbox/i18n/Translation.h"

#include "mbox/theory/NoteNaming.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <numeric>
#include <stdexcept>

namespace mbox::theory::ji
{

namespace
{
    const std::array<double, 5> kLog2Primes { std::log2 (3.0), std::log2 (5.0), std::log2 (7.0), std::log2 (11.0),
                                              std::log2 (13.0) };

    int limitIndex (int primeLimit) noexcept
    {
        // Number of lattice axes used by a prime limit (3 -> 1 axis, 5 -> 2...).
        int count = 0;
        for (const int p : kLatticePrimes)
            if (p <= primeLimit)
                ++count;
        return count;
    }

    std::int64_t ipow (std::int64_t base, int exponent)
    {
        std::int64_t r = 1;
        for (int i = 0; i < exponent; ++i)
            r *= base;
        return r;
    }

    /** Prime factorisation (factor, exponent) of a positive integer. */
    std::vector<std::pair<std::int64_t, int>> factorise (std::int64_t n)
    {
        std::vector<std::pair<std::int64_t, int>> out;
        for (std::int64_t p = 2; p * p <= n; ++p)
        {
            int e = 0;
            while (n % p == 0)
            {
                n /= p;
                ++e;
            }
            if (e > 0)
                out.push_back ({ p, e });
        }
        if (n > 1)
            out.push_back ({ n, 1 });
        return out;
    }

    /** Overflow-checked lcm; nullopt above `cap`. */
    std::optional<std::int64_t> lcm (std::int64_t a, std::int64_t b, std::int64_t cap = 1'000'000'000'000LL)
    {
        const auto g = std::gcd (a, b);
        const auto q = a / g;
        if (q != 0 && b > cap / q)
            return std::nullopt;
        return q * b;
    }

    std::string joinNumbers (const std::vector<std::int64_t>& v, const char* sep, const char* prefix = "")
    {
        std::string s;
        for (std::size_t i = 0; i < v.size(); ++i)
        {
            if (i > 0)
                s += sep;
            s += prefix + std::to_string (v[i]);
        }
        return s;
    }

    struct CatalogueEntry
    {
        std::int64_t num, den;
        int limit;
        const char* name;
    };

    // Usual just intervals. limit 3 = Pythagorean (only listed for the 3-limit),
    // shared = also in larger limits.
    const std::vector<CatalogueEntry>& catalogue()
    {
        static const std::vector<CatalogueEntry> list {
            // Pythagorean (3-limit)
            { 256, 243, 3, "Limma pythagoricien" },
            { 9, 8, 3, "Ton (seconde majeure)" },
            { 32, 27, 3, "Tierce mineure pythagoricienne" },
            { 81, 64, 3, "Tierce majeure pythagoricienne (ditonique)" },
            { 4, 3, 3, "Quarte juste" },
            { 729, 512, 3, "Triton pythagoricien" },
            { 3, 2, 3, "Quinte juste" },
            { 128, 81, 3, "Sixte mineure pythagoricienne" },
            { 27, 16, 3, "Sixte majeure pythagoricienne" },
            { 16, 9, 3, "Septième mineure pythagoricienne" },
            { 243, 128, 3, "Septième majeure pythagoricienne" },
            // 5-limit
            { 25, 24, 5, "Demi-ton chromatique juste" },
            { 16, 15, 5, "Demi-ton diatonique juste" },
            { 10, 9, 5, "Ton mineur" },
            { 6, 5, 5, "Tierce mineure juste" },
            { 5, 4, 5, "Tierce majeure juste" },
            { 45, 32, 5, "Quarte augmentée (triton juste)" },
            { 8, 5, 5, "Sixte mineure juste" },
            { 5, 3, 5, "Sixte majeure juste" },
            { 9, 5, 5, "Septième mineure (grande)" },
            { 15, 8, 5, "Septième majeure juste" },
            // 7-limit
            { 21, 20, 7, "Demi-ton septimal" },
            { 8, 7, 7, "Seconde majeure septimale" },
            { 7, 6, 7, "Tierce mineure septimale" },
            { 9, 7, 7, "Tierce majeure septimale" },
            { 7, 5, 7, "Triton septimal" },
            { 10, 7, 7, "Grand triton septimal" },
            { 14, 9, 7, "Sixte mineure septimale" },
            { 12, 7, 7, "Sixte majeure septimale" },
            { 7, 4, 7, "Septième harmonique" },
            // 11-limit
            { 12, 11, 11, "Petite seconde neutre" },
            { 11, 10, 11, "Grande seconde neutre" },
            { 11, 9, 11, "Tierce neutre" },
            { 11, 8, 11, "Quarte non décimale (11e harmonique)" },
            { 16, 11, 11, "Quinte non décimale" },
            { 18, 11, 11, "Sixte neutre" },
            { 11, 6, 11, "Septième neutre" },
            // 13-limit
            { 14, 13, 13, "Seconde tridécimale" },
            { 13, 12, 13, "Seconde neutre tridécimale" },
            { 16, 13, 13, "Tierce neutre tridécimale" },
            { 13, 10, 13, "Quarte tridécimale" },
            { 13, 8, 13, "Sixte tridécimale (13e harmonique)" },
            { 13, 7, 13, "Septième tridécimale" },
        };
        return list;
    }

    struct CommaEntry
    {
        std::int64_t num, den;
        int limit;
        const char* name;
        const char* meaning;
    };

    const std::vector<CommaEntry>& commaCatalogue()
    {
        static const std::vector<CommaEntry> list {
            { 531441, 524288, 3, "Comma pythagoricien", "12 quintes = 7 octaves : le cercle des quintes se referme" },
            { 81, 80, 5, "Comma syntonique", "4 quintes = 1 tierce majeure + 2 octaves : tempérament mésotonique" },
            { 128, 125, 5, "Diésis enharmonique", "3 tierces majeures = 1 octave (accord augmenté symétrique)" },
            { 648, 625, 5, "Grande diésis", "4 tierces mineures = 1 octave (septième diminuée symétrique)" },
            { 2048, 2025, 5, "Diaschisma", "4 quintes + 2 tierces majeures = 3 octaves" },
            { 32805, 32768, 5, "Schisma", "8 quintes descendantes = 1 tierce majeure : schismatique" },
            { 15625, 15552, 5, "Kleisma", "6 tierces mineures = 1 quinte + 1 octave" },
            { 3125, 3072, 5, "Comma magique", "5 tierces majeures = 1 quinte + 1 octave" },
            { 250, 243, 5, "Comma porc-épic", "3 tons mineurs (10/9) = 1 quarte" },
            { 64, 63, 7, "Comma septimal (d'Archytas)", "7/4 = 16/9 : la septième harmonique devient la septième mineure" },
            { 36, 35, 7, "Diésis septimale", "7/6 = 6/5 : les tierces mineures septimale et juste se confondent" },
            { 50, 49, 7, "Jubilisma", "2 tritons septimaux (7/5) = 1 octave" },
            { 126, 125, 7, "Comma de Starling", "3 tierces majeures = 7/4 + 1 ton (63/32)" },
            { 225, 224, 7, "Comma de Marvel", "2 tierces majeures (25/16) = 1 sixte mineure septimale (14/9)" },
            { 1029, 1024, 7, "Gamelisma", "3 secondes septimales (8/7) = 1 quinte" },
            { 245, 243, 7, "Sensamagisma", "" },
            { 4375, 4374, 7, "Ragisma", "" },
            { 33, 32, 11, "Diésis non décimale", "11/8 = 4/3 : la 11e harmonique devient la quarte" },
            { 243, 242, 11, "Rastma", "2 tierces neutres (11/9) = 1 quinte" },
            { 100, 99, 11, "Ptolémisma", "10/9 = 11/10 : ton mineur et seconde neutre se confondent" },
            { 121, 120, 11, "Biyatisma", "11/10 = 12/11 : les deux secondes neutres se confondent" },
            { 99, 98, 11, "Mothwellsma", "" },
            { 385, 384, 11, "Keenanisma", "" },
            { 441, 440, 11, "Werckisma", "" },
            { 540, 539, 11, "Swetisma", "" },
            { 65, 64, 13, "Diésis tridécimale", "13/8 = 8/5 : la 13e harmonique devient la sixte mineure" },
            { 105, 104, 13, "Animisma", "" },
            { 144, 143, 13, "Grossma", "" },
            { 169, 168, 13, "Dhanvantarisma", "" },
            { 676, 675, 13, "Parizeksma", "" },
        };
        return list;
    }

    /** Every lattice point of a limit within the search box, with its octave-free cents. */
    struct BoxPoint
    {
        LatticePoint p;
        double cents; // in [0, 1200)
        double height;
    };

    const std::vector<BoxPoint>& searchBox (int primeLimit)
    {
        static std::array<std::vector<BoxPoint>, 6> cache;
        const int axes = limitIndex (primeLimit);
        auto& box = cache[static_cast<std::size_t> (axes)];
        if (! box.empty() || axes == 0)
            return box;

        const std::array<int, 5> bound { 6, 3, 2, 1, 1 };
        LatticePoint p;
        std::function<void (int)> walk = [&] (int axis)
        {
            if (axis == axes)
            {
                double c = 0.0;
                for (std::size_t i = 0; i < 5; ++i)
                    c += p.e[i] * kLog2Primes[i];
                c = 1200.0 * (c - std::floor (c));
                if (c >= 1200.0 - 1e-9)
                    c = 0.0;
                box.push_back ({ p, c, p.height() });
                return;
            }
            const auto a = static_cast<std::size_t> (axis);
            for (int e = -bound[a]; e <= bound[a]; ++e)
            {
                p.e[a] = e;
                walk (axis + 1);
            }
            p.e[a] = 0;
        };
        walk (0);
        return box;
    }

    /** Signed distance between two octave-free cents values, in (-600, 600]. */
    double wrapped (double cents) noexcept
    {
        double d = std::fmod (cents, 1200.0);
        if (d <= -600.0)
            d += 1200.0;
        else if (d > 600.0)
            d -= 1200.0;
        return d;
    }

    double pointCents (const LatticePoint& p) noexcept
    {
        double c = 0.0;
        for (std::size_t i = 0; i < 5; ++i)
            c += p.e[i] * kLog2Primes[i];
        return 1200.0 * c;
    }

    double toleranceFor (const Tuning& t) noexcept
    {
        const double step = t.periodCents() / std::max (1, t.divisions());
        return std::max (25.0, std::min (0.5 * step + 10.0, 60.0));
    }
} // namespace

//==============================================================================
Ratio Ratio::make (std::int64_t n, std::int64_t d)
{
    if (n <= 0 || d <= 0)
        throw std::invalid_argument (tr ("Ratio::make: positive terms expected"));
    const auto g = std::gcd (n, d);
    return { n / g, d / g };
}

double Ratio::cents() const noexcept
{
    return 1200.0 * std::log2 (value());
}

Ratio Ratio::octaveReduced() const
{
    auto n = num;
    auto d = den;
    while (n >= 2 * d)
    {
        if (n % 2 == 0)
            n /= 2;
        else
            d *= 2;
    }
    while (n < d)
    {
        if (d % 2 == 0)
            d /= 2;
        else
            n *= 2;
    }
    return make (n, d);
}

int Ratio::primeLimit() const noexcept
{
    std::int64_t largest = 1;
    for (const auto v : { num, den })
        for (const auto& [p, e] : factorise (v))
            largest = std::max (largest, p);
    return static_cast<int> (std::min<std::int64_t> (largest, std::numeric_limits<int>::max()));
}

std::int64_t Ratio::oddLimit() const noexcept
{
    auto n = num;
    auto d = den;
    while (n % 2 == 0)
        n /= 2;
    while (d % 2 == 0)
        d /= 2;
    return std::max (n, d);
}

double Ratio::tenneyHeight() const noexcept
{
    return std::log2 (static_cast<double> (num)) + std::log2 (static_cast<double> (den));
}

std::string Ratio::toString() const
{
    return std::to_string (num) + "/" + std::to_string (den);
}

Ratio operator* (Ratio a, Ratio b)
{
    const auto g1 = std::gcd (a.num, b.den);
    const auto g2 = std::gcd (b.num, a.den);
    return Ratio::make ((a.num / g1) * (b.num / g2), (a.den / g2) * (b.den / g1));
}

Ratio operator/ (Ratio a, Ratio b)
{
    return a * Ratio { b.den, b.num };
}

//==============================================================================
Ratio LatticePoint::ratio() const
{
    std::int64_t n = 1, d = 1;
    for (std::size_t i = 0; i < 5; ++i)
    {
        if (e[i] > 0)
            n *= ipow (kLatticePrimes[i], e[i]);
        else if (e[i] < 0)
            d *= ipow (kLatticePrimes[i], -e[i]);
    }
    return Ratio::make (n, d).octaveReduced();
}

int LatticePoint::primeLimit() const noexcept
{
    int limit = 1;
    for (std::size_t i = 0; i < 5; ++i)
        if (e[i] != 0)
            limit = kLatticePrimes[i];
    return limit;
}

double LatticePoint::height() const noexcept
{
    double h = 0.0;
    for (std::size_t i = 0; i < 5; ++i)
        h += std::abs (e[i]) * kLog2Primes[i];
    return h;
}

LatticePoint operator+ (LatticePoint a, const LatticePoint& b) noexcept
{
    for (std::size_t i = 0; i < 5; ++i)
        a.e[i] += b.e[i];
    return a;
}

LatticePoint operator- (LatticePoint a, const LatticePoint& b) noexcept
{
    for (std::size_t i = 0; i < 5; ++i)
        a.e[i] -= b.e[i];
    return a;
}

std::optional<LatticePoint> latticeOf (Ratio r)
{
    LatticePoint p;
    for (const auto& [sign, value] : { std::pair { 1, r.num }, std::pair { -1, r.den } })
    {
        for (const auto& [prime, e] : factorise (value))
        {
            if (prime == 2)
                continue;
            const auto it = std::find (kLatticePrimes.begin(), kLatticePrimes.end(), static_cast<int> (prime));
            if (it == kLatticePrimes.end() || prime > 13)
                return std::nullopt;
            p.e[static_cast<std::size_t> (it - kLatticePrimes.begin())] += sign * e;
        }
    }
    return p;
}

std::string spell (const LatticePoint& p, int tonicFifths)
{
    // Each prime's place on the chain of fifths (5/4 ~ 81/64, 7/4 ~ 16/9,
    // 11/8 ~ 4/3, 13/8 ~ 128/81) and the comma marks for the difference.
    const int fifths = tonicFifths + p.e[0] + 4 * p.e[1] - 2 * p.e[2] - p.e[3] - 4 * p.e[4];
    const int letter = ((4 * fifths) % 7 + 7) % 7;
    const int alter = static_cast<int> (std::floor ((fifths + 1) / 7.0));

    std::string s = letterName (letter);
    if (alter == 2)
        s += "x";
    else if (alter > 0)
        s += std::string (static_cast<std::size_t> (alter), '#');
    else if (alter < 0)
        s += std::string (static_cast<std::size_t> (-alter), 'b');

    auto repeat = [&s] (int count, const char* up, const char* down)
    {
        for (int i = 0; i < std::abs (count); ++i)
            s += count > 0 ? up : down;
    };
    repeat (p.e[1], "\xe2\x81\xbb", "\xe2\x81\xba");                 // ⁻ / ⁺
    repeat (p.e[2], "\xe2\x81\xb7", "\xe2\x82\x87");                 // ⁷ / ₇
    repeat (p.e[3], "\xc2\xb9\xc2\xb9", "\xe2\x82\x81\xe2\x82\x81"); // ¹¹ / ₁₁
    repeat (p.e[4], "\xc2\xb9\xc2\xb3", "\xe2\x82\x81\xe2\x82\x83"); // ¹³ / ₁₃
    return s;
}

//==============================================================================
std::vector<JustInterval> justIntervals (int primeLimit)
{
    std::vector<JustInterval> out;
    out.push_back ({ Ratio { 1, 1 }, tr ("Unisson") });
    for (const auto& c : catalogue())
    {
        const Ratio r = Ratio::make (c.num, c.den);
        bool keep = false;
        if (primeLimit <= 3)
            keep = c.limit == 3;
        else if (c.limit == 3) // larger limits keep only the simple Pythagorean intervals
            keep = r == Ratio { 9, 8 } || r == Ratio { 4, 3 } || r == Ratio { 3, 2 } || r == Ratio { 16, 9 };
        else
            keep = c.limit <= primeLimit;
        if (keep)
            out.push_back ({ r, c.name });
    }
    out.push_back ({ Ratio { 2, 1 }, tr ("Octave") });
    std::stable_sort (out.begin(), out.end(), [] (const auto& a, const auto& b) { return a.ratio.cents() < b.ratio.cents(); });
    return out;
}

std::string intervalName (Ratio r)
{
    if (r == Ratio { 1, 1 })
        return tr ("Unisson");
    if (r == Ratio { 2, 1 })
        return tr ("Octave");
    for (const auto& c : catalogue())
        if (Ratio::make (c.num, c.den) == r)
            return c.name;
    return {};
}

//==============================================================================
Approximation approximate (const Tuning& tuning, const JustInterval& interval)
{
    Approximation a;
    a.interval = interval;
    a.justCents = interval.ratio.cents();
    a.steps = tuning.stepsFromCents (a.justCents);
    a.temperedCents = tuning.intervalCents (a.steps);
    a.errorCents = a.temperedCents - a.justCents;
    const double step = tuning.periodCents() / std::max (1, tuning.divisions());
    a.relativeError = std::abs (a.errorCents) / step;
    return a;
}

std::vector<Comma> commas (int primeLimit)
{
    std::vector<Comma> out;
    for (const auto& c : commaCatalogue())
        if (c.limit <= primeLimit)
            out.push_back ({ Ratio::make (c.num, c.den), c.name, c.meaning });
    return out;
}

int patentSteps (int divisions, Ratio r)
{
    auto steps = [divisions] (std::int64_t prime) { return static_cast<int> (std::lround (divisions * std::log2 (static_cast<double> (prime)))); };
    int total = 0;
    for (const auto& [p, e] : factorise (r.num))
        total += e * steps (p);
    for (const auto& [p, e] : factorise (r.den))
        total -= e * steps (p);
    return total;
}

int consistencyLimit (int divisions, int maxOddLimit)
{
    auto best = [divisions] (double ratio) { return static_cast<int> (std::lround (divisions * std::log2 (ratio))); };
    int consistent = 1;
    for (int q = 3; q <= maxOddLimit; q += 2)
    {
        // Only the triples involving q are new.
        for (int a = 1; a <= q; a += 2)
            for (int b = 1; b <= q; b += 2)
            {
                const int c = q;
                for (const auto& [x, y, z] : { std::tuple { a, b, c }, std::tuple { a, c, b }, std::tuple { c, a, b } })
                    if (best (static_cast<double> (x) / z) != best (static_cast<double> (x) / y) + best (static_cast<double> (y) / z))
                        return consistent;
            }
        consistent = q;
    }
    return consistent;
}

//==============================================================================
const Approximation* TemperamentReport::best() const noexcept
{
    const Approximation* b = nullptr;
    for (const auto& a : intervals)
        if (a.justCents > 0.5 && a.justCents < 1199.5 && (b == nullptr || std::abs (a.errorCents) < std::abs (b->errorCents)))
            b = &a;
    return b;
}

const Approximation* TemperamentReport::worst() const noexcept
{
    const Approximation* w = nullptr;
    for (const auto& a : intervals)
        if (w == nullptr || std::abs (a.errorCents) > std::abs (w->errorCents))
            w = &a;
    return w;
}

TemperamentReport compareTemperament (const Tuning& tuning, int primeLimit)
{
    TemperamentReport r;
    r.name = tuning.name();
    r.divisions = tuning.divisions();
    r.equal = tuning.isEqual();
    r.stepCents = tuning.periodCents() / std::max (1, tuning.divisions());
    r.primeLimit = primeLimit;

    double sum = 0.0, sumSq = 0.0, sumRel = 0.0;
    int count = 0;
    for (const auto& interval : justIntervals (primeLimit))
    {
        if (interval.ratio == Ratio { 1, 1 } || interval.ratio == Ratio { 2, 1 })
            continue;
        auto a = approximate (tuning, interval);
        const double e = std::abs (a.errorCents);
        sum += e;
        sumSq += e * e;
        sumRel += a.relativeError;
        r.maxError = std::max (r.maxError, e);
        ++count;
        r.intervals.push_back (std::move (a));
    }
    if (count > 0)
    {
        r.meanError = sum / count;
        r.rmsError = std::sqrt (sumSq / count);
        r.meanRelativeError = sumRel / count;
    }

    if (r.equal && std::abs (tuning.periodCents() - 1200.0) < 1e-6)
    {
        r.consistency = consistencyLimit (r.divisions);
        for (const auto& c : commas (primeLimit))
            if (patentSteps (r.divisions, c.ratio) == 0)
                r.temperedCommas.push_back (c);
    }
    return r;
}

std::vector<double> meanErrorByDivisions (int primeLimit, int minN, int maxN)
{
    std::vector<double> out;
    for (int n = std::max (1, minN); n <= maxN; ++n)
        out.push_back (compareTemperament (Tuning::equal (n), primeLimit).meanError);
    return out;
}

std::vector<int> notableDivisions (int primeLimit, int minN, int maxN, double threshold)
{
    std::vector<int> out;
    for (int n = std::max (1, minN); n <= maxN; ++n)
        if (compareTemperament (Tuning::equal (n), primeLimit).meanRelativeError <= threshold)
            out.push_back (n);
    return out;
}

//==============================================================================
std::vector<LatticePoint> candidatesFor (double cents, int primeLimit, double toleranceCents, std::size_t maxCount)
{
    struct Scored
    {
        LatticePoint p;
        double cost;
    };
    std::vector<Scored> scored;
    for (const auto& b : searchBox (primeLimit))
    {
        const double err = std::abs (wrapped (b.cents - cents));
        if (err <= toleranceCents)
            scored.push_back ({ b.p, b.height + err / 10.0 });
    }
    std::sort (scored.begin(), scored.end(), [] (const auto& a, const auto& b) { return a.cost < b.cost; });
    std::vector<LatticePoint> out;
    for (std::size_t i = 0; i < scored.size() && i < maxCount; ++i)
        out.push_back (scored[i].p);
    return out;
}

JustChord interpretChord (const Tuning& tuning, const std::vector<int>& inputNotes, int primeLimit, int rootNote)
{
    JustChord chord;
    if (inputNotes.empty())
        return chord;

    auto notes = inputNotes;
    std::sort (notes.begin(), notes.end());
    notes.erase (std::unique (notes.begin(), notes.end()), notes.end());
    chord.rootNote = rootNote >= 0 ? rootNote : notes.front();

    const double rootCents = tuning.centsFromMiddleC (chord.rootNote);
    const double tolerance = toleranceFor (tuning);
    const auto rootClass = tuning.pitchClassOf (chord.rootNote).value();

    // Distinct pitch classes other than the root's: they share a lattice point.
    std::vector<int> classes;
    std::vector<double> classCents; // octave-free cents above the root
    for (const int note : notes)
    {
        const int pc = tuning.pitchClassOf (note).value();
        if (pc == rootClass || std::find (classes.begin(), classes.end(), pc) != classes.end())
            continue;
        classes.push_back (pc);
        double c = std::fmod (tuning.centsFromMiddleC (note) - rootCents, 1200.0);
        if (c < 0.0)
            c += 1200.0;
        classCents.push_back (c);
    }

    const std::size_t k = classes.size();
    const std::size_t perClass = k <= 4 ? 6 : k == 5 ? 5 : k == 6 ? 4 : 3;
    std::vector<std::vector<LatticePoint>> options (k);
    std::vector<std::vector<double>> optionErrors (k);
    for (std::size_t i = 0; i < k; ++i)
    {
        options[i] = candidatesFor (classCents[i], primeLimit, tolerance, perClass);
        if (options[i].empty()) // nothing in tolerance: widen
            options[i] = candidatesFor (classCents[i], primeLimit, 600.0, 1);
        for (const auto& p : options[i])
            optionErrors[i].push_back (std::abs (wrapped (pointCents (p) - classCents[i])));
    }

    // Exhaustive search with pruning: pairwise lattice distances + errors.
    const double errorWeight = 0.1 * std::max (1.0, static_cast<double> (k) / 2.0);
    std::vector<LatticePoint> chosen (k), best (k);
    double bestCost = std::numeric_limits<double>::max();
    std::function<void (std::size_t, double)> search = [&] (std::size_t i, double cost)
    {
        if (cost >= bestCost)
            return;
        if (i == k)
        {
            // Harmonic-series complexity: largest odd harmonic of the chord read
            // as harmonics (4:5:6:7 -> 7) or as subharmonics, whichever is simpler.
            std::array<int, 5> lo {}, hi {};
            for (const auto& p : chosen)
                for (std::size_t a = 0; a < 5; ++a)
                {
                    lo[a] = std::min (lo[a], p.e[a]);
                    hi[a] = std::max (hi[a], p.e[a]);
                }
            double otonal = 0.0, utonal = 0.0;
            for (std::size_t c = 0; c <= k; ++c)
            {
                const LatticePoint p = c < k ? chosen[c] : LatticePoint {};
                double o = 0.0, u = 0.0;
                for (std::size_t a = 0; a < 5; ++a)
                {
                    o += (p.e[a] - lo[a]) * kLog2Primes[a];
                    u += (hi[a] - p.e[a]) * kLog2Primes[a];
                }
                otonal = std::max (otonal, o);
                utonal = std::max (utonal, u);
            }
            cost += 2.0 * std::min (otonal, utonal);
            if (cost >= bestCost)
                return;
            bestCost = cost;
            best = chosen;
            return;
        }
        for (std::size_t o = 0; o < options[i].size(); ++o)
        {
            const auto& p = options[i][o];
            if (std::find (chosen.begin(), chosen.begin() + static_cast<std::ptrdiff_t> (i), p) != chosen.begin() + static_cast<std::ptrdiff_t> (i))
                continue; // two classes on one point
            double add = p.height() + errorWeight * optionErrors[i][o]; // distance to the root
            for (std::size_t j = 0; j < i; ++j)
                add += (p - chosen[j]).height();
            chosen[i] = p;
            search (i + 1, cost + add);
        }
    };
    search (0, 0.0);
    if (bestCost == std::numeric_limits<double>::max())
        best = std::vector<LatticePoint> (k); // cannot happen with the widened fallback
    chord.complexity = bestCost == std::numeric_limits<double>::max() ? 0.0 : bestCost;

    // Notes with their octaves.
    for (const int note : notes)
    {
        JustNote jn;
        jn.note = note;
        const int pc = tuning.pitchClassOf (note).value();
        const auto it = std::find (classes.begin(), classes.end(), pc);
        if (it != classes.end())
            jn.point = best[static_cast<std::size_t> (it - classes.begin())];
        jn.temperedCents = tuning.centsFromMiddleC (note) - rootCents;

        auto base = jn.point.ratio(); // [1, 2)
        const double baseCents = base.cents();
        const int octaves = static_cast<int> (std::lround ((jn.temperedCents - baseCents) / 1200.0));
        Ratio r = base;
        if (octaves > 0)
            r = r * Ratio { ipow (2, std::min (octaves, 40)), 1 };
        else if (octaves < 0)
            r = r / Ratio { ipow (2, std::min (-octaves, 40)), 1 };
        jn.ratio = r;
        jn.justCents = r.cents();
        jn.errorCents = jn.temperedCents - jn.justCents;
        chord.maxError = std::max (chord.maxError, std::abs (jn.errorCents));
        chord.primeLimit = std::max (chord.primeLimit, jn.point.primeLimit());
        chord.notes.push_back (jn);
    }

    // Harmonic (otonal) and subharmonic (utonal) readings.
    {
        const Ratio low = chord.notes.front().ratio;
        std::int64_t common = 1;
        bool ok = true;
        std::vector<Ratio> rel;
        for (const auto& jn : chord.notes)
        {
            rel.push_back (jn.ratio / low);
            if (auto l = lcm (common, rel.back().den))
                common = *l;
            else
                ok = false;
        }
        if (ok)
        {
            std::int64_t g = 0;
            for (const auto& r : rel)
            {
                const auto h = r.num * (common / r.den);
                chord.harmonics.push_back (h);
                g = std::gcd (g, h);
            }
            for (auto& h : chord.harmonics)
                h /= std::max<std::int64_t> (1, g);

            std::int64_t top = 1;
            for (const auto h : chord.harmonics)
                if (auto l = lcm (top, h))
                    top = *l;
                else
                    ok = false;
            if (ok)
                for (const auto h : chord.harmonics)
                    chord.subharmonics.push_back (top / h);
        }
        if (! chord.harmonics.empty())
            chord.ratios = joinNumbers (chord.harmonics, ":");
        if (! chord.subharmonics.empty())
            chord.utonalRatios = joinNumbers (chord.subharmonics, " : ", "1/");
        if (! chord.harmonics.empty() && ! chord.subharmonics.empty())
            chord.otonal = *std::max_element (chord.harmonics.begin(), chord.harmonics.end())
                        <= *std::max_element (chord.subharmonics.begin(), chord.subharmonics.end());
        else
            chord.otonal = ! chord.harmonics.empty();
    }
    return chord;
}

std::vector<DriftStep> progressionDrift (const Tuning& tuning, const std::vector<std::vector<int>>& chords,
                                         const std::vector<int>& roots, int primeLimit)
{
    std::vector<DriftStep> out;
    const double tolerance = toleranceFor (tuning);
    std::vector<LatticePoint> previousPoints;
    double firstRootCents = 0.0;

    for (std::size_t i = 0; i < chords.size(); ++i)
    {
        if (chords[i].empty())
            continue;
        DriftStep step;
        const int root = i < roots.size() && roots[i] >= 0 ? roots[i] : *std::min_element (chords[i].begin(), chords[i].end());
        step.chord = interpretChord (tuning, chords[i], primeLimit, root);
        const double rootCents = tuning.centsFromMiddleC (root);

        std::vector<LatticePoint> relative;
        for (const auto& jn : step.chord.notes)
            if (std::find (relative.begin(), relative.end(), jn.point) == relative.end())
                relative.push_back (jn.point);
        if (std::find (relative.begin(), relative.end(), LatticePoint {}) == relative.end())
            relative.push_back (LatticePoint {}); // the root, even when not played

        if (out.empty())
        {
            firstRootCents = rootCents;
            step.root = {};
            step.justRootCents = 0.0;
        }
        else
        {
            const auto& prev = out.back();
            const double move = rootCents - tuning.centsFromMiddleC (prev.chord.rootNote);
            auto options = candidatesFor (move, primeLimit, tolerance, 8);
            if (options.empty())
                options = candidatesFor (move, primeLimit, 600.0, 1);

            int bestCommon = -1;
            double bestHeight = 0.0;
            LatticePoint bestMove;
            for (const auto& m : options)
            {
                const auto pos = prev.root + m;
                int common = 0;
                for (const auto& r : relative)
                    if (std::find (previousPoints.begin(), previousPoints.end(), pos + r) != previousPoints.end())
                        ++common;
                const double h = m.height();
                if (common > bestCommon || (common == bestCommon && h < bestHeight))
                {
                    bestCommon = common;
                    bestHeight = h;
                    bestMove = m;
                }
            }
            step.root = prev.root + bestMove;
            step.commonTones = std::max (0, bestCommon);
            const double moveJust = pointCents (bestMove);
            const double octaves = std::round ((move - moveJust) / 1200.0);
            step.justRootCents = prev.justRootCents + moveJust + 1200.0 * octaves;
        }
        step.temperedRootCents = rootCents - firstRootCents;
        step.driftCents = step.justRootCents - step.temperedRootCents;

        previousPoints.clear();
        for (const auto& r : relative)
            previousPoints.push_back (step.root + r);
        out.push_back (std::move (step));
    }
    return out;
}

} // namespace mbox::theory::ji
