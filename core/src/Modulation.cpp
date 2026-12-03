#include "mbox/theory/Modulation.h"
#include "mbox/theory/Progressions.h"

#include <algorithm>
#include <array>
#include <limits>

namespace mbox::theory
{

namespace
{
    Key keyOn (const Key& from, int degree, Mode mode)
    {
        return { from.degree (degree), mode };
    }

    std::vector<RomanChord> diatonicTriads (const Key& key)
    {
        HarmonyOptions o;
        o.sevenths = false;
        o.secondaryDominants = false;
        o.borrowedChords = false;
        o.chromaticChords = false;
        o.cadentialSixFour = false;
        return chordsInKey (key, o);
    }

    bool isTonic (const RomanChord& c) { return c.degree == 0 && c.alteration == 0; }

    int functionRank (const RomanChord& inTarget)
    {
        // Best pivots prepare the new dominant: subdominant first, then tonic-function chords.
        switch (inTarget.function)
        {
            case HarmonicFunction::Subdominant: return 0;
            case HarmonicFunction::Tonic:       return 1;
            case HarmonicFunction::Dominant:    return 2;
        }
        return 3;
    }
} // namespace

std::vector<RelatedKey> relatedKeys (const Key& key)
{
    using M = Mode;
    if (key.mode == M::Major)
        return {
            { keyOn (key, 5, M::Minor), "vi",  "relatif mineur" },
            { keyOn (key, 2, M::Minor), "iii", "médiante" },
            { keyOn (key, 4, M::Major), "V",   "dominante" },
            { keyOn (key, 3, M::Major), "IV",  "sous-dominante" },
            { keyOn (key, 1, M::Minor), "ii",  "sus-tonique" },
            { key.parallel(),           "i",   "homonyme mineur", true },
        };

    return {
        { keyOn (key, 5, M::Major), "VI",  "sus-dominante" },
        { keyOn (key, 2, M::Major), "III", "relatif majeur" },
        { keyOn (key, 4, M::Minor), "v",   "dominante" },
        { keyOn (key, 3, M::Minor), "iv",  "sous-dominante" },
        { keyOn (key, 6, M::Major), "VII", "sous-tonique" },
        { key.parallel(),           "I",   "homonyme majeur", true },
    };
}

std::vector<PivotChord> pivotChords (const Key& from, const Key& to)
{
    std::vector<PivotChord> out;
    if (from == to)
        return out;

    const auto target = diatonicTriads (to);
    for (const auto& s : diatonicTriads (from))
    {
        const auto it = std::find_if (target.begin(), target.end(), [&] (const RomanChord& t) { return t.chord == s.chord; });
        if (it != target.end())
            out.push_back ({ s, *it });
    }
    return out;
}

std::optional<RomanChord> spellInKey (const Key& key, const Chord& chord)
{
    const auto all = chordsInKey (key);
    for (const auto origin : { ChordOrigin::Diatonic, ChordOrigin::Secondary, ChordOrigin::Borrowed, ChordOrigin::Chromatic })
        for (const auto& c : all)
            if (c.origin == origin && c.inversion == 0 && c.chord == chord)
                return c;
    return std::nullopt;
}

Modulation planModulation (const Key& from, const Key& to)
{
    Modulation m { from, to, pivotChords (from, to), std::nullopt, {}, {} };
    if (from == to)
        return m;

    // The pivot: neither tonic, best function in the new key, then in the source key.
    for (const auto& p : m.pivots)
    {
        if (isTonic (p.inSource) || isTonic (p.inTarget) || functionRank (p.inTarget) > 1)
            continue;
        // Ties: a chord that is already a pre-dominant in the source key flows best (ii of C = vi of F).
        const auto rank = [] (const PivotChord& x) { return functionRank (x.inTarget) * 4 + functionRank (x.inSource); };
        if (! m.pivot || rank (p) < rank (*m.pivot))
            m.pivot = p;
    }

    const auto tonicName = [] (const Key& k) { return k.mode == Mode::Major ? "I" : "i"; };
    const auto sourceTonic = findChord (from, tonicName (from));
    const auto dominant    = findChord (to, "V7");
    const auto targetTonic = findChord (to, tonicName (to));

    if (sourceTonic)
        m.path.push_back (*sourceTonic);

    if (m.pivot)
    {
        m.path.push_back (m.pivot->inTarget);
    }
    else if (const auto sd = findChord (to, to.mode == Mode::Major ? "IV" : "iv"))
    {
        m.path.push_back (*sd); // no common pre-dominant: the new subdominant, reached directly
    }

    if (dominant)
        m.path.push_back (*dominant);
    if (targetTonic)
        m.path.push_back (*targetTonic);

    for (std::size_t i = 0; i < m.path.size(); ++i)
    {
        if (i == 0)
            m.pathInSource.push_back (m.path[0]);
        else if (m.pivot && i == 1)
            m.pathInSource.push_back (m.pivot->inSource);
        else
            m.pathInSource.push_back (spellInKey (from, m.path[i].chord));
    }
    return m;
}

namespace
{
    struct KeyChords
    {
        Key key;
        std::vector<RomanChord> chords;

        std::optional<RomanChord> read (const Chord& c) const
        {
            for (const auto origin : { ChordOrigin::Diatonic, ChordOrigin::Secondary, ChordOrigin::Borrowed, ChordOrigin::Chromatic })
                for (const auto& rc : chords)
                    if (rc.origin == origin && rc.inversion == 0 && rc.chord == c)
                        return rc;
            return std::nullopt;
        }
    };

    float fitCost (const std::optional<RomanChord>& rc)
    {
        if (! rc)
            return 4.0f;
        switch (rc->origin)
        {
            case ChordOrigin::Diatonic:  return 0.0f;
            case ChordOrigin::Secondary: return 0.8f;
            default:                     return 1.0f;
        }
    }

    bool isDominantOfKey (const RomanChord& rc)
    {
        const auto& iv = rc.chord.quality().intervals;
        const bool majorThird = std::find (iv.begin(), iv.end(), 4) != iv.end();
        return rc.origin == ChordOrigin::Diatonic && rc.degree == 4 && rc.alteration == 0 && majorThird;
    }

    bool isTonicTriad (const RomanChord& rc)
    {
        return rc.origin == ChordOrigin::Diatonic && rc.degree == 0 && rc.alteration == 0;
    }
} // namespace

KeyAnalysis analyseKeys (const std::vector<Chord>& input, const Key& home)
{
    KeyAnalysis out;
    if (input.empty())
        return out;

    std::vector<Chord> chords;
    for (const auto& c : input)
        chords.emplace_back (c.root().convertedTo (kDefaultDivisions), c.quality());

    // The 24 keys, the home key first.
    const Key home12 { home.tonic.convertedTo (kDefaultDivisions), home.mode };
    std::vector<KeyChords> keys { { home12, chordsInKey (home12) } };
    for (int t = 0; t < 12; ++t)
        for (const auto mode : { Mode::Major, Mode::Minor })
            if (const Key k { PitchClass (t), mode }; k != home12)
                keys.push_back ({ k, chordsInKey (k) });

    constexpr float kSwitch = 2.5f, kCadence = 1.0f, kForeignStart = 3.0f;
    const std::size_t n = chords.size(), nk = keys.size();

    std::vector<std::vector<std::optional<RomanChord>>> reading (n, std::vector<std::optional<RomanChord>> (nk));
    for (std::size_t i = 0; i < n; ++i)
        for (std::size_t k = 0; k < nk; ++k)
            reading[i][k] = keys[k].read (chords[i]);

    std::vector<std::vector<float>> cost (n, std::vector<float> (nk));
    std::vector<std::vector<std::size_t>> from (n, std::vector<std::size_t> (nk, 0));

    for (std::size_t k = 0; k < nk; ++k)
        cost[0][k] = fitCost (reading[0][k]) + (k == 0 ? 0.0f : kForeignStart);

    for (std::size_t i = 1; i < n; ++i)
    {
        // Best previous key, for a change of key.
        std::size_t best = 0;
        for (std::size_t k = 1; k < nk; ++k)
            if (cost[i - 1][k] < cost[i - 1][best])
                best = k;

        for (std::size_t k = 0; k < nk; ++k)
        {
            float stay = cost[i - 1][k];
            if (reading[i - 1][k] && reading[i][k] && isDominantOfKey (*reading[i - 1][k]) && isTonicTriad (*reading[i][k]))
                stay -= 2.0f * kCadence;

            const float change = cost[i - 1][best] + kSwitch;
            const bool changes = change <= stay && best != k; // ties: change as late as possible
            cost[i][k] = fitCost (reading[i][k]) + (changes ? change : stay);
            from[i][k] = changes ? best : k;
        }
    }

    // Back-track the cheapest path.
    std::vector<std::size_t> path (n);
    path[n - 1] = 0;
    for (std::size_t k = 1; k < nk; ++k)
        if (cost[n - 1][k] < cost[n - 1][path[n - 1]])
            path[n - 1] = k;
    for (std::size_t i = n - 1; i > 0; --i)
        path[i - 1] = from[i][path[i]];

    for (std::size_t i = 0; i < n; ++i)
    {
        const auto k = path[i];
        out.chords.push_back (reading[i][k]);
        if (out.regions.empty() || out.regions.back().key != keys[k].key)
            out.regions.push_back ({ keys[k].key, static_cast<int> (i), static_cast<int> (i), std::nullopt });
        else
            out.regions.back().last = static_cast<int> (i);
    }

    // Pivots: the last chord before the change, else the first after it, when diatonic in both keys.
    for (std::size_t r = 1; r < out.regions.size(); ++r)
    {
        auto& region = out.regions[r];
        const auto& previous = out.regions[r - 1];
        const auto diatonicIn = [&] (const Key& key, int index)
        {
            const auto rc = spellInKey (key, chords[(std::size_t) index]);
            return rc && rc->origin == ChordOrigin::Diatonic;
        };
        for (const int candidate : { region.first - 1, region.first })
            if (diatonicIn (previous.key, candidate) && diatonicIn (region.key, candidate))
            {
                region.pivot = candidate;
                break;
            }
    }
    return out;
}

} // namespace mbox::theory
