#include "mbox/theory/PianoPractice.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace mbox::theory::practice
{

namespace
{
    constexpr int kReach = 14;     // a ninth: what a hand spans
    constexpr int kMiddleC = 60;

    bool together (double a, double b) noexcept { return std::abs (a - b) < kTogether; }

    void giveHands (std::vector<Note>& notes)
    {
        const auto has = [&] (Part p) { return std::any_of (notes.begin(), notes.end(), [p] (const Note& n) { return n.part == p; }); };
        const bool melody = has (Part::melody), bass = has (Part::bass);

        for (auto& n : notes)
            n.hand = n.part == Part::bass ? Hand::left : Hand::right;

        double melodyUntil = -1.0; // end of the melody notes started so far
        for (std::size_t first = 0; first < notes.size();)
        {
            auto last = first;
            while (last < notes.size() && together (notes[last].start, notes[first].start))
                ++last;

            int lowestChord = 128, highestChord = -1, lowest = 128;
            for (auto i = first; i < last; ++i)
            {
                const auto& n = notes[i];
                if (n.part == Part::melody)
                    melodyUntil = std::max (melodyUntil, n.end);
                else
                    lowest = std::min (lowest, n.key);
                if (n.part == Part::chords)
                {
                    lowestChord = std::min (lowestChord, n.key);
                    highestChord = std::max (highestChord, n.key);
                }
            }
            const bool rightIsBusy = melodyUntil > notes[first].start + kTogether;

            for (auto i = first; i < last; ++i)
            {
                auto& n = notes[i];
                if (n.part != Part::chords)
                    continue;
                bool right = false;
                if (melody)
                    right = (! rightIsBusy && lowestChord >= kMiddleC) || n.key - lowest > kReach;
                else if (bass)
                    right = true;
                else
                    right = highestChord - lowestChord <= 12 ? lowestChord + highestChord >= 2 * kMiddleC : n.key >= kMiddleC;
                n.hand = right ? Hand::right : Hand::left;
            }
            first = last;
        }
    }
} // namespace

std::vector<Note> prepare (std::vector<Note> notes)
{
    std::erase_if (notes, [] (const Note& n) { return n.key < 0 || n.key > 127; });
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b) { return a.start < b.start; });
    // Notes struck together get the same time, so that the order is by key within a chord.
    for (std::size_t i = 1; i < notes.size(); ++i)
        if (together (notes[i].start, notes[i - 1].start))
            notes[i].start = notes[i - 1].start;
    std::stable_sort (notes.begin(), notes.end(), [] (const Note& a, const Note& b)
    {
        return a.start != b.start ? a.start < b.start : a.key < b.key;
    });

    std::vector<Note> out;
    std::vector<int> lastOfKey (128, -1);
    for (const auto& n : notes)
    {
        auto& before = lastOfKey[static_cast<std::size_t> (n.key)];
        if (before >= 0)
        {
            auto& previous = out[static_cast<std::size_t> (before)];
            if (previous.start == n.start)
            {
                // The melody or the bass keeps the note it shares with the chord.
                const double end = std::max (previous.end, n.end);
                const float velocity = std::max (previous.velocity, n.velocity);
                if (previous.part == Part::chords)
                    previous = n;
                previous.end = end;
                previous.velocity = velocity;
                continue;
            }
            previous.end = std::min (previous.end, n.start);
        }
        before = static_cast<int> (out.size());
        out.push_back (n);
    }
    giveHands (out);
    return out;
}

bool plays (Hands hands, Hand hand) noexcept
{
    return hands == Hands::both || (hands == Hands::right) == (hand == Hand::right);
}

double toleranceSeconds (double speed) noexcept
{
    const double s = std::max (0.01, speed);
    return s * std::clamp (0.15 / std::sqrt (s), 0.12, 0.4);
}

Run::Run (std::vector<Note> preparedNotes, Settings s) : all (std::move (preparedNotes)), results (all.size()), settings (s)
{
    for (std::size_t i = 0; i < all.size(); ++i)
        if (plays (settings.hands, all[i].hand) && all[i].start > settings.from - kTogether && all[i].start < settings.to - kTogether)
        {
            results[i].verdict = Verdict::pending;
            ++asked;
        }
    findStep();
}

bool Run::matches (const Note& n, int key) const noexcept
{
    return n.key == key || (! settings.exactOctave && (n.key - key) % 12 == 0);
}

void Run::findStep()
{
    const auto isPending = [&] (std::size_t i) { return results[i].verdict == Verdict::pending; };
    while (stepBegin < all.size() && ! isPending (stepBegin))
        ++stepBegin;
    stepEnd = stepBegin;
    while (stepEnd < all.size() && together (all[stepEnd].start, all[stepBegin].start))
        ++stepEnd;
}

Run::Strike Run::strike (int key, double time)
{
    int best = -1;
    if (settings.waits)
    {
        bool alreadyRight = false;
        // From the start of the step, whose first notes may be right already.
        for (auto i = stepBegin; i > 0 && stepBegin < all.size() && together (all[i - 1].start, all[stepBegin].start); --i)
            alreadyRight = alreadyRight || (results[i - 1].verdict == Verdict::hit && matches (all[i - 1], key));
        for (auto i = stepBegin; i < stepEnd; ++i)
        {
            if (! matches (all[i], key))
                continue;
            if (results[i].verdict == Verdict::hit)
                alreadyRight = true;
            // In any octave, the exact key first.
            else if (results[i].verdict == Verdict::pending && (best < 0 || all[i].key == key))
                best = static_cast<int> (i);
        }
        if (best < 0 && (alreadyRight || stepBegin >= all.size()))
            return {};
    }
    else
    {
        double bestDistance = 1.0e9;
        for (std::size_t i = 0; i < all.size() && all[i].start <= time + settings.tolerance; ++i)
        {
            const auto& n = all[i];
            if (results[i].verdict != Verdict::pending || ! matches (n, key) || time > n.start + n.rollDelay + settings.tolerance)
                continue;
            // The right key is worth more than its octave, however close.
            const double distance = std::abs (time - n.start) + (n.key == key ? 0.0 : 1.0e3);
            if (distance < bestDistance)
            {
                bestDistance = distance;
                best = static_cast<int> (i);
            }
        }
        if (best < 0 && (time < settings.from - settings.tolerance || time > settings.to + settings.tolerance))
            return {};
    }

    played = true;
    if (best < 0)
    {
        ++wrong;
        if (settings.waits)
            for (auto i = stepBegin; i < stepEnd; ++i)
                results[i].clean = results[i].verdict == Verdict::hit && results[i].clean;
        return { Answer::wrong, -1 };
    }

    auto& r = results[static_cast<std::size_t> (best)];
    const auto& n = all[static_cast<std::size_t> (best)];
    r.verdict = Verdict::hit;
    r.quality = 1.0;
    if (settings.waits)
    {
        findStep();
    }
    else
    {
        // Rolling a chord is not being late.
        r.offset = time - n.start;
        if (r.offset > 0.0)
            r.offset = std::max (0.0, r.offset - n.rollDelay);
        const double inTime = settings.tolerance / 3.0;
        r.quality = std::clamp (1.0 - 0.5 * (std::abs (r.offset) - inTime) / (settings.tolerance - inTime), 0.5, 1.0);
    }
    return { Answer::right, best };
}

void Run::advance (double time)
{
    if (settings.waits)
        return;
    for (std::size_t i = 0; i < all.size() && all[i].start < time; ++i)
        if (results[i].verdict == Verdict::pending && all[i].start + all[i].rollDelay + settings.tolerance < time)
            results[i].verdict = Verdict::missed;
}

std::optional<double> Run::waitsAt() const noexcept
{
    if (! settings.waits || stepBegin >= all.size())
        return std::nullopt;
    return all[stepBegin].start;
}

std::vector<int> Run::expected() const
{
    std::vector<int> out;
    if (settings.waits)
        for (auto i = stepBegin; i < stepEnd; ++i)
            if (results[i].verdict == Verdict::pending)
                out.push_back (static_cast<int> (i));
    return out;
}

int Run::count (Verdict v) const noexcept
{
    return static_cast<int> (std::count_if (results.begin(), results.end(), [v] (const Result& r) { return r.verdict == v; }));
}

int Run::cleanCount() const noexcept
{
    return static_cast<int> (std::count_if (results.begin(), results.end(), [] (const Result& r) { return r.verdict == Verdict::hit && r.clean; }));
}

double Run::meanOffset() const noexcept
{
    double sum = 0.0;
    for (const auto& r : results)
        sum += r.verdict == Verdict::hit ? r.offset : 0.0;
    return sum / std::max (1, count (Verdict::hit));
}

double Run::score() const noexcept
{
    double points = 0.0;
    for (const auto& r : results)
        points += r.verdict == Verdict::hit ? r.quality : 0.0;
    return asked > 0 ? 100.0 * points / (asked + wrong) : 0.0;
}

} // namespace mbox::theory::practice
