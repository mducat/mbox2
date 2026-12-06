#pragma once

#include "mbox/theory/Chord.h"

#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mbox::theory::neo
{

/**
    Neo-Riemannian transformations
    ------------------------------
    The three "parsimonious" operations between consonant triads (Cohn, Lewin):

      P (Parallel)        C  <-> Cm   root and fifth kept, the third moves
      L (Leading-tone)    C  <-> Em   third and fifth kept, the root moves
      R (Relative)        C  <-> Am   root and third kept, the fifth moves

    Each one is an inversion that keeps two notes of the triad (a "contextual
    inversion"), so each is its own inverse and moves exactly one voice.

    Microtonal divisions
    --------------------
    Triads are built from the division's major third M and perfect fifth F
    (closest steps to 400 and 700 cents); the minor third is m = F - M. P, L
    and R are defined as the same inversions, so they still map major triads
    to minor ones, are still involutions and still move a single voice, only
    by a different number of steps (P moves the third by M - m: 1 step in 12-
    and 19-TET, 2 in 31-TET).

    Compound operations, read left to right (the first letter is applied first):
      N (Nebenverwandt) = RLP   C <-> Fm
      S (Slide)         = LPR   C <-> C#m
      H (Hexatonic pole)= LPL   C <-> Abm
*/
enum class Op
{
    P,
    L,
    R
};

/** 'P', 'L' or 'R'. */
char letter (Op) noexcept;

/** French name for the UI: "Parallèle", "Sensible", "Relatif". */
std::string_view name (Op) noexcept;

/** Steps of the consonant triads of a division. */
struct TriadSteps
{
    int majorThird = 4, minorThird = 3, fifth = 7;
};

/**
    Major third / minor third / fifth of an N-TET, or nullopt when the division
    has no distinct major and minor triads, or when its built-in minor triad
    (chords::minor) is not { 0, F - M, F }: then a major and a minor triad can
    never share two notes, and P, L, R would not land on the chords the rest of
    the library recognises. 12, 17, 19, 24, 31, 41, 53-TET... are supported;
    7, 10, 13, 22 and 23-TET are not.
*/
std::optional<TriadSteps> triadSteps (int divisions) noexcept;

/** A major or minor triad of one division. */
struct Triad
{
    PitchClass root;
    bool major = true;

    int divisions() const noexcept { return root.divisions(); }

    /** Root, third, fifth (requires triadSteps (divisions())). */
    std::array<PitchClass, 3> notes() const noexcept;
    PitchClassSet pitchClasses() const noexcept;
    Chord chord() const noexcept;
    std::string symbol (bool preferFlats = false) const { return chord().symbol (preferFlats); }

    friend bool operator== (const Triad&, const Triad&) noexcept = default;
};

/** The triad of a major or minor chord, nullopt for any other chord or an unsupported division. */
std::optional<Triad> triadOf (const Chord&) noexcept;

/** The triad whose pitch classes are exactly `notes` (three notes), else nullopt. */
std::optional<Triad> triadOf (const PitchClassSet& notes) noexcept;

/** P, L or R applied to a triad. */
Triad apply (Op, const Triad&) noexcept;

/**
    Applies a word of operations, left to right: "PL" = P then L. Letters
    P, L, R, N (= RLP), S (= LPR) and H (= LPL); case, spaces, dots and dashes
    are ignored. Nullopt if the word has another letter.
*/
std::optional<Triad> applyWord (std::string_view word, const Triad&);

/** The single voice an operation moves. */
struct VoiceMotion
{
    PitchClass from, to;
    int steps = 0; // signed shortest motion, in steps of the division
};

VoiceMotion motion (Op, const Triad&) noexcept;

/**
    Shortest word of P, L, R taking `from` to `to` ("" when equal), nullopt when
    no chain exists (in 24-TET the fifth does not reach every step, so P, L, R
    only connect half of the triads). Among shortest words the first in
    P < L < R order wins.
*/
std::optional<std::string> shortestPath (const Triad& from, const Triad& to);

/** Same word written with the compound letters N, S, H where they appear ("RLP" -> "N"). */
std::string abbreviate (std::string_view word);

/**
    The Tonnetz: pitch classes on a triangular lattice, fifths along one axis
    and major thirds along the other (Euler, Oettingen, Riemann). Node (i, j)
    holds the pitch class i * F + j * M. Every major and minor triad is a
    triangle, and P, L, R flip a triangle over one of its edges:

        major root (i, j): (i, j) (i + 1, j) (i, j + 1)       pointing up
        minor root (i, j): (i, j) (i + 1, j) (i + 1, j - 1)   pointing down

    The lattice is infinite and periodic: each triad appears many times.
*/
struct TonnetzCoord
{
    int i = 0, j = 0;
    friend bool operator== (TonnetzCoord, TonnetzCoord) noexcept = default;
};

class Tonnetz
{
public:
    /** Requires triadSteps (divisions). */
    explicit Tonnetz (int divisions) noexcept;

    int divisions() const noexcept { return edo; }
    const TriadSteps& steps() const noexcept { return s; }

    PitchClass noteAt (TonnetzCoord) const noexcept;

    /** Vertices of the triad's triangle when its root sits on `root`: root, then fifth, then third. */
    std::array<TonnetzCoord, 3> triangle (bool major, TonnetzCoord root) const noexcept;

    /** Every node in [iMin, iMax] x [jMin, jMax] holding `pc`. */
    std::vector<TonnetzCoord> occurrences (PitchClass pc, int iMin, int iMax, int jMin, int jMax) const;

private:
    int edo = 12;
    TriadSteps s;
};

} // namespace mbox::theory::neo
