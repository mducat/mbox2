#include "mbox/theory/FourPartWriting.h"
#include "mbox/i18n/Translation.h"

#include "mbox/theory/Tuning.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <limits>

namespace mbox::theory
{

namespace
{
    int modN (int x, int n) noexcept { return ((x % n) + n) % n; }

    int scaled (int midi, int divisions) { return static_cast<int> (std::lround (midi * divisions / 12.0)); }

    bool isSeventhChord (const ChordQuality& q) noexcept
    {
        return &q == &chords::dominant7 || &q == &chords::major7 || &q == &chords::minor7
            || &q == &chords::minorMajor7 || &q == &chords::halfDiminished7 || &q == &chords::diminished7
            || &q == &chords::augmented7;
    }

    bool isDominantType (const ChordQuality& q) noexcept { return &q == &chords::major || &q == &chords::dominant7; }

    bool isDiminishedType (const ChordQuality& q) noexcept
    {
        return &q == &chords::diminished || &q == &chords::diminished7 || &q == &chords::halfDiminished7;
    }

    bool isTonalKey (const Scale& key) noexcept
    {
        const auto* t = &key.type();
        return t == &scales::major || t == &scales::naturalMinor || t == &scales::harmonicMinor || t == &scales::melodicMinor;
    }

    enum class Role
    {
        root,
        third,       // third, or the 2nd / 4th of a sus chord
        fifth,       // perfect fifth
        alteredFifth,
        seventh,     // seventh or sixth
        extra,       // 9th, 11th... from the written voicing
        foreign,     // not in the chord (an imposed soprano note)
    };

    constexpr int kRoles = 7;

    // Costs (the unit is roughly "one semitone of motion in an inner voice").
    constexpr double kForbidden = 1000.0;  // parallel fifths / octaves, missing third
    constexpr double kMissingEssential = 300.0;

    /** A voicing of one chord with its own cost (doublings, spacing, register). */
    struct Candidate
    {
        std::array<int, 4> notes {};
        double cost = 0.0;
    };

    /** What the chord needs: its tones by role, the tendency tones given the next chord. */
    struct ChordInfo
    {
        std::vector<std::pair<PitchClass, Role>> tones;
        PitchClass root;
        PitchClass bass;
        bool hasThird = true;
        bool diminishedTriad = false;
        bool secondInversion = false;
        bool firstInversion = false;
        std::optional<PitchClass> leadingTone, target; // dominant function, given the next chord
        bool authentic = false;                        // the next chord's root is the target
        std::optional<PitchClass> seventh;             // a seventh that must fall by step
        std::optional<PitchClass> keyLeadingTone;      // the key's leading tone when it is in the chord (never doubled)
        std::optional<int> soprano;
        std::vector<Candidate> candidates;

        Role roleOf (PitchClass p) const noexcept
        {
            for (const auto& [pc, role] : tones)
                if (pc == p)
                    return role;
            return Role::foreign;
        }
    };

    class Writer
    {
    public:
        Writer (const std::vector<FourPartChord>& input, int n, const std::optional<Scale>& k) : divisions (n)
        {
            fifth = edo::fifth (n);
            wholeTone = edo::fromSemitones (2, n);
            tritone = edo::fromSemitones (6, n);
            if (k && isTonalKey (*k))
                key = Scale (k->tonic().convertedTo (n), k->type());

            const auto r = fourPartRanges();
            for (std::size_t v = 0; v < 4; ++v)
                ranges[v] = { scaled (r[v].low, n), scaled (r[v].high, n) };

            for (const auto& c : input)
                infos.push_back (describe (c));
            for (std::size_t i = 0; i < infos.size(); ++i)
                findTendencies (i, i + 1 < input.size() ? std::optional<Chord> (converted (input[i + 1].chord)) : std::nullopt,
                                converted (input[i].chord));
        }

        int divisions;
        std::vector<ChordInfo> infos;

        /** Builds the candidates of every chord for these settings; false if a chord has none. */
        bool prepare (SopranoStart start, FourPartSpacing spacing)
        {
            for (std::size_t i = 0; i < infos.size(); ++i)
            {
                enumerate (infos[i], spacing, i == 0 ? start : SopranoStart::automatic);
                if (infos[i].candidates.empty())
                    return false;
            }
            return ! infos.empty();
        }

        /** Dynamic programming over the candidates: the cheapest path. */
        std::optional<std::vector<int>> bestPath (double& totalCost) const
        {
            if (infos.empty())
                return std::nullopt;

            std::vector<std::vector<double>> cost (infos.size());
            std::vector<std::vector<int>> from (infos.size());

            cost[0].resize (infos[0].candidates.size());
            from[0].assign (infos[0].candidates.size(), -1);
            for (std::size_t c = 0; c < infos[0].candidates.size(); ++c)
                cost[0][c] = infos[0].candidates[c].cost;

            for (std::size_t k = 1; k < infos.size(); ++k)
            {
                const auto& prev = infos[k - 1];
                const auto& cur = infos[k];
                cost[k].assign (cur.candidates.size(), std::numeric_limits<double>::infinity());
                from[k].assign (cur.candidates.size(), -1);
                for (std::size_t c = 0; c < cur.candidates.size(); ++c)
                {
                    for (std::size_t p = 0; p < prev.candidates.size(); ++p)
                    {
                        if (cost[k - 1][p] >= cost[k][c])
                            continue;
                        const double total = cost[k - 1][p] + transition (prev, prev.candidates[p].notes, cur.candidates[c].notes);
                        if (total < cost[k][c])
                        {
                            cost[k][c] = total;
                            from[k][c] = static_cast<int> (p);
                        }
                    }
                    cost[k][c] += cur.candidates[c].cost;
                }
            }

            const auto& last = cost.back();
            const auto best = std::min_element (last.begin(), last.end());
            if (best == last.end() || ! std::isfinite (*best))
                return std::nullopt;
            totalCost = *best;

            std::vector<int> path (infos.size());
            int c = static_cast<int> (best - last.begin());
            for (std::size_t k = infos.size(); k-- > 0;)
            {
                path[k] = c;
                c = from[k][static_cast<std::size_t> (c)];
            }
            return path;
        }

        std::string doublingText (const ChordInfo& info, const std::array<int, 4>& notes) const
        {
            std::array<int, kRoles> count {};
            for (const int note : notes)
                ++count[static_cast<std::size_t> (info.roleOf (pc (note)))];

            std::vector<std::string> parts;
            auto roleName = [] (Role r) -> std::string
            {
                switch (r)
                {
                    case Role::root:         return tr ("fondamentale");
                    case Role::third:        return tr ("tierce");
                    case Role::fifth:        return tr ("quinte");
                    case Role::alteredFifth: return tr ("quinte");
                    case Role::seventh:      return tr ("septième");
                    case Role::extra:        return tr ("extension");
                    case Role::foreign:      return tr ("note étrangère");
                }
                return {};
            };

            bool missing = false;
            for (const auto& [p, role] : info.tones)
            {
                const int c = count[static_cast<std::size_t> (role)];
                if (c == 0 && role != Role::extra)
                {
                    parts.push_back (trf ("{0} omise", roleName (role)));
                    missing = true;
                }
            }
            for (const Role role : { Role::root, Role::third, Role::fifth, Role::alteredFifth, Role::seventh, Role::extra })
            {
                const int c = count[static_cast<std::size_t> (role)];
                if (c == 2)
                    parts.push_back (trf ("{0} doublée", roleName (role)));
                else if (c == 3)
                    parts.push_back (trf ("{0} triplée", roleName (role)));
            }
            if (count[static_cast<std::size_t> (Role::foreign)] > 0)
                parts.push_back (tr ("soprano hors de l'accord"));
            if (parts.empty())
                return missing ? std::string() : tr ("accord complet");

            std::string text;
            for (std::size_t i = 0; i < parts.size(); ++i)
                text += (i == 0 ? "" : ", ") + parts[i];
            return text;
        }

        PitchClass pc (int note) const noexcept { return PitchClass::fromNote (note, divisions); }

        bool isClose (const std::array<int, 4>& v) const noexcept { return v[3] - v[1] <= divisions; }

        double semis (int steps) const noexcept { return steps * 12.0 / divisions; }

    private:
        int fifth = 7, wholeTone = 2, tritone = 6;
        std::optional<Scale> key;
        std::array<VoiceRange, 4> ranges {};

        Chord converted (const Chord& c) const { return Chord (c.root().convertedTo (divisions), c.quality()); }

        ChordInfo describe (const FourPartChord& input) const
        {
            ChordInfo info;
            const auto chord = converted (input.chord);
            const auto steps = chord.steps();
            const auto& q = chord.quality();
            info.root = chord.root();
            info.soprano = input.soprano;
            info.hasThird = &q != &chords::power5;
            info.diminishedTriad = &q == &chords::diminished;

            for (std::size_t i = 0; i < steps.size(); ++i)
            {
                Role role = Role::extra;
                if (i == 0)
                    role = Role::root;
                else if (&q == &chords::power5)
                    role = Role::fifth;
                else if (i == 1)
                    role = Role::third;
                else if (i == 2)
                    role = steps[i] == fifth ? Role::fifth : Role::alteredFifth;
                else if (i == 3)
                    role = Role::seventh;
                const auto p = chord.root().transposed (steps[i]);
                if (info.roleOf (p) == Role::foreign)
                    info.tones.emplace_back (p, role);
            }
            for (const auto& e : input.extraTones)
            {
                const auto p = e.convertedTo (divisions);
                if (info.roleOf (p) == Role::foreign)
                    info.tones.emplace_back (p, Role::extra);
            }

            info.bass = input.bass ? input.bass->convertedTo (divisions) : info.root;
            if (info.roleOf (info.bass) == Role::foreign)
                info.bass = info.root;
            info.firstInversion = info.roleOf (info.bass) == Role::third;
            info.secondInversion = info.roleOf (info.bass) == Role::fifth && steps.size() == 3;
            return info;
        }

        bool isKeyDominant (const Chord& c) const noexcept
        {
            return key && c.root() == key->tonic().transposed (fifth) && isDominantType (c.quality());
        }

        bool isKeyLeadingToneChord (const Chord& c) const noexcept
        {
            return key && c.root() == key->tonic().transposed (-edo::fromSemitones (1, divisions)) && isDiminishedType (c.quality());
        }

        // Same reading as checkVoiceLeading(): which note is a leading tone, which seventh must fall.
        void findTendencies (std::size_t index, const std::optional<Chord>& next, const Chord& a)
        {
            auto& info = infos[index];
            const auto steps = a.steps();
            const int semitone = edo::fromSemitones (1, divisions);

            if (isDominantType (a.quality()) && steps.size() >= 2)
            {
                const auto lt = a.root().transposed (steps[1]);
                const auto target = a.root().transposed (-fifth);
                bool resolves = false;
                if (! next)
                {
                    resolves = isKeyDominant (a);
                }
                else
                {
                    const bool authentic = next->root() == target && (&a.quality() == &chords::dominant7 || isKeyDominant (a));
                    const bool deceptive = isKeyDominant (a) && next->root() != target && next->pitchClasses().contains (target)
                                           && (next->root() == target.transposed (-edo::fromSemitones (3, divisions))
                                               || next->root() == target.transposed (-edo::fromSemitones (4, divisions)));
                    resolves = authentic || deceptive;
                    info.authentic = authentic;
                }
                if (resolves)
                {
                    info.leadingTone = lt;
                    info.target = target;
                }
            }
            else if (isDiminishedType (a.quality()))
            {
                const auto target = a.root().transposed (semitone);
                if (next ? next->root() == target : isKeyLeadingToneChord (a))
                {
                    info.leadingTone = a.root();
                    info.target = target;
                    info.authentic = next.has_value();
                }
            }

            // The leading tone of the key is never doubled either, even when it does not resolve here.
            if (! info.leadingTone && key && info.roleOf (key->tonic().transposed (-semitone)) != Role::foreign)
                info.keyLeadingTone = key->tonic().transposed (-semitone);

            if (isSeventhChord (a.quality()) && steps.size() >= 4)
            {
                const auto s = a.root().transposed (steps[3]);
                if (! (next && next->pitchClasses().contains (s)))
                    info.seventh = s;
            }
        }

        double chordCost (const ChordInfo& info, const std::array<int, 4>& v, FourPartSpacing spacing) const
        {
            std::array<int, kRoles> count {};
            for (const int note : v)
                ++count[static_cast<std::size_t> (info.roleOf (pc (note)))];
            // An imposed soprano outside the chord does not count as a chord tone.
            auto has = [&] (Role r) { return count[static_cast<std::size_t> (r)]; };

            double cost = 0.0;

            // Completeness.
            for (const auto& [p, role] : info.tones)
            {
                bool present = false;
                for (const int note : v)
                    present = present || pc (note) == p;
                if (present)
                    continue;
                switch (role)
                {
                    case Role::third:        cost += kForbidden; break;
                    case Role::root:         cost += kMissingEssential; break;
                    case Role::seventh:      cost += kMissingEssential; break;
                    case Role::alteredFifth: cost += 200.0; break;
                    case Role::fifth:        cost += 5.0; break;
                    case Role::extra:        cost += 30.0; break;
                    case Role::foreign:      break;
                }
            }

            // Doublings.
            auto extraCopies = [&] (Role r) { return std::max (0, has (r) - 1); };
            cost += extraCopies (Role::root) * (info.secondInversion ? 4.0 : (info.diminishedTriad ? 40.0 : 0.0));
            if (has (Role::root) >= 3)
                cost += 6.0;
            cost += extraCopies (Role::third) * (info.diminishedTriad ? 0.0 : (info.firstInversion ? 6.0 : 12.0));
            cost += extraCopies (Role::fifth) * (info.secondInversion ? 0.0 : 3.0);
            cost += extraCopies (Role::alteredFifth) * 40.0;
            cost += extraCopies (Role::seventh) * 200.0;
            cost += extraCopies (Role::extra) * 40.0;

            for (const auto& lt : { info.leadingTone, info.keyLeadingTone })
            {
                if (! lt)
                    continue;
                int holders = 0;
                for (const int note : v)
                    holders += pc (note) == *lt ? 1 : 0;
                if (holders >= 2)
                    cost += 300.0;
            }

            // Spacing.
            if (v[1] - v[0] > divisions + fifth)
                cost += 20.0;
            const bool close = isClose (v);
            if (spacing == FourPartSpacing::close && ! close)
                cost += 60.0;
            if (spacing == FourPartSpacing::open && close)
                cost += 60.0;

            // Register: stay out of the extremes of each voice.
            const auto r = fourPartRanges();
            for (std::size_t i = 0; i < 4; ++i)
            {
                const double lowComfort = scaled (r[i].low + 3, divisions), highComfort = scaled (r[i].high - 3, divisions);
                if (v[i] < lowComfort) cost += 0.6 * semis (static_cast<int> (lowComfort) - v[i]);
                if (v[i] > highComfort) cost += 0.6 * semis (v[i] - static_cast<int> (highComfort));
            }
            return cost;
        }

        void enumerate (ChordInfo& info, FourPartSpacing spacing, SopranoStart start) const
        {
            info.candidates.clear();
            auto allowed = [&] (int note) { return info.roleOf (pc (note)) != Role::foreign; };

            auto build = [&] (bool strictSpacing)
            {
                for (int b = ranges[0].low; b <= ranges[0].high; ++b)
                {
                    if (pc (b) != info.bass)
                        continue;
                    for (int t = std::max (b + 1, ranges[1].low); t <= ranges[1].high; ++t)
                    {
                        if (! allowed (t))
                            continue;
                        for (int a = std::max (t + 1, ranges[2].low); a <= ranges[2].high; ++a)
                        {
                            if (! allowed (a) || (strictSpacing && a - t > divisions))
                                continue;
                            auto trySoprano = [&] (int s)
                            {
                                if (s <= a || (strictSpacing && s - a > divisions))
                                    return;
                                if (! info.soprano && start != SopranoStart::automatic)
                                {
                                    const auto role = info.roleOf (pc (s));
                                    const bool ok = (start == SopranoStart::octave && role == Role::root)
                                                    || (start == SopranoStart::third && role == Role::third)
                                                    || (start == SopranoStart::fifth && (role == Role::fifth || role == Role::alteredFifth));
                                    if (! ok)
                                        return;
                                }
                                Candidate c;
                                c.notes = { b, t, a, s };
                                c.cost = chordCost (info, c.notes, spacing) + (strictSpacing ? 0.0 : 200.0);
                                if (c.cost < kForbidden)
                                    info.candidates.push_back (c);
                            };
                            if (info.soprano)
                                trySoprano (*info.soprano);
                            else
                                for (int s = std::max (a + 1, ranges[3].low); s <= ranges[3].high; ++s)
                                    if (allowed (s))
                                        trySoprano (s);
                        }
                    }
                }
            };

            build (true);
            if (info.candidates.empty())
                build (false);

            // Keep the cheapest ones: enough variety, bounded work (the dynamic programming is
            // quadratic in the candidates of two neighbouring chords).
            const auto transitions = static_cast<double> (std::max<std::size_t> (1, infos.size() - 1));
            const auto kMax = static_cast<std::size_t> (std::clamp (std::sqrt (2.0e6 / transitions), 60.0, 260.0));
            if (info.candidates.size() > kMax)
            {
                std::nth_element (info.candidates.begin(), info.candidates.begin() + kMax, info.candidates.end(),
                                  [] (const Candidate& x, const Candidate& y) { return x.cost < y.cost; });
                info.candidates.resize (kMax);
            }
        }

        double transition (const ChordInfo& first, const std::array<int, 4>& a, const std::array<int, 4>& b) const
        {
            double cost = 0.0;
            auto isFifth = [&] (int interval) { return interval > 0 && modN (interval, divisions) == fifth; };
            auto isOctave = [&] (int interval) { return modN (interval, divisions) == 0; };

            // Pairs of voices: parallels, hidden fifths / octaves.
            for (int i = 0; i < 4; ++i)
                for (int j = i + 1; j < 4; ++j)
                {
                    const int a1 = a[static_cast<std::size_t> (i)], b1 = a[static_cast<std::size_t> (j)];
                    const int a2 = b[static_cast<std::size_t> (i)], b2 = b[static_cast<std::size_t> (j)];
                    const int moveLow = a2 - a1, moveHigh = b2 - b1;
                    const int before = b1 - a1, after = b2 - a2;
                    const bool bothMove = moveLow != 0 && moveHigh != 0;
                    const bool samePitchClasses = pc (a1) == pc (a2) && pc (b1) == pc (b2);
                    const bool similar = (moveLow > 0) == (moveHigh > 0);
                    if (bothMove && ! samePitchClasses)
                    {
                        if ((isFifth (before) && isFifth (after)) || (isOctave (before) && isOctave (after)))
                        {
                            cost += similar ? kForbidden : 80.0;
                            continue;
                        }
                    }
                    if (i == 0 && j == 3 && bothMove && similar && std::abs (moveHigh) > wholeTone
                        && ((isFifth (after) && ! isFifth (before)) || (isOctave (after) && ! isOctave (before))))
                        cost += 30.0;
                }

            // Overlaps.
            for (std::size_t i = 0; i + 1 < 4; ++i)
                if (b[i] > a[i + 1] || b[i + 1] < a[i])
                    cost += 60.0;

            // Leading tone up to the tonic.
            if (first.leadingTone)
            {
                const auto fifthOfTarget = first.target->transposed (fifth);
                for (std::size_t i = 0; i < 4; ++i)
                {
                    if (pc (a[i]) != *first.leadingTone)
                        continue;
                    if (pc (b[i]) == *first.target && b[i] > a[i] && b[i] - a[i] < divisions / 2)
                        continue;
                    const bool inner = i == 1 || i == 2;
                    if (inner && first.authentic && b[i] < a[i] && pc (b[i]) == fifthOfTarget)
                        cost += 8.0;
                    else
                        cost += inner ? 80.0 : 600.0;
                }
            }

            // Seventh down by step.
            if (first.seventh)
                for (std::size_t i = 0; i < 4; ++i)
                {
                    if (pc (a[i]) != *first.seventh)
                        continue;
                    const int fall = a[i] - b[i];
                    if (! (fall > 0 && fall <= wholeTone))
                        cost += 500.0;
                }

            // Melodic motion: as little as possible in the upper voices, common tones kept.
            static constexpr double weight[4] = { 0.25, 1.0, 1.0, 0.8 };
            int up = 0, down = 0;
            for (std::size_t i = 0; i < 4; ++i)
            {
                const int move = b[i] - a[i];
                const int leap = std::abs (move);
                up += move > 0 ? 1 : 0;
                down += move < 0 ? 1 : 0;
                cost += weight[i] * semis (leap);
                if (leap > divisions)
                    cost += 200.0;
                else if (leap == tritone && tritone * 2 == divisions)
                    cost += 40.0;
                if ((i == 1 || i == 2) && semis (leap) > 5.5)
                    cost += 4.0;
                if (i == 3 && semis (leap) > 7.5)
                    cost += 5.0;
                if ((i == 1 || i == 2) && leap == 0)
                    cost -= 1.5;
            }
            if (up == 4 || down == 4)
                cost += 6.0;
            return cost;
        }
    };

    FourPartSpacing spacingOf (const Writer& w, const std::vector<std::array<int, 4>>& voices)
    {
        bool allClose = true, allOpen = true;
        for (const auto& v : voices)
        {
            const bool close = w.isClose (v);
            allClose = allClose && close;
            allOpen = allOpen && ! close;
        }
        return allClose ? FourPartSpacing::close : (allOpen ? FourPartSpacing::open : FourPartSpacing::automatic);
    }

    std::optional<FourPartRealisation> realise (Writer& writer, const std::vector<FourPartChord>& chords,
                                                const std::optional<Scale>& key, SopranoStart start, FourPartSpacing spacing)
    {
        if (! writer.prepare (start, spacing))
            return std::nullopt;
        double total = 0.0;
        const auto path = writer.bestPath (total);
        if (! path)
            return std::nullopt;

        const int n = writer.divisions;
        FourPartRealisation r;
        r.cost = total;
        std::vector<VoicedChord> check;
        for (std::size_t k = 0; k < path->size(); ++k)
        {
            const auto& info = writer.infos[k];
            const auto& notes = info.candidates[static_cast<std::size_t> ((*path)[k])].notes;
            r.voices.push_back (notes);
            r.doublings.push_back (writer.doublingText (info, notes));
            check.push_back ({ std::vector<int> (notes.begin(), notes.end()),
                               Chord (chords[k].chord.root().convertedTo (n), chords[k].chord.quality()) });
            if (k > 0)
                for (std::size_t v = 1; v < 4; ++v)
                    r.movement += writer.semis (std::abs (notes[v] - r.voices[k - 1][v]));
        }

        r.issues = checkVoiceLeading (check, n, key);
        for (const auto& issue : r.issues)
            (issue.severity == VoiceLeadingSeverity::error ? r.errors : r.warnings) += 1;

        // What the first chord is: the chord tone on top.
        const auto top = writer.pc (r.voices.front()[3]);
        const auto chord = Chord (chords.front().chord.root().convertedTo (n), chords.front().chord.quality());
        const auto steps = chord.steps();
        if (top == chord.root())
            r.start = SopranoStart::octave;
        else if (steps.size() > 1 && top == chord.root().transposed (steps[1]))
            r.start = SopranoStart::third;
        else if (steps.size() > 2 && top == chord.root().transposed (steps[2]))
            r.start = SopranoStart::fifth;
        r.spacing = spacingOf (writer, r.voices);

        std::string label;
        if (r.start != SopranoStart::automatic)
            label = sopranoStartName (r.start);
        else
            label = tr ("soprano libre");
        label += r.spacing == FourPartSpacing::close ? tr (", serrée") : (r.spacing == FourPartSpacing::open ? tr (", large") : tr (", mixte"));
        label[0] = static_cast<char> (label[0] - 'a' + 'A');
        r.label = label;
        return r;
    }
} // namespace

std::array<VoiceRange, 4> fourPartRanges() noexcept
{
    return { VoiceRange { 40, 62 },  // bass E2-D4
             VoiceRange { 48, 67 },  // tenor C3-G4
             VoiceRange { 55, 74 },  // alto G3-D5
             VoiceRange { 60, 79 } }; // soprano C4-G5
}

std::string sopranoStartName (SopranoStart start)
{
    switch (start)
    {
        case SopranoStart::automatic: return {};
        case SopranoStart::octave:    return tr ("position d'octave");
        case SopranoStart::third:     return tr ("position de tierce");
        case SopranoStart::fifth:     return tr ("position de quinte");
    }
    return {};
}

std::optional<FourPartRealisation> realiseFourParts (const std::vector<FourPartChord>& chords, int divisions,
                                                     const FourPartSettings& settings)
{
    if (chords.empty() || divisions <= 0)
        return std::nullopt;
    Writer writer (chords, divisions, settings.key);
    return realise (writer, chords, settings.key, settings.start, settings.spacing);
}

std::vector<FourPartRealisation> fourPartAlternatives (const std::vector<FourPartChord>& chords, int divisions,
                                                       const FourPartSettings& settings, int count)
{
    std::vector<FourPartRealisation> result;
    if (chords.empty() || divisions <= 0 || count <= 0)
        return result;

    Writer writer (chords, divisions, settings.key);
    auto add = [&] (SopranoStart start, FourPartSpacing spacing)
    {
        auto r = realise (writer, chords, settings.key, start, spacing);
        if (! r)
            return;
        for (const auto& other : result)
            if (other.voices == r->voices)
                return;
        result.push_back (std::move (*r));
    };

    add (settings.start, settings.spacing);
    const auto best = std::move (result);
    result.clear();
    // Long pieces: fewer tries (each one is a full pass of the dynamic programming).
    const bool longPiece = chords.size() > 40;
    const auto spacings = longPiece ? std::vector<FourPartSpacing> { settings.spacing }
                                    : std::vector<FourPartSpacing> { FourPartSpacing::close, FourPartSpacing::open };
    for (const auto start : { SopranoStart::octave, SopranoStart::third, SopranoStart::fifth })
        for (const auto spacing : spacings)
        {
            if (settings.start != SopranoStart::automatic && start != settings.start)
                continue;
            if (settings.spacing != FourPartSpacing::automatic && spacing != settings.spacing)
                continue;
            add (start, spacing);
        }

    auto ranked = std::move (result);
    result = best;
    std::stable_sort (ranked.begin(), ranked.end(), [] (const auto& x, const auto& y) { return x.cost < y.cost; });
    for (auto& r : ranked)
    {
        if (static_cast<int> (result.size()) >= count)
            break;
        bool duplicate = false;
        for (const auto& other : result)
            duplicate = duplicate || other.voices == r.voices;
        if (! duplicate)
            result.push_back (std::move (r));
    }
    return result;
}

} // namespace mbox::theory
