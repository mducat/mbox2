#include "mbox/instrument/GuitarVoicing.h"

#include <algorithm>
#include <climits>
#include <utility>

namespace mbox::instrument
{

std::vector<int> GuitarVoicing::pitches (const Fretboard& board) const
{
    std::vector<int> result;
    for (std::size_t s = 0; s < frets.size(); ++s)
        if (frets[s] >= 0)
            result.push_back (board.pitchAt (static_cast<int> (s), frets[s]));
    return result;
}

int GuitarVoicing::lowestFret() const noexcept
{
    int lowest = INT_MAX;
    for (const int f : frets)
        if (f > 0)
            lowest = std::min (lowest, f);
    return lowest == INT_MAX ? 0 : lowest;
}

int GuitarVoicing::highestFret() const noexcept
{
    int highest = 0;
    for (const int f : frets)
        highest = std::max (highest, f);
    return highest;
}

int GuitarVoicing::numSounding() const noexcept
{
    return static_cast<int> (std::count_if (frets.begin(), frets.end(), [] (int f) { return f >= 0; }));
}

std::optional<Fingering> fingerVoicing (const std::vector<int>& frets, int stepsPerOctave)
{
    const int numStrings = static_cast<int> (frets.size());
    const auto fretOf = [&] (int s) { return frets[static_cast<std::size_t> (s)]; };

    std::vector<int> pressed; // strings, by fret then from the lowest string
    for (int s = 0; s < numStrings; ++s)
        if (fretOf (s) > 0)
            pressed.push_back (s);
    std::stable_sort (pressed.begin(), pressed.end(), [&] (int a, int b) { return fretOf (a) < fretOf (b); });

    Fingering result;
    result.fingers.assign (frets.size(), 0);
    if (pressed.empty())
        return result;

    const int lowest = fretOf (pressed.front());
    std::vector<int> onLowest;
    for (const int s : pressed)
        if (fretOf (s) == lowest)
            onLowest.push_back (s);

    bool neighbours = false, openAbove = false;
    for (std::size_t i = 1; i < onLowest.size(); ++i)
        neighbours = neighbours || onLowest[i] == onLowest[i - 1] + 1;
    for (int s = onLowest.front(); s < numStrings; ++s)
        openAbove = openAbove || fretOf (s) == 0;

    const bool useBarre = onLowest.size() > 1 && ! openAbove && (pressed.size() > 4 || neighbours);
    int previous = 0;
    std::size_t next = 0;
    if (useBarre)
    {
        result.barre = Barre { lowest, onLowest.front(), onLowest.back() };
        for (const int s : onLowest)
            result.fingers[static_cast<std::size_t> (s)] = 1;
        previous = result.fingersUsed = 1;
        next = onLowest.size();
    }
    if (static_cast<int> (pressed.size() - next) > 4 - previous)
        return std::nullopt;

    // One finger per (12-TET) fret of the position, kept low enough for the notes still to be pressed.
    for (; next < pressed.size(); ++next)
    {
        const int s = pressed[next];
        const int reach = 1 + (fretOf (s) - lowest) * 12 / std::max (1, stepsPerOctave);
        const int stillToPress = static_cast<int> (pressed.size() - next) - 1;
        previous = std::max (previous + 1, std::min (reach, 4 - stillToPress));
        result.fingers[static_cast<std::size_t> (s)] = previous;
        ++result.fingersUsed;
    }
    return result;
}

namespace
{
    struct Search
    {
        const Fretboard& board;
        const std::vector<int>& classes;
        std::optional<int> bass;
        const VoicingOptions& options;
        int n;
        int windowStart = 1;
        int windowEnd = 1;
        std::vector<int> current;
        std::vector<std::vector<int>> found;

        bool isChordTone (int pitch) const
        {
            return std::find (classes.begin(), classes.end(), wrap (pitch, n)) != classes.end();
        }

        void accept()
        {
            const int numStrings = board.numStrings();
            int sounding = 0, first = -1, last = -1;
            int lowestPitch = INT_MAX;
            unsigned covered = 0;
            std::vector<bool> coveredClass (classes.size(), false);

            for (int s = 0; s < numStrings; ++s)
            {
                const int f = current[static_cast<std::size_t> (s)];
                if (f < 0)
                    continue;
                ++sounding;
                if (first < 0) first = s;
                last = s;
                const int p = board.pitchAt (s, f);
                lowestPitch = std::min (lowestPitch, p);
                for (std::size_t c = 0; c < classes.size(); ++c)
                    if (! coveredClass[c] && wrap (classes[c], n) == wrap (p, n))
                    {
                        coveredClass[c] = true;
                        ++covered;
                    }
            }

            if (covered != classes.size())
                return;
            if (sounding < std::min (options.minSounding, numStrings))
                return;
            if (options.contiguous && last - first + 1 != sounding)
                return;
            if (bass && wrap (lowestPitch, n) != wrap (*bass, n))
                return;
            if (const auto fingering = fingerVoicing (current, n); ! fingering || fingering->fingersUsed > options.maxFingers)
                return;

            found.push_back (current);
        }

        /** `started` / `ended`: strings already sound, and one was muted after them. `onStart`: a note is on the first fret of the window. */
        void recurse (int string, bool started, bool ended, bool onStart)
        {
            if (string == board.numStrings())
            {
                // Shapes that do not use the first fret belong to a later window; those without any fret, to the first one.
                if (onStart || (windowStart == 1 && std::all_of (current.begin(), current.end(), [] (int f) { return f <= 0; })))
                    accept();
                return;
            }

            auto& slot = current[static_cast<std::size_t> (string)];

            slot = -1;
            recurse (string + 1, started, started, onStart);
            if (ended && options.contiguous)
                return;

            if (options.allowOpenStrings && isChordTone (board.pitchAt (string, 0)))
            {
                slot = 0;
                recurse (string + 1, true, ended, onStart);
            }

            for (int f = std::max (1, windowStart); f <= std::min (windowEnd, board.numFrets()); ++f)
                if (isChordTone (board.pitchAt (string, f)))
                {
                    slot = f;
                    recurse (string + 1, true, ended, onStart || f == windowStart);
                }

            slot = -1;
        }
    };

    int score (const GuitarVoicing& v, int numStrings, int stepsPerOctave)
    {
        const auto fingering = fingerVoicing (v.frets, stepsPerOctave);
        const int muted = numStrings <= 4 ? 12 : 2; // a ukulele is played on all its strings
        return v.highestFret() * 3 * 12 / stepsPerOctave + (numStrings - v.numSounding()) * muted + (fingering ? fingering->fingersUsed : 5);
    }
} // namespace

std::vector<GuitarVoicing> findVoicings (const Fretboard& board,
                                         const std::vector<int>& pitchClasses,
                                         std::optional<int> bassClass,
                                         const VoicingOptions& options)
{
    if (pitchClasses.empty() || board.numStrings() == 0)
        return {};

    const int n = board.stepsPerOctave();
    const int span = std::max (1, pitchFromTwelveTet (options.maxSpan, n));
    const int maxStart = std::max (1, pitchFromTwelveTet (options.maxFret, n));

    // Deduplicated pitch classes; a chord with more classes than strings cannot be played.
    std::vector<int> classes;
    for (const int pc : pitchClasses)
        if (std::find (classes.begin(), classes.end(), wrap (pc, n)) == classes.end())
            classes.push_back (wrap (pc, n));
    if (static_cast<int> (classes.size()) > board.numStrings())
        return {};

    Search search { board, classes, bassClass, options, n, 1, 1, {}, {} };
    search.current.assign (static_cast<std::size_t> (board.numStrings()), -1);

    for (int start = 1; start <= maxStart; ++start)
    {
        search.windowStart = start;
        search.windowEnd = start + span - 1;
        search.recurse (0, false, false, false);
    }

    std::sort (search.found.begin(), search.found.end());
    search.found.erase (std::unique (search.found.begin(), search.found.end()), search.found.end());

    std::vector<GuitarVoicing> result;
    result.reserve (search.found.size());
    for (auto& frets : search.found)
        result.push_back ({ std::move (frets) });

    const int numStrings = board.numStrings();
    std::vector<std::pair<int, GuitarVoicing>> ranked;
    ranked.reserve (result.size());
    for (auto& v : result)
    {
        const int s = score (v, numStrings, n);
        ranked.emplace_back (s, std::move (v));
    }
    std::stable_sort (ranked.begin(), ranked.end(), [] (const auto& a, const auto& b) {
        if (a.first != b.first)
            return a.first < b.first;
        return a.second.lowestFret() < b.second.lowestFret();
    });
    for (std::size_t i = 0; i < ranked.size(); ++i)
        result[i] = std::move (ranked[i].second);

    if (result.size() > options.maxResults)
        result.resize (options.maxResults);
    return result;
}

} // namespace mbox::instrument
