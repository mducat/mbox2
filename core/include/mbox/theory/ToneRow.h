#pragma once

#include "PitchClass.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace mbox::theory
{

/**
    Serial (twelve-tone) technique, generalised to any N-division octave.

    A tone row is an ordered list of pitch classes (steps 0..N-1). In the
    classic case it holds every one of the N steps exactly once (a complete
    row, the "aggregate"), but shorter rows (a 7-note row in 12-TET, a
    12-note row in 31-TET...) are accepted too: every transformation and the
    matrix work on any ordered list without repeated pitch classes.

    The four forms, and their labels (absolute, "fixed do" convention, as in
    Babbitt / Forte / Morris):

      P n   prime:                 the row transposed so it starts on step n
      R n   retrograde of P n:     read backwards, so it ENDS on step n
      I n   inversion:             intervals mirrored (x -> -x), starts on n
      RI n  retrograde of I n:     ends on step n

    With relative labels (the European usage, "P0 = the row as written"),
    the index is counted from the first note of the original row instead.
*/

enum class RowForm
{
    prime,
    retrograde,
    inversion,
    retrogradeInversion
};

/** One of the 4 * N forms of a row: its kind and its transposition index. */
struct RowFormId
{
    RowForm form = RowForm::prime;
    int index = 0; // absolute step (or relative to the row's first note, see ToneRow::label)

    friend bool operator== (const RowFormId&, const RowFormId&) = default;
};

/** "P", "R", "I" or "RI". */
std::string_view rowFormPrefix (RowForm form) noexcept;

class ToneRow
{
public:
    /** Empty 12-TET row. */
    ToneRow() = default;

    /** Steps are wrapped modulo `divisions`. */
    ToneRow (std::vector<int> steps, int divisions = kDefaultDivisions);

    /** The chromatic scale 0, 1, ..., N-1. */
    static ToneRow chromatic (int divisions);

    /**
        Parses a row written as step numbers ("0 11 7 8 3 1 2 10 6 5 4 9",
        commas allowed; in 12-TET "t"/"A" = 10 and "e"/"B" = 11 when written
        alone) or as note names ("C B G G# Eb", English or solfege names,
        mapped to the closest step of N-TET; "Do Si Sol"...). Returns nullopt
        on an unreadable token or when nothing is given. A text holding at
        least one number is read as numbers.
    */
    static std::optional<ToneRow> parse (std::string_view text, int divisions);

    /**
        A random row of `length` distinct steps (N when length <= 0), reproducible
        from `seed`. With allInterval, the successive intervals are also all
        distinct (an all-interval row; only possible for a complete row when N
        is even: returns nullopt otherwise, or when the search gives up).
    */
    static std::optional<ToneRow> random (int divisions, unsigned seed, bool allInterval = false, int length = 0);

    int divisions() const noexcept { return n; }
    int size() const noexcept { return static_cast<int> (row.size()); }
    bool empty() const noexcept { return row.empty(); }
    const std::vector<int>& steps() const noexcept { return row; }
    int operator[] (int i) const { return row[static_cast<std::size_t> (i)]; }

    /** No pitch class appears twice. */
    bool hasNoRepeats() const;

    /** Every step of N-TET exactly once (the aggregate). */
    bool isComplete() const;

    /** Steps of 0..N-1 the row never plays, ascending. */
    std::vector<int> missing() const;

    /** Steps the row plays more than once, ascending. */
    std::vector<int> repeated() const;

    /** Same row, without its second (third...) occurrences of a pitch class. */
    ToneRow withoutRepeats() const;

    /** Ascending intervals between successive notes, 0..N-1 (size() - 1 values). */
    std::vector<int> intervals() const;

    /** Every successive interval differs (and none is 0): an all-interval row when complete. */
    bool isAllInterval() const;

    // -- Transformations -------------------------------------------------------

    ToneRow transposed (int steps) const;

    /** Mirror of every interval around the first note (the first note is kept). */
    ToneRow inverted() const;

    ToneRow retrograde() const;

    /** Starts the row on its k-th note (the notes before go to the end). */
    ToneRow rotated (int k) const;

    /** P n, R n, I n or RI n with absolute indices (see the header comment). */
    ToneRow form (RowFormId id) const;

    /**
        Every form whose notes equal the original row (P first note, in order),
        i.e. the row's symmetries. Always contains P of the first note; a row that
        is its own retrograde-inversion (like many all-interval rows) also lists an RI.
    */
    std::vector<RowFormId> symmetries() const;

    /**
        Label of a form: "P0", "RI7"... With relative labels the index is counted
        from the original row's first note (so the row itself is always "P0").
    */
    std::string label (RowFormId id, bool relative = false) const;

    /** Absolute index of a form whose index was counted from the row's first note. */
    int absoluteIndex (int relativeIndex) const noexcept;

    // -- Analysis ----------------------------------------------------------------

    /**
        Hexachordal combinatoriality (Schoenberg's technique), for a complete
        row of an even N: the forms whose first half holds exactly the pitch
        classes missing from the first half of the row, so the two played
        together complete the aggregate in each half. The trivial retrograde
        of the row itself (always combinatorial) is left out. Empty when N is
        odd or the row is not complete.
    */
    std::vector<RowFormId> combinatorialForms() const;

    /**
        Where a fragment (ordered pitch classes, transposition kept) appears as
        consecutive notes in the forms of the row. Useful to recognise which form
        a melody quotes.
    */
    std::vector<RowFormId> formsContaining (const std::vector<int>& fragment) const;

    friend bool operator== (const ToneRow&, const ToneRow&) = default;

private:
    std::vector<int> row;
    int n = kDefaultDivisions;
};

/**
    The serial matrix ("magic square") of a row: size() x size() steps.
    Row r, read left to right, is P of cells[r][0]; read right to left it is
    R of the same index (R n is the retrograde of P n). Column c, read
    downwards, is I of cells[0][c]; upwards, RI of the same index.
    The first row is the original row; the first column is its inversion.
*/
struct RowMatrix
{
    int divisions = kDefaultDivisions;
    std::vector<std::vector<int>> cells;

    int size() const noexcept { return static_cast<int> (cells.size()); }
    int at (int r, int c) const { return cells[static_cast<std::size_t> (r)][static_cast<std::size_t> (c)]; }

    /** Form read along line `line` (a row for P / R, a column for I / RI). */
    ToneRow line (RowForm form, int line) const;

    /** Row (for P / R) or column (for I / RI) where a form lies, -1 if absent. */
    int lineOf (RowFormId id) const;
};

RowMatrix rowMatrix (const ToneRow& row);

/** A few famous rows, written in 12-TET. */
struct NamedRow
{
    std::string_view name;
    std::vector<int> steps;
};
const std::vector<NamedRow>& famousRows();

} // namespace mbox::theory
