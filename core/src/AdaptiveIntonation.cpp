#include "mbox/theory/AdaptiveIntonation.h"

#include <algorithm>
#include <cmath>

namespace mbox::theory::ji
{

namespace
{
    // Beyond 7/6 the partials that meet are too high and too soft for their beats to be heard.
    constexpr std::int64_t kSimplestProduct = 42;

    double octaveFree (double cents) noexcept
    {
        const double c = std::fmod (cents, 1200.0);
        return c < 0.0 ? c + 1200.0 : c;
    }

    /** Nearest representative of an octave-free difference, in [-600, 600]. */
    double nearestOctave (double cents) noexcept
    {
        return cents - 1200.0 * std::round (cents / 1200.0);
    }

    double pointCents (const LatticePoint& p) { return p.ratio().cents(); }
} // namespace

bool canAdapt (const Tuning& tuning) noexcept
{
    return std::abs (tuning.periodCents() - 1200.0) < 1.0e-6;
}

std::vector<ChordIntonation> adaptProgression (const Tuning& tuning, const std::vector<IntonedInput>& chords,
                                               int primeLimit, Anchor anchor)
{
    std::vector<ChordIntonation> out (chords.size());
    if (! canAdapt (tuning))
        return out;

    if (anchor == Anchor::heldNotes)
    {
        std::vector<std::vector<int>> notes;
        std::vector<int> roots;
        std::vector<std::size_t> places; // progressionDrift skips the chords without notes
        for (std::size_t i = 0; i < chords.size(); ++i)
            if (! chords[i].notes.empty())
            {
                notes.push_back (chords[i].notes);
                roots.push_back (chords[i].root);
                places.push_back (i);
            }
        auto steps = progressionDrift (tuning, notes, roots, primeLimit);
        for (std::size_t k = 0; k < steps.size() && k < places.size(); ++k)
        {
            auto& result = out[places[k]];
            result.rootCents = result.driftCents = steps[k].driftCents;
            result.chord = std::move (steps[k].chord);
        }
        return out;
    }

    for (std::size_t i = 0; i < chords.size(); ++i)
    {
        if (chords[i].notes.empty())
            continue;
        // A chord that comes back is read once.
        const auto same = std::find_if (chords.begin(), chords.begin() + static_cast<std::ptrdiff_t> (i),
                                        [&] (const IntonedInput& c) { return c.root == chords[i].root && c.notes == chords[i].notes; });
        if (const auto at = static_cast<std::size_t> (same - chords.begin()); at < i)
        {
            out[i] = out[at];
            continue;
        }

        auto& result = out[i];
        result.chord = interpretChord (tuning, chords[i].notes, primeLimit, chords[i].root);

        // Every pitch class counts once, however many times it is doubled.
        double sum = 0.0;
        std::vector<int> seen;
        for (const auto& n : result.chord.notes)
        {
            const int pc = tuning.pitchClassOf (n.note).value();
            if (std::find (seen.begin(), seen.end(), pc) != seen.end())
                continue;
            seen.push_back (pc);
            sum += n.errorCents;
        }
        result.rootCents = sum / static_cast<double> (seen.size());
    }
    return out;
}

double centsFor (const Tuning& tuning, const ChordIntonation& intonation, int note)
{
    if (intonation.empty())
        return 0.0;

    const int pc = tuning.pitchClassOf (note).value();
    for (const auto& n : intonation.chord.notes)
        if (tuning.pitchClassOf (n.note).value() == pc)
            return intonation.rootCents - n.errorCents;
    if (pc == tuning.pitchClassOf (intonation.chord.rootNote).value())
        return intonation.rootCents; // the root of a rootless voicing

    const double fromRoot = octaveFree (tuning.centsFromMiddleC (note) - tuning.centsFromMiddleC (intonation.chord.rootNote));
    double best = 0.0, bestCost = 0.0;
    bool found = false;
    for (const auto& p : candidatesFor (fromRoot, 5, 30.0, 8))
    {
        const double move = nearestOctave (pointCents (p) - fromRoot);
        double cost = std::abs (move) / 5.0;
        for (const auto& n : intonation.chord.notes)
            cost += (p - n.point).height() / static_cast<double> (intonation.chord.notes.size());
        if (! found || cost < bestCost)
        {
            found = true;
            bestCost = cost;
            best = move;
        }
    }
    return intonation.rootCents + best; // no simple ratio near: moves with the chord
}

double beatsPerSecond (const Tuning& tuning, const ChordIntonation& intonation, const Beating& interval, double amount)
{
    const auto hz = [&] (int note) { return tuning.frequencyOf (note) * std::exp2 (amount * centsFor (tuning, intonation, note) / 1200.0); };
    return std::abs (static_cast<double> (interval.ratio.num) * hz (interval.low) - static_cast<double> (interval.ratio.den) * hz (interval.high));
}

std::optional<Beating> fastestBeating (const Tuning& tuning, const ChordIntonation& intonation, double amount)
{
    std::optional<Beating> fastest;
    const auto& notes = intonation.chord.notes;
    for (std::size_t i = 0; i < notes.size(); ++i)
        for (std::size_t j = i + 1; j < notes.size(); ++j)
        {
            const auto ratio = notes[j].ratio / notes[i].ratio;
            if (ratio.num * ratio.den > kSimplestProduct)
                continue;
            Beating b { notes[i].note, notes[j].note, ratio, 0.0 };
            b.perSecond = beatsPerSecond (tuning, intonation, b, amount);
            if (! fastest || b.perSecond > fastest->perSecond)
                fastest = b;
        }
    return fastest;
}

} // namespace mbox::theory::ji
