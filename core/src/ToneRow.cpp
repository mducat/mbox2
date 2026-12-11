#include "mbox/theory/ToneRow.h"

#include "mbox/theory/NoteNaming.h"

#include <algorithm>
#include <cctype>
#include <random>

namespace mbox::theory
{

std::string_view rowFormPrefix (RowForm form) noexcept
{
    switch (form)
    {
        case RowForm::prime:               return "P";
        case RowForm::retrograde:          return "R";
        case RowForm::inversion:           return "I";
        case RowForm::retrogradeInversion: return "RI";
    }
    return "P";
}

ToneRow::ToneRow (std::vector<int> steps, int divisions)
    : row (std::move (steps)), n (clampDivisions (divisions))
{
    for (auto& s : row)
        s = modN (s, n);
}

ToneRow ToneRow::chromatic (int divisions)
{
    const int d = clampDivisions (divisions);
    std::vector<int> steps (static_cast<std::size_t> (d));
    for (int i = 0; i < d; ++i)
        steps[static_cast<std::size_t> (i)] = i;
    return ToneRow (std::move (steps), d);
}

namespace
{
    std::vector<std::string> tokenise (std::string_view text)
    {
        std::vector<std::string> tokens;
        std::string current;
        for (const char ch : text)
        {
            if (std::isspace (static_cast<unsigned char> (ch)) || ch == ',' || ch == ';' || (ch == '-' && current.empty()))
            {
                if (! current.empty())
                    tokens.push_back (std::move (current));
                current.clear();
            }
            else
            {
                current += ch;
            }
        }
        if (! current.empty())
            tokens.push_back (std::move (current));
        return tokens;
    }

    bool isNumber (const std::string& t)
    {
        return ! t.empty() && std::all_of (t.begin(), t.end(), [] (char c) { return std::isdigit (static_cast<unsigned char> (c)) != 0; });
    }

    std::optional<int> parseName (const std::string& token, int divisions)
    {
        if (auto pc = PitchClass::fromName (token, divisions))
            return pc->value();

        // Solfege names ("Do", "Ré", "Sol#", "Sib").
        const auto english = convertNoteNames (token, NoteNaming::Solfege, NoteNaming::English);
        if (english != token)
            if (auto pc = PitchClass::fromName (english, divisions))
                return pc->value();

        return std::nullopt;
    }
} // namespace

std::optional<ToneRow> ToneRow::parse (std::string_view text, int divisions)
{
    const int d = clampDivisions (divisions);
    const auto tokens = tokenise (text);
    if (tokens.empty())
        return std::nullopt;

    const bool numeric = std::any_of (tokens.begin(), tokens.end(), isNumber);

    std::vector<int> steps;
    for (const auto& t : tokens)
    {
        if (numeric)
        {
            if (isNumber (t))
            {
                if (t.size() > 4)
                    return std::nullopt;
                steps.push_back (std::stoi (t));
            }
            else if (d == 12 && (t == "t" || t == "T"))
                steps.push_back (10);
            else if (d == 12 && (t == "e" || t == "E"))
                steps.push_back (11);
            else
                return std::nullopt;
        }
        else
        {
            const auto step = parseName (t, d);
            if (! step)
                return std::nullopt;
            steps.push_back (*step);
        }
    }
    return ToneRow (std::move (steps), d);
}

namespace
{
    /** Backtracking search for `length` distinct steps whose successive intervals are distinct. */
    bool searchAllInterval (std::vector<int>& row, std::vector<bool>& usedStep, std::vector<bool>& usedInterval,
                            int length, int n, std::mt19937& rng, long& budget)
    {
        if (static_cast<int> (row.size()) == length)
            return true;
        if (--budget < 0)
            return false;

        std::vector<int> candidates;
        for (int s = 0; s < n; ++s)
            if (! usedStep[static_cast<std::size_t> (s)]
                && ! usedInterval[static_cast<std::size_t> (modN (s - row.back(), n))])
                candidates.push_back (s);
        std::shuffle (candidates.begin(), candidates.end(), rng);

        for (const int s : candidates)
        {
            const auto iv = static_cast<std::size_t> (modN (s - row.back(), n));
            usedStep[static_cast<std::size_t> (s)] = true;
            usedInterval[iv] = true;
            row.push_back (s);
            if (searchAllInterval (row, usedStep, usedInterval, length, n, rng, budget))
                return true;
            row.pop_back();
            usedStep[static_cast<std::size_t> (s)] = false;
            usedInterval[iv] = false;
        }
        return false;
    }
} // namespace

std::optional<ToneRow> ToneRow::random (int divisions, unsigned seed, bool allInterval, int length)
{
    const int d = clampDivisions (divisions);
    const int len = length <= 0 ? d : std::min (length, d);
    std::mt19937 rng (seed);

    if (! allInterval)
    {
        std::vector<int> steps (static_cast<std::size_t> (d));
        for (int i = 0; i < d; ++i)
            steps[static_cast<std::size_t> (i)] = i;
        std::shuffle (steps.begin(), steps.end(), rng);
        steps.resize (static_cast<std::size_t> (len));
        return ToneRow (std::move (steps), d);
    }

    // A complete all-interval row needs N - 1 distinct non-zero intervals that
    // sum to (last - first): only possible when N is even.
    if (len == d && d % 2 != 0)
        return std::nullopt;
    if (len < 1)
        return std::nullopt;

    std::vector<int> row { static_cast<int> (rng() % static_cast<unsigned> (d)) };
    std::vector<bool> usedStep (static_cast<std::size_t> (d), false), usedInterval (static_cast<std::size_t> (d), false);
    usedStep[static_cast<std::size_t> (row[0])] = true;
    usedInterval[0] = true; // no repeated note
    long budget = 200000;
    if (searchAllInterval (row, usedStep, usedInterval, len, d, rng, budget))
        return ToneRow (std::move (row), d);

    if (len != d)
        return std::nullopt;

    // Large N: the "wedge" 0, N-1, 1, N-2, 2... (intervals -1, +2, -3, +4...)
    // is always all-interval; give it a random form.
    std::vector<int> wedge;
    for (int i = 0; i < d / 2; ++i)
    {
        wedge.push_back (i);
        wedge.push_back (d - 1 - i);
    }
    const ToneRow base (std::move (wedge), d);
    const auto kind = static_cast<RowForm> (rng() % 4u);
    return base.form ({ kind, static_cast<int> (rng() % static_cast<unsigned> (d)) });
}

bool ToneRow::hasNoRepeats() const
{
    return repeated().empty();
}

bool ToneRow::isComplete() const
{
    return size() == n && hasNoRepeats();
}

std::vector<int> ToneRow::missing() const
{
    std::vector<bool> seen (static_cast<std::size_t> (n), false);
    for (const int s : row)
        seen[static_cast<std::size_t> (s)] = true;
    std::vector<int> out;
    for (int s = 0; s < n; ++s)
        if (! seen[static_cast<std::size_t> (s)])
            out.push_back (s);
    return out;
}

std::vector<int> ToneRow::repeated() const
{
    std::vector<int> count (static_cast<std::size_t> (n), 0);
    for (const int s : row)
        ++count[static_cast<std::size_t> (s)];
    std::vector<int> out;
    for (int s = 0; s < n; ++s)
        if (count[static_cast<std::size_t> (s)] > 1)
            out.push_back (s);
    return out;
}

ToneRow ToneRow::withoutRepeats() const
{
    std::vector<bool> seen (static_cast<std::size_t> (n), false);
    std::vector<int> out;
    for (const int s : row)
        if (! seen[static_cast<std::size_t> (s)])
        {
            seen[static_cast<std::size_t> (s)] = true;
            out.push_back (s);
        }
    return ToneRow (std::move (out), n);
}

std::vector<int> ToneRow::intervals() const
{
    std::vector<int> out;
    for (std::size_t i = 1; i < row.size(); ++i)
        out.push_back (modN (row[i] - row[i - 1], n));
    return out;
}

bool ToneRow::isAllInterval() const
{
    if (row.size() < 2)
        return false;
    std::vector<bool> seen (static_cast<std::size_t> (n), false);
    for (const int iv : intervals())
    {
        if (iv == 0 || seen[static_cast<std::size_t> (iv)])
            return false;
        seen[static_cast<std::size_t> (iv)] = true;
    }
    return true;
}

ToneRow ToneRow::transposed (int steps) const
{
    auto out = row;
    for (auto& s : out)
        s += steps;
    return ToneRow (std::move (out), n);
}

ToneRow ToneRow::inverted() const
{
    if (row.empty())
        return *this;
    auto out = row;
    for (auto& s : out)
        s = 2 * row.front() - s;
    return ToneRow (std::move (out), n);
}

ToneRow ToneRow::retrograde() const
{
    return ToneRow (std::vector<int> (row.rbegin(), row.rend()), n);
}

ToneRow ToneRow::rotated (int k) const
{
    if (row.empty())
        return *this;
    auto out = row;
    std::rotate (out.begin(), out.begin() + modN (k, size()), out.end());
    return ToneRow (std::move (out), n);
}

ToneRow ToneRow::form (RowFormId id) const
{
    if (row.empty())
        return *this;

    switch (id.form)
    {
        case RowForm::prime:               return transposed (id.index - row.front());
        case RowForm::retrograde:          return transposed (id.index - row.front()).retrograde();
        case RowForm::inversion:           return inverted().transposed (id.index - row.front());
        case RowForm::retrogradeInversion: return inverted().transposed (id.index - row.front()).retrograde();
    }
    return *this;
}

std::vector<RowFormId> ToneRow::symmetries() const
{
    std::vector<RowFormId> out;
    for (const auto kind : { RowForm::prime, RowForm::retrograde, RowForm::inversion, RowForm::retrogradeInversion })
        for (int i = 0; i < n; ++i)
            if (form ({ kind, i }) == *this)
                out.push_back ({ kind, i });
    return out;
}

int ToneRow::absoluteIndex (int relativeIndex) const noexcept
{
    return modN (relativeIndex + (row.empty() ? 0 : row.front()), n);
}

std::string ToneRow::label (RowFormId id, bool relative) const
{
    const int index = relative ? modN (id.index - (row.empty() ? 0 : row.front()), n) : modN (id.index, n);
    return std::string (rowFormPrefix (id.form)) + std::to_string (index);
}

std::vector<RowFormId> ToneRow::combinatorialForms() const
{
    std::vector<RowFormId> out;
    if (n % 2 != 0 || ! isComplete())
        return out;

    const int half = n / 2;
    std::vector<bool> firstHalf (static_cast<std::size_t> (n), false);
    for (int i = 0; i < half; ++i)
        firstHalf[static_cast<std::size_t> (row[static_cast<std::size_t> (i)])] = true;

    for (const auto kind : { RowForm::prime, RowForm::retrograde, RowForm::inversion, RowForm::retrogradeInversion })
    {
        for (int i = 0; i < n; ++i)
        {
            if (kind == RowForm::retrograde && i == row.front())
                continue; // trivial: the row's own second half
            const auto f = form ({ kind, i });
            bool complementary = true;
            for (int k = 0; k < half && complementary; ++k)
                complementary = ! firstHalf[static_cast<std::size_t> (f[k])];
            if (complementary)
                out.push_back ({ kind, i });
        }
    }
    return out;
}

std::vector<RowFormId> ToneRow::formsContaining (const std::vector<int>& fragment) const
{
    std::vector<RowFormId> out;
    if (fragment.empty() || fragment.size() > row.size())
        return out;

    std::vector<int> wanted;
    for (const int s : fragment)
        wanted.push_back (modN (s, n));

    for (const auto kind : { RowForm::prime, RowForm::retrograde, RowForm::inversion, RowForm::retrogradeInversion })
    {
        for (int i = 0; i < n; ++i)
        {
            const auto candidate = form ({ kind, i });
            const auto& f = candidate.steps();
            if (std::search (f.begin(), f.end(), wanted.begin(), wanted.end()) != f.end())
                out.push_back ({ kind, i });
        }
    }
    return out;
}

// -- Matrix ---------------------------------------------------------------------

ToneRow RowMatrix::line (RowForm form, int index) const
{
    std::vector<int> steps;
    const int s = size();
    if (index < 0 || index >= s)
        return ToneRow ({}, divisions);

    const bool alongRow = form == RowForm::prime || form == RowForm::retrograde;
    for (int k = 0; k < s; ++k)
        steps.push_back (alongRow ? at (index, k) : at (k, index));
    if (form == RowForm::retrograde || form == RowForm::retrogradeInversion)
        std::reverse (steps.begin(), steps.end());
    return ToneRow (std::move (steps), divisions);
}

int RowMatrix::lineOf (RowFormId id) const
{
    const int s = size();
    if (s == 0)
        return -1;

    for (int k = 0; k < s; ++k)
    {
        switch (id.form)
        {
            case RowForm::prime:
            case RowForm::retrograde:          if (at (k, 0) == modN (id.index, divisions)) return k; break;
            case RowForm::inversion:
            case RowForm::retrogradeInversion: if (at (0, k) == modN (id.index, divisions)) return k; break;
        }
    }
    return -1;
}

RowMatrix rowMatrix (const ToneRow& row)
{
    RowMatrix m;
    m.divisions = row.divisions();
    const auto inversion = row.inverted();
    for (int r = 0; r < row.size(); ++r)
        m.cells.push_back (row.transposed (inversion[r] - row[0]).steps());
    return m;
}

const std::vector<NamedRow>& famousRows()
{
    static const std::vector<NamedRow> rows {
        { "Berg, Concerto pour violon",       { 7, 10, 2, 6, 9, 0, 4, 8, 11, 1, 3, 5 } },
        { "Berg, Suite lyrique",              { 5, 4, 0, 9, 7, 2, 8, 1, 3, 6, 10, 11 } },
        { "Schoenberg, Suite op. 25",         { 4, 5, 7, 1, 6, 3, 8, 2, 11, 0, 9, 10 } },
        { "Schoenberg, Variations op. 31",    { 10, 4, 6, 3, 5, 9, 2, 1, 7, 8, 11, 0 } },
        { "Webern, Symphonie op. 21",         { 9, 6, 7, 8, 4, 5, 11, 10, 2, 1, 0, 3 } },
        { "Webern, Concerto op. 24",          { 11, 10, 2, 3, 7, 6, 8, 4, 5, 0, 1, 9 } },
        { "Webern, Variations op. 27",        { 3, 11, 10, 2, 1, 0, 6, 4, 7, 5, 9, 8 } },
        { "Nono, Il canto sospeso",           { 9, 10, 8, 11, 7, 0, 6, 1, 5, 2, 4, 3 } },
    };
    return rows;
}

} // namespace mbox::theory
