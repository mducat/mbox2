#include "mbox/theory/NeoRiemannian.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <cctype>
#include <deque>
#include <map>

namespace mbox::theory::neo
{

char letter (Op op) noexcept
{
    switch (op)
    {
        case Op::P: return 'P';
        case Op::L: return 'L';
        case Op::R: return 'R';
    }
    return '?';
}

std::string_view name (Op op) noexcept
{
    switch (op)
    {
        case Op::P: return tr ("Parallèle");
        case Op::L: return tr ("Sensible");
        case Op::R: return tr ("Relatif");
    }
    return {};
}

std::optional<TriadSteps> triadSteps (int divisions) noexcept
{
    const int n = clampDivisions (divisions);
    const auto maj = chords::major.stepsIn (n);
    const auto min = chords::minor.stepsIn (n);
    if (maj.size() != 3 || min.size() != 3)
        return std::nullopt;

    const TriadSteps s { maj[1], maj[2] - maj[1], maj[2] };
    if (s.minorThird <= 0 || s.majorThird <= 0 || s.majorThird == s.minorThird || s.fifth >= n)
        return std::nullopt;
    if (min[1] != s.minorThird || min[2] != s.fifth)
        return std::nullopt;
    return s;
}

// ---------------------------------------------------------------------------

std::array<PitchClass, 3> Triad::notes() const noexcept
{
    const auto s = triadSteps (divisions()).value_or (TriadSteps {});
    return { root, root.transposed (major ? s.majorThird : s.minorThird), root.transposed (s.fifth) };
}

PitchClassSet Triad::pitchClasses() const noexcept
{
    auto set = PitchClassSet::withDivisions (divisions());
    for (const auto pc : notes())
        set.insert (pc);
    return set;
}

Chord Triad::chord() const noexcept
{
    return Chord (root, major ? chords::major : chords::minor);
}

std::optional<Triad> triadOf (const Chord& c) noexcept
{
    if (! triadSteps (c.divisions()))
        return std::nullopt;
    if (&c.quality() == &chords::major)
        return Triad { c.root(), true };
    if (&c.quality() == &chords::minor)
        return Triad { c.root(), false };
    return std::nullopt;
}

std::optional<Triad> triadOf (const PitchClassSet& notes) noexcept
{
    const int n = notes.divisions();
    if (! triadSteps (n))
        return std::nullopt;

    const auto pcs = notes.toVector();
    if (pcs.size() != 3)
        return std::nullopt;

    for (const auto root : pcs)
        for (const bool major : { true, false })
        {
            const Triad t { root, major };
            if (t.pitchClasses() == notes)
                return t;
        }
    return std::nullopt;
}

// ---------------------------------------------------------------------------

Triad apply (Op op, const Triad& t) noexcept
{
    const auto s = triadSteps (t.divisions()).value_or (TriadSteps {});
    const int sign = t.major ? 1 : -1;
    switch (op)
    {
        case Op::P: return { t.root, ! t.major };
        // Major: the root drops to the leading tone, the third becomes the root (C -> Em).
        case Op::L: return { t.root.transposed (sign * s.majorThird), ! t.major };
        // Major: the fifth rises a step, the new root is a minor third below (C -> Am).
        case Op::R: return { t.root.transposed (-sign * s.minorThird), ! t.major };
    }
    return t;
}

std::optional<Triad> applyWord (std::string_view word, const Triad& t)
{
    Triad out = t;
    for (const char raw : word)
    {
        const char c = static_cast<char> (std::toupper (static_cast<unsigned char> (raw)));
        switch (c)
        {
            case 'P': out = apply (Op::P, out); break;
            case 'L': out = apply (Op::L, out); break;
            case 'R': out = apply (Op::R, out); break;
            case 'N': out = apply (Op::P, apply (Op::L, apply (Op::R, out))); break;
            case 'S': out = apply (Op::R, apply (Op::P, apply (Op::L, out))); break;
            case 'H': out = apply (Op::L, apply (Op::P, apply (Op::L, out))); break;
            default:
                if (std::isalpha (static_cast<unsigned char> (raw)))
                    return std::nullopt;
                break; // separators (spaces, dots, dashes, UTF-8 middle dots...)
        }
    }
    return out;
}

VoiceMotion motion (Op op, const Triad& t) noexcept
{
    const auto before = t.notes();
    const auto after = apply (op, t).pitchClasses();
    const int n = t.divisions();

    // Exactly one note of `t` is missing from the result: that voice moved.
    for (const auto pc : before)
    {
        if (after.contains (pc))
            continue;
        const auto beforeSet = t.pitchClasses();
        for (const auto target : after.toVector())
        {
            if (beforeSet.contains (target))
                continue;
            int d = modN (target.value() - pc.value(), n);
            if (2 * d > n)
                d -= n;
            return { pc, target, d };
        }
    }
    return { t.root, t.root, 0 };
}

std::optional<std::string> shortestPath (const Triad& from, const Triad& to)
{
    if (from.divisions() != to.divisions() || ! triadSteps (from.divisions()))
        return std::nullopt;

    auto key = [] (const Triad& t) { return t.root.value() * 2 + (t.major ? 0 : 1); };

    std::map<int, std::string> seen { { key (from), std::string() } };
    std::deque<Triad> queue { from };
    while (! queue.empty())
    {
        const auto t = queue.front();
        queue.pop_front();
        const auto& word = seen.at (key (t));
        if (t == to)
            return word;

        for (const auto op : { Op::P, Op::L, Op::R })
        {
            const auto next = apply (op, t);
            if (seen.emplace (key (next), word + letter (op)).second)
                queue.push_back (next);
        }
    }
    return std::nullopt;
}

std::string abbreviate (std::string_view word)
{
    static constexpr std::array<std::pair<std::string_view, char>, 3> compounds { {
        { "RLP", 'N' }, { "LPR", 'S' }, { "LPL", 'H' }
    } };

    std::string out;
    for (std::size_t i = 0; i < word.size();)
    {
        bool replaced = false;
        for (const auto& [pattern, abbrev] : compounds)
            if (word.substr (i, pattern.size()) == pattern)
            {
                out += abbrev;
                i += pattern.size();
                replaced = true;
                break;
            }
        if (! replaced)
            out += word[i++];
    }
    return out;
}

// ---------------------------------------------------------------------------

Tonnetz::Tonnetz (int divisions) noexcept
    : edo (clampDivisions (divisions)),
      s (triadSteps (divisions).value_or (TriadSteps {}))
{
}

PitchClass Tonnetz::noteAt (TonnetzCoord c) const noexcept
{
    // 64-bit so large coordinates cannot overflow before the modulo.
    const long long v = static_cast<long long> (c.i) * s.fifth + static_cast<long long> (c.j) * s.majorThird;
    return PitchClass (static_cast<int> (((v % edo) + edo) % edo), edo);
}

std::array<TonnetzCoord, 3> Tonnetz::triangle (bool major, TonnetzCoord r) const noexcept
{
    if (major)
        return { r, TonnetzCoord { r.i + 1, r.j }, TonnetzCoord { r.i, r.j + 1 } };
    // Minor third above the root = a fifth up and a major third down.
    return { r, TonnetzCoord { r.i + 1, r.j }, TonnetzCoord { r.i + 1, r.j - 1 } };
}

std::vector<TonnetzCoord> Tonnetz::occurrences (PitchClass pc, int iMin, int iMax, int jMin, int jMax) const
{
    std::vector<TonnetzCoord> out;
    for (int i = iMin; i <= iMax; ++i)
        for (int j = jMin; j <= jMax; ++j)
            if (noteAt ({ i, j }) == pc)
                out.push_back ({ i, j });
    return out;
}

} // namespace mbox::theory::neo
