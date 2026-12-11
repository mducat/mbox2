#pragma once

#include "mbox/theory/PitchClass.h"

#include <complex>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/**
    Pitch-class set theory (Forte, Rahn, Morris, Lewin), generalised to any
    equal division of the octave.

    Everything works on a PitchClassSet of N steps: normal form, prime form,
    interval-class vector, Tn / TnI relations, invariance, Z relation,
    complement, subset classes, and the discrete Fourier transform of the set
    (Lewin, Quinn, Amiot). In 12-TET the set classes also get their Forte
    number ("4-Z15") and, when it has one, a usual name ("Accord de 7e de
    dominante / semi-diminué"). In other divisions they get a catalogue
    number built the same way: classes of one cardinality ranked by prime form.

    Conventions:
      - steps are 0..N-1, a set of N steps is written as a list of steps;
      - intervals classes are 1..floor(N/2) (an interval and its inversion are
        one class), so the interval vector has floor(N/2) entries;
      - Tn(x) = x + n, TnI(x) = n - x (inversion followed by transposition).
*/
namespace mbox::theory::sets
{

/**
    Rule used to break ties between the rotations of a set (normal form) and
    between a set and its inversion (prime form). Both start with the
    smallest span (first to last note); then:
      - rahn:  smallest interval first -> second-to-last, then first -> third-to-last...
               ("packed to the left" seen from the right, Rahn / Straus, the usual
               convention of today's textbooks and of music21's normalOrder);
      - forte: smallest interval first -> second, then first -> third...
               (Forte 1973).
    They only differ for 6 classes of 12-TET (5-20, 6-Z29, 6-31, 7-18, 7-20, 8-26).
*/
enum class Packing
{
    rahn,
    forte
};

/** Steps of a set in ascending order. */
std::vector<int> stepsOf (const PitchClassSet& set);

/** Set of `divisions` steps from a list of steps (taken modulo N). */
PitchClassSet makeSet (int divisions, const std::vector<int>& steps);

/**
    Normal form (normal order): the rotation of the set that is most compact,
    as actual steps ("E G C" -> { 0, 4, 7 }; "G B D F" -> { 5, 7, 11, 2 }).
    Empty for an empty set.
*/
std::vector<int> normalForm (const PitchClassSet& set, Packing packing = Packing::rahn);

/**
    Prime form: the most compact of the normal forms of the set and of its
    inversion, transposed to start on 0. Two sets have the same prime form
    exactly when they are related by Tn or TnI (same set class).
    C major and A minor -> { 0, 3, 7 }.
*/
std::vector<int> primeForm (const PitchClassSet& set, Packing packing = Packing::rahn);

/** The prime form as a set (same divisions). */
PitchClassSet primeFormSet (const PitchClassSet& set, Packing packing = Packing::rahn);

/**
    Interval-class vector: entry i-1 counts the pairs of notes `i` steps apart
    (or N - i). floor(N/2) entries: 6 in 12-TET ("<001110>" for a major
    triad), 9 in 19-TET, 15 in 31-TET.
*/
std::vector<int> intervalVector (const PitchClassSet& set);

/** "<001110>" when every entry is below 10, otherwise separated by spaces: "<0 0 10 1 ...>". */
std::string formatVector (const std::vector<int>& vector);

/** Prime form as text, Forte style: "(037)", "(0258)", with t / e for 10 / 11 in 12-TET; "(0 6 11)" otherwise. */
std::string formatPrimeForm (const std::vector<int>& primeForm, int divisions);

/** Complement: every step of the octave that is not in the set. */
PitchClassSet complement (const PitchClassSet& set);

/** Tn applied to every note (= PitchClassSet::transposed). */
PitchClassSet transpose (const PitchClassSet& set, int n);

/** TnI: x -> n - x. */
PitchClassSet invert (const PitchClassSet& set, int n);

/**
    Operations that map a set onto itself. `transpositions` always holds 0
    (for a non-empty set); a set with several of them is transpositionally
    symmetric (augmented triad: 0, 4, 8). `inversions` lists the n of the
    TnI that leave it unchanged: each one is an axis of symmetry of the
    polygon of the set on the chromatic circle (C E G: none; C E G# : 0, 8, 4).
*/
struct Symmetry
{
    std::vector<int> transpositions;
    std::vector<int> inversions;

    /** Number of distinct sets in the set class: 2N / (transpositions + inversions). */
    int classSize (int divisions) const noexcept;

    /** Degree of symmetry, Rahn: (transpositions, inversions) counts. */
    int degree() const noexcept { return static_cast<int> (transpositions.size() + inversions.size()); }
};

Symmetry symmetryOf (const PitchClassSet& set);

/**
    Common tones under each operation, for n = 0..N-1:
      - transposition: |Tn(S) ∩ S| (n = 0 gives the size; otherwise twice
        the interval vector entry, except the tritone-like N/2);
      - inversion (Lewin's / Morris' index vector): |TnI(S) ∩ S|.
    Useful to find the transposition or inversion that keeps the most notes.
*/
std::vector<int> transpositionCommonTones (const PitchClassSet& set);
std::vector<int> inversionCommonTones (const PitchClassSet& set);

/**
    How two sets of the same divisions are related.
*/
struct Relation
{
    std::vector<int> tn;      // every n with Tn(a) = b
    std::vector<int> tni;     // every n with TnI(a) = b
    bool sameClass = false;   // tn or tni not empty
    bool zRelated = false;    // same interval vector, different classes (and same size)
    bool complementary = false;      // b is the literal complement of a
    bool complementClass = false;    // b is in the class of the complement of a
    bool subset = false;      // a ⊆ b (literal)
    bool superset = false;    // a ⊇ b (literal)
    bool abstractSubset = false;     // some Tn / TnI of a is inside b
    int commonTones = 0;      // |a ∩ b|

    /** Short French label: "T5", "T0I", "T3 ou T9", "relation Z", "complément"... Empty when unrelated. */
    std::string label() const;
};

Relation relate (const PitchClassSet& a, const PitchClassSet& b);

// -- Catalogue ------------------------------------------------------------------

/**
    Number of set classes (Tn / TnI) of a given size in N-TET, by Burnside's
    lemma on the dihedral group: 12 trichords, 29 tetrachords... in 12-TET.
    Returned as a double: it overflows 64 bits for large N.
*/
double classCount (int divisions, int cardinality);

/** Number of classes of every size (empty set included): 224 in 12-TET. */
double classCount (int divisions);

/**
    Name of a set class in Forte's 12-TET catalogue.
*/
struct ForteName
{
    int cardinality = 0;
    int index = 0;      // ordinal in Forte's list (1-based)
    bool z = false;     // has a Z-related partner (same interval vector)

    /** "3-11", "4-Z15", "6-35". */
    std::string toString() const;

    friend bool operator== (const ForteName&, const ForteName&) = default;
};

/** Forte name of a 12-TET set (any non-empty set), nullopt in other divisions or for the empty set. */
std::optional<ForteName> forteName (const PitchClassSet& set);

/** Parses "4-Z15", "4-15", "6z44", "7-35" and returns the class's prime form (Rahn), nullopt if unknown. */
std::optional<PitchClassSet> fromForteName (std::string_view name);

/**
    Name of a set class in a catalogue of N-TET built like Forte's: the classes
    of one size, ranked by prime form (lexicographic order of the Rahn prime
    forms). In 12-TET it is the Forte number instead. The rank is only
    computed when the enumeration stays small (C(N-1, k-1) <= 1 000 000 sets, computed once per size and cached);
    otherwise `index` is 0.
*/
struct CatalogueName
{
    int divisions = 12;
    int cardinality = 0;
    int index = 0;          // 1-based, 0 when not computed
    int classesOfSize = 0;  // number of classes of this size (0 when not computed)
    bool z = false;         // a Z partner is known (searched within a budget)
    bool forte = false;     // index is Forte's number (12-TET)

    /** "4-Z15" in 12-TET, "3-7" / "5-Z12" in other divisions, "5-?" when the rank was not computed. */
    std::string toString() const;
};

CatalogueName catalogueName (const PitchClassSet& set);

/**
    Usual name of a 12-TET set class, in French: "Accord parfait majeur / mineur",
    "Gamme diatonique", "Tétracorde tous-intervalles"... Empty when the class
    has no common name (or the set is not 12-TET).
*/
std::string commonName (const PitchClassSet& set);

/**
    Every set class of a given size of N-TET (as prime forms, ranked as in
    catalogueName), or empty if there are too many to list (see catalogueName).
    In 12-TET the order is Forte's.
*/
std::vector<PitchClassSet> setClasses (int divisions, int cardinality);

/**
    Set classes Z-related to `set` (same interval vector, other class), one
    prime form each. Searched by backtracking on the interval vector; for
    sets larger than N/2 the complements are searched (the interval vector
    of a complement only depends on the set's). `complete` is false if the
    search was cut by its budget.
    4-Z15 -> { 4-Z29 }; 6-Z44 -> { 6-Z19 }; a major triad -> {}.
*/
struct ZSearch
{
    std::vector<PitchClassSet> partners;
    bool complete = true;
};

ZSearch zPartners (const PitchClassSet& set, long long budget = 3'000'000);

// -- Contents -----------------------------------------------------------------

/** One class of subsets of a set, with how many times it occurs. */
struct SubsetClass
{
    PitchClassSet primeForm;
    int count = 0;
};

/**
    Classes of the subsets of `size` notes of `set`, most frequent first (then
    by catalogue order). The major scale holds 3-11 (perfect triads) 6 times.
    Empty when there would be more than `maxSubsets` subsets to look at.
*/
std::vector<SubsetClass> subsetClasses (const PitchClassSet& set, int size, int maxSubsets = 200'000);

// -- Fourier ------------------------------------------------------------------

/**
    Discrete Fourier transform of the set (as a 0/1 vector of N entries):
    F(k) = sum over notes x of exp(-2 pi i k x / N), for k = 0..floor(N/2).
    |F(k)| is the same for every set of the class and for Z-related sets;
    it measures how close the set is to a perfectly even division of the
    octave in k parts (Quinn, Amiot, Yust). In 12-TET:
      k=1 chromatic cluster, k=2 two poles (tritones), k=3 augmented /
      hexatonic, k=4 diminished / octatonic, k=5 diatonic / fifths,
      k=6 whole tone.
*/
std::vector<std::complex<double>> fourier (const PitchClassSet& set);

/** |F(k)| for k = 1..floor(N/2) (the k = 0 term, the size, is left out). */
std::vector<double> fourierMagnitudes (const PitchClassSet& set);

/** Largest |F(k)| a set of `size` notes can reach for this k in N-TET (to draw the bars in 0..1). */
double maxFourierMagnitude (int divisions, int size, int k);

/** French name of the quality measured by F(k) in 12-TET ("diatonique"...), empty elsewhere. */
std::string fourierQuality (int divisions, int k);

// -- Progressions -------------------------------------------------------------

/**
    A set read in set-theory terms, ready to be displayed.
*/
struct SetDescription
{
    PitchClassSet set;
    std::vector<int> normalForm;
    std::vector<int> primeForm;
    std::vector<int> forteOrderPrimeForm; // with Packing::forte (equal to primeForm except 6 classes)
    std::vector<int> intervalVector;
    CatalogueName name;
    std::string commonName;
    Symmetry symmetry;
};

SetDescription describe (const PitchClassSet& set);

/**
    Step from one chord (set) to the next in a progression: their classes and
    how they are related (C -> F: T5; C -> Am: T4I; C7 -> Cmaj7: unrelated).
*/
struct ProgressionStep
{
    Relation relation;
    int moved = 0;   // notes of the second set not in the first
};

std::vector<ProgressionStep> analyseSteps (const std::vector<PitchClassSet>& chords);

} // namespace mbox::theory::sets
