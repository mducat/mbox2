#pragma once

#include "mbox/theory/Tuning.h"

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mbox::theory::ji
{

/**
    Just intonation: frequency ratios, how well each N-TET approximates them,
    and the lattice of just pitches (Euler / Tonnetz of ratios).

      - Ratio: a reduced fraction (3/2, 5/4, 7/4...), its size in cents, its
        prime limit (largest prime factor) and odd limit.
      - justIntervals (limit): the usual just intervals of a prime limit
        (5-limit: 3/2, 5/4, 6/5...; 7-limit adds 7/4, 7/6, 7/5...; 11-limit 11/8,
        11/9...), with French names.
      - compareTemperament: error in cents of a tuning on each of them, mean /
        max / RMS errors, consistency (odd limit up to which the best
        approximations add up) and the commas the tuning tempers out (81/80 ->
        meantone, 128/125, 225/224...).
      - Lattice: a ratio without its octaves is a point of exponents of
        3, 5, 7, 11, 13 (3/2 = (1,0..), 5/4 = (0,1..), 6/5 = (1,-1..)).
        interpretChord finds the simplest just reading of a tempered chord (C E
        G Bb -> 1/1 5/4 3/2 7/4 = 4:5:6:7) and progressionDrift follows a
        progression on the lattice, keeping common tones: I vi ii V I comes back
        a syntonic comma (21.5 cents) lower.
*/

/** Primes of the lattice axes (2 is the octave, ignored by the lattice). */
inline constexpr std::array<int, 5> kLatticePrimes { 3, 5, 7, 11, 13 };

//==============================================================================
struct Ratio
{
    std::int64_t num = 1;
    std::int64_t den = 1;

    /** Reduced fraction n/d (n, d > 0). */
    static Ratio make (std::int64_t n, std::int64_t d);

    double value() const noexcept { return static_cast<double> (num) / static_cast<double> (den); }
    double cents() const noexcept;

    /** Same ratio moved by octaves into [1/1, 2/1). */
    Ratio octaveReduced() const;

    /** Largest prime factor of num * den (1 for 1/1, 2 for 2/1). */
    int primeLimit() const noexcept;

    /** Largest odd number of the ratio once the factors 2 are removed (5/4 -> 5, 15/8 -> 15). */
    std::int64_t oddLimit() const noexcept;

    /** Tenney height log2 (num * den): simplicity of the ratio (lower = simpler). */
    double tenneyHeight() const noexcept;

    /** "3/2". */
    std::string toString() const;

    friend Ratio operator* (Ratio a, Ratio b);
    friend Ratio operator/ (Ratio a, Ratio b);
    friend bool operator== (const Ratio&, const Ratio&) = default;
};

//==============================================================================
/** A point of the lattice: exponents of 3, 5, 7, 11, 13 (the octave ignored). */
struct LatticePoint
{
    std::array<int, 5> e {};

    int operator[] (std::size_t i) const noexcept { return e[i]; }

    /** The ratio of the point, octave reduced into [1/1, 2/1). */
    Ratio ratio() const;

    /** Largest prime with a non-zero exponent (1 for the origin). */
    int primeLimit() const noexcept;

    /** Tenney height of the octave-free ratio (sum |e_p| log2 p): distance from the origin. */
    double height() const noexcept;

    friend LatticePoint operator+ (LatticePoint a, const LatticePoint& b) noexcept;
    friend LatticePoint operator- (LatticePoint a, const LatticePoint& b) noexcept;
    friend bool operator== (const LatticePoint&, const LatticePoint&) = default;
};

/** Lattice point of a ratio, nullopt when it has a prime factor above 13. */
std::optional<LatticePoint> latticeOf (Ratio r);

/**
    Name of a just pitch from the tonic: its Pythagorean spelling (chain of
    fifths) and comma marks in the manner of Ben Johnston / Helmholtz-Ellis:
    "⁻" per syntonic comma down (5/4 from C = E⁻), "⁺" up (6/5 = Eb⁺),
    "⁷" / "₇" for a factor 7 above / below (7/4 = Bb⁷), "¹¹" / "₁₁" and
    "¹³" / "₁₃" likewise (11/8 = F¹¹). `tonicFifths` is the tonic's place on
    the chain of fifths from C (G = 1, F = -1, Bb = -2...).
*/
std::string spell (const LatticePoint& p, int tonicFifths = 0);

//==============================================================================
struct JustInterval
{
    Ratio ratio;
    std::string name; // "Quinte juste", "Septième harmonique"... in French, to translate when shown
};

/**
    Usual just intervals within the octave up to a prime limit (3, 5, 7, 11 or
    13), ascending by size. The 3-limit list holds the Pythagorean intervals.
*/
std::vector<JustInterval> justIntervals (int primeLimit);

/** Name (in the current language) of a ratio when it is in the catalogue (any limit), empty otherwise. */
std::string intervalName (Ratio r);

//==============================================================================
/** How a tuning renders one just interval. */
struct Approximation
{
    JustInterval interval;
    int steps = 0;            // steps of the tuning closest to the interval
    double justCents = 0.0;
    double temperedCents = 0.0;
    double errorCents = 0.0;  // tempered - just (positive = too wide)
    double relativeError = 0.0; // |error| / size of one step (0..0.5 for an equal tuning)
};

Approximation approximate (const Tuning& tuning, const JustInterval& interval);

/** A small interval that a tuning may "temper out" (map to 0 steps). */
struct Comma
{
    Ratio ratio;
    std::string name;     // "Comma syntonique"
    std::string meaning;  // what vanishes: "4 quintes = 1 tierce majeure (+2 octaves) : mésotonique"
    double cents() const noexcept { return ratio.cents(); }
};

/** Known commas up to a prime limit (Pythagorean, syntonic, diesis, schisma, kleisma, 64/63, 225/224, 243/242...). */
std::vector<Comma> commas (int primeLimit);

/**
    Number of steps of an equal division mapping a ratio by its patent val
    (each prime rounded to its nearest step). 0 for a comma means the tuning
    tempers it out.
*/
int patentSteps (int divisions, Ratio r);

/**
    Largest odd limit (1, 3, 5... up to maxOddLimit) in which an equal division
    is consistent: for odd a, b, c within it, the best approximation of a/c is
    the sum of those of a/b and b/c. Returns 1 when even 3/2 fails (never for
    N >= 2 in practice).
*/
int consistencyLimit (int divisions, int maxOddLimit = 27);

struct TemperamentReport
{
    std::string name;
    int divisions = 12;
    bool equal = true;
    double stepCents = 100.0; // mean step for a table tuning
    int primeLimit = 5;

    std::vector<Approximation> intervals; // the limit's just intervals, ascending
    double meanError = 0.0;   // mean |error| (cents)
    double rmsError = 0.0;
    double maxError = 0.0;    // max |error| (cents)
    double meanRelativeError = 0.0; // mean |error| / step

    int consistency = 0;            // odd limit (equal tunings only, 0 otherwise)
    std::vector<Comma> temperedCommas; // equal tunings only

    const Approximation* best() const noexcept;  // smallest |error| (unison and octave excluded)
    const Approximation* worst() const noexcept; // largest |error|
};

TemperamentReport compareTemperament (const Tuning& tuning, int primeLimit);

/** Mean |error| (cents) of n-TET on the intervals of a limit, for n in [minN, maxN]. */
std::vector<double> meanErrorByDivisions (int primeLimit, int minN, int maxN);

/**
    The equal divisions in [minN, maxN] that stand out on a limit's intervals:
    mean relative error (|error| / step) at most `threshold`, where a division
    taken at random sits around 0.25. 5-limit: 12, 19, 22, 31, 34, 41, 46, 53...
    Ascending.
*/
std::vector<int> notableDivisions (int primeLimit, int minN, int maxN, double threshold = 0.2);

//==============================================================================
/** One note of a chord read in just intonation. */
struct JustNote
{
    int note = 0;           // note number of the tuning
    LatticePoint point;     // lattice point relative to the chord's root
    Ratio ratio;            // ratio to the root with its octaves (may be < 1 below the root)
    double justCents = 0.0; // cents above the root, just
    double temperedCents = 0.0;
    double errorCents = 0.0; // tempered - just
};

struct JustChord
{
    std::vector<JustNote> notes;      // ascending like the input notes
    int rootNote = 0;
    std::vector<std::int64_t> harmonics; // lowest common integers: C E G Bb -> 4 5 6 7
    std::vector<std::int64_t> subharmonics; // utonal reading: A C E -> 6 5 4 (1/6 : 1/5 : 1/4) over the top common harmonic
    int primeLimit = 1;
    double complexity = 0.0; // sum of the pairwise lattice distances (lower = more consonant)
    double maxError = 0.0;   // max |error| of the notes (cents)
    bool otonal = false;     // reads more simply as harmonics (4:5:6) than as subharmonics
    std::string ratios;      // "4:5:6:7"
    std::string utonalRatios; // "1/6 : 1/5 : 1/4"
};

/**
    Simplest just reading of a chord of the tuning: each note gets a ratio of
    the given prime limit close to its tempered interval from the root, chosen
    together so the chord is compact on the lattice (low pairwise Tenney
    heights) and close to what is played. `rootNote` < 0: the lowest note.
*/
JustChord interpretChord (const Tuning& tuning, const std::vector<int>& notes, int primeLimit, int rootNote = -1);

/**
    Simplest just ratio for a tempered interval of `cents` (any octave), of the
    prime limit, within `toleranceCents`; candidates ranked by Tenney height
    plus error. Empty when nothing fits.
*/
std::vector<LatticePoint> candidatesFor (double cents, int primeLimit, double toleranceCents, std::size_t maxCount = 6);

/** One chord of a progression placed on the lattice. */
struct DriftStep
{
    JustChord chord;
    LatticePoint root;       // root position from the first chord's root (origin)
    int commonTones = 0;     // lattice points shared with the previous chord
    double justRootCents = 0.0;     // cumulative just pitch of the root above the first root
    double temperedRootCents = 0.0; // the tempered pitch of the root (same octave)
    double driftCents = 0.0;        // just - tempered: the comma accumulated so far
};

/**
    Places each chord (notes of the tuning, root note) on the lattice from the
    previous one, keeping as many common tones as possible, then the simplest
    root move. The drift of the last chord is the comma the progression pumps.
*/
std::vector<DriftStep> progressionDrift (const Tuning& tuning, const std::vector<std::vector<int>>& chords,
                                         const std::vector<int>& roots, int primeLimit);

} // namespace mbox::theory::ji
