#include "mbox/instrument/ChordFretting.h"

#include "mbox/theory/ChordTones.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <map>
#include <tuple>

namespace mbox::instrument
{

namespace
{
    bool contains (const std::vector<int>& values, int value)
    {
        return std::find (values.begin(), values.end(), value) != values.end();
    }

    /** `v` is `better` with some strings muted. */
    bool onlyMutes (const GuitarVoicing& v, const GuitarVoicing& better)
    {
        for (std::size_t s = 0; s < v.frets.size(); ++s)
            if (v.frets[s] >= 0 && v.frets[s] != better.frets[s])
                return false;
        return true;
    }

    std::vector<int> soundingClasses (const Fretboard& board, const GuitarVoicing& v)
    {
        auto classes = v.pitches (board);
        for (auto& p : classes)
            p = wrap (p, board.stepsPerOctave());
        return classes;
    }

    int lowestClass (const Fretboard& board, const GuitarVoicing& v)
    {
        const auto pitches = v.pitches (board);
        return pitches.empty() ? -1 : wrap (*std::min_element (pitches.begin(), pitches.end()), board.stepsPerOctave());
    }

    /** The bass a shape must have: none on a re-entrant instrument (the ukulele), whose first string is not the lowest. */
    std::optional<int> bassFor (const Fretboard& board, const FrettingRequest& request)
    {
        const auto& open = board.openPitches();
        const bool reentrant = ! open.empty() && *std::min_element (open.begin(), open.end()) < open.front();
        return reentrant ? std::nullopt : request.bass;
    }

    /** Muted strings between two that sound. */
    int innerMutes (const GuitarVoicing& v)
    {
        const auto sounds = [] (int f) { return f >= 0; };
        const auto first = std::find_if (v.frets.begin(), v.frets.end(), sounds);
        const auto last = std::find_if (v.frets.rbegin(), v.frets.rend(), sounds).base();
        return first < last ? static_cast<int> (std::count (first, last, -1)) : 0;
    }

    /** frettedShapes for a request with written notes. */
    std::vector<FrettedChord> shapesNearWritten (const Fretboard& board, const FrettingRequest& request, std::size_t maxShapes)
    {
        const int n = board.stepsPerOctave();
        const auto askedBass = bassFor (board, request);
        std::vector<std::optional<int>> basses { askedBass };
        if (askedBass)
            basses.push_back (std::nullopt);

        VoicingOptions options;
        options.contiguous = false;
        options.minSounding = std::min (options.minSounding, static_cast<int> (request.written.size()));
        options.maxResults = std::numeric_limits<std::size_t>::max(); // the closest shape can be far from the easiest

        std::vector<FrettedChord> result;
        for (const auto& bass : basses)
        {
            for (std::size_t numDropped = 0; numDropped <= request.droppable.size(); ++numDropped)
            {
                const std::vector<int> dropped (request.droppable.begin(), request.droppable.begin() + static_cast<std::ptrdiff_t> (numDropped));
                auto classes = request.classes;
                std::erase_if (classes, [&] (int c) { return contains (dropped, c); });
                for (auto& v : findVoicings (board, classes, bass, options))
                {
                    const bool bassKept = ! askedBass || lowestClass (board, v) == wrap (*askedBass, n);
                    const int distance = writtenDistance (v.pitches (board), request.written, n);
                    result.push_back ({ std::move (v), dropped, bassKept, false, distance });
                }
            }
            if (! result.empty())
                break;
        }

        // Among equally close shapes: no muted string in the middle, then the easiest (the order of findVoicings).
        std::stable_sort (result.begin(), result.end(), [] (const FrettedChord& a, const FrettedChord& b)
        {
            return a.distance != b.distance ? a.distance < b.distance : innerMutes (a.voicing) < innerMutes (b.voicing);
        });
        if (result.size() > maxShapes)
            result.resize (maxShapes);
        return result;
    }

    /** The shapes to choose from for one chord, never empty. */
    using Choices = std::vector<FrettedChord>;

    /**
        One shape per chord, for the easiest shapes and the smallest moves of the
        hand over the whole progression. The notes decide where the hand plays:
        looking only at the previous chord would leave it high on the neck.
    */
    std::vector<FrettedChord> easiestPath (const Fretboard& board, const std::vector<Choices>& chords)
    {
        const int n = board.stepsPerOctave();
        const auto effort = [&] (const GuitarVoicing& v)
        {
            const auto fingering = fingerVoicing (v.frets, n);
            return v.highestFret() * 12 / n + 4 * innerMutes (v) + (fingering ? fingering->fingersUsed : 5);
        };
        const auto move = [&] (const GuitarVoicing& a, const GuitarVoicing& b)
        {
            const int from = a.lowestFret(), to = b.lowestFret();
            return from == 0 || to == 0 ? 0 : 2 * std::abs (to - from) * 12 / n; // an open shape needs no position
        };

        struct Step { int cost = 0; std::size_t previous = 0; };
        std::vector<std::vector<Step>> steps;
        for (std::size_t c = 0; c < chords.size(); ++c)
        {
            auto& row = steps.emplace_back();
            for (const auto& shape : chords[c])
            {
                Step best;
                if (c > 0)
                {
                    best.cost = std::numeric_limits<int>::max();
                    for (std::size_t i = 0; i < chords[c - 1].size(); ++i)
                        if (const int cost = steps[c - 1][i].cost + move (chords[c - 1][i].voicing, shape.voicing); cost < best.cost)
                            best = { cost, i };
                }
                best.cost += effort (shape.voicing);
                row.push_back (best);
            }
        }

        std::vector<FrettedChord> path (chords.size());
        std::size_t at = 0;
        for (std::size_t c = chords.size(); c-- > 0;)
        {
            if (c + 1 == chords.size())
                at = static_cast<std::size_t> (std::min_element (steps[c].begin(), steps[c].end(), [] (const Step& a, const Step& b) { return a.cost < b.cost; }) - steps[c].begin());
            path[c] = chords[c][at];
            at = steps[c][at].previous;
        }
        return path;
    }
} // namespace

std::string FrettingRequest::degreeOf (int pitchClass, int stepsPerOctave) const
{
    for (const auto& [step, name] : degrees)
        if (wrap (step, stepsPerOctave) == wrap (pitchClass, stepsPerOctave))
            return name;
    return {};
}

FrettingRequest frettingRequest (const theory::Chord& chord, const std::vector<int>& notes,
                                 const std::vector<int>& omitted, std::vector<int> chosen)
{
    using theory::ToneRole;
    const int n = chord.divisions();
    const int root = chord.root().value();

    FrettingRequest request;
    request.chosen = std::move (chosen);
    if (! notes.empty())
        request.bass = wrap (notes.front(), n);

    std::vector<int> leftOut;
    for (const int step : omitted)
        leftOut.push_back (wrap (step, n));

    // A voicing converted from 12-TET can miss a tone of the chord by a step (in 31-TET a Gb rounded to F#
    // in an Eb minor): it is that tone, not another note to play next to it.
    std::vector<int> voiced = notes;
    if (n > theory::kDefaultDivisions)
    {
        const auto semitone = [n] (int step) { return wrap (theory::edo::convert (step, n, theory::kDefaultDivisions), theory::kDefaultDivisions); };
        const auto steps = chord.steps();
        const auto heard = [&] (int step) { return std::any_of (notes.begin(), notes.end(), [&] (int note) { return wrap (note - root, n) == step; }); };
        for (auto& note : voiced)
        {
            const int step = wrap (note - root, n);
            for (const int s : steps)
                if (const int tone = wrap (s, n); tone != step && std::abs (tone - step) == 1 && semitone (tone) == semitone (step) && ! heard (tone)
                                                  && std::none_of (steps.begin(), steps.end(), [&] (int other) { return wrap (other, n) == step; }))
                {
                    note += tone - step;
                    break;
                }
        }
        if (request.bass)
            request.bass = wrap (voiced.front(), n);
    }

    const auto tones = theory::chordTones (chord, voiced, omitted);
    for (const auto& t : tones)
        if (t.present || ! contains (leftOut, wrap (t.step, n)))
        {
            const int pc = wrap (root + t.step, n);
            request.classes.push_back (pc);
            request.degrees.emplace_back (pc, t.degree);
        }

    for (const auto role : { ToneRole::Fifth, ToneRole::Eleventh, ToneRole::Ninth, ToneRole::Root })
        for (const auto& t : tones)
            if (const int pc = wrap (root + t.step, n); t.role == role && t.optional && contains (request.classes, pc) && pc != request.bass)
                request.droppable.push_back (pc);
    return request;
}

int writtenDistance (std::vector<int> played, std::vector<int> written, int stepsPerOctave)
{
    if (played.empty() || written.empty())
        return 0;
    constexpr int kLeftOut = 6, kAdded = 4, kOctave = 8, kTop = 4, kBass = 3, kWholeOctave = 14;
    std::sort (played.begin(), played.end());
    std::sort (written.begin(), written.end());

    int best = std::numeric_limits<int>::max();
    for (int octaves = -3; octaves <= 3; ++octaves)
    {
        const int shift = octaves * stepsPerOctave;
        // Cheapest way to pair the notes in order: costs[p] for the written notes read so far and the first p played ones.
        std::vector<int> costs (played.size() + 1);
        for (std::size_t p = 0; p < costs.size(); ++p)
            costs[p] = static_cast<int> (p) * kAdded;
        for (const int note : written)
        {
            int diagonal = costs[0];
            costs[0] += kLeftOut;
            for (std::size_t p = 1; p < costs.size(); ++p)
            {
                const int move = std::abs (played[p - 1] - note - shift);
                // Only the same tone in another octave is a move: another tone, even next to it, is not the written note.
                const int paired = diagonal + (move % stepsPerOctave == 0 ? move / stepsPerOctave * kOctave : kLeftOut + kAdded);
                diagonal = costs[p];
                costs[p] = std::min ({ paired, costs[p] + kLeftOut, costs[p - 1] + kAdded });
            }
        }
        best = std::min (best, costs.back() + std::abs (octaves) * kWholeOctave
                                   + (played.back() != written.back() + shift ? kTop : 0)
                                   + (played.front() != written.front() + shift ? kBass : 0));
    }
    return best;
}

std::vector<FrettedChord> frettedShapes (const Fretboard& board, const FrettingRequest& request, std::size_t maxShapes)
{
    if (! request.written.empty())
        return shapesNearWritten (board, request, maxShapes);

    const auto askedBass = bassFor (board, request);
    std::vector<std::optional<int>> basses { askedBass };
    if (askedBass)
        basses.push_back (std::nullopt);

    VoicingOptions options;
    options.maxResults = 400; // most are the same shapes with fewer strings
    for (const auto& bass : basses)
        for (std::size_t numDropped = 0; numDropped <= request.droppable.size(); ++numDropped)
        {
            const std::vector<int> dropped (request.droppable.begin(), request.droppable.begin() + static_cast<std::ptrdiff_t> (numDropped));
            auto classes = request.classes;
            std::erase_if (classes, [&] (int c) { return contains (dropped, c); });

            for (const bool contiguous : { true, false })
            {
                options.contiguous = contiguous;
                std::vector<FrettedChord> result;
                for (auto& v : findVoicings (board, classes, bass, options))
                {
                    if (result.size() >= maxShapes)
                        break;
                    if (std::any_of (result.begin(), result.end(), [&] (const FrettedChord& better) { return onlyMutes (v, better.voicing); }))
                        continue;
                    const bool bassKept = ! askedBass || lowestClass (board, v) == wrap (*askedBass, board.stepsPerOctave());
                    result.push_back ({ std::move (v), dropped, bassKept, false, 0 });
                }
                if (! result.empty())
                    return result;
            }
        }
    return {};
}

bool chosenShapeFits (const Fretboard& board, const FrettingRequest& request)
{
    const GuitarVoicing shape { request.chosen };
    if (static_cast<int> (shape.frets.size()) != board.numStrings() || shape.numSounding() == 0
        || std::any_of (shape.frets.begin(), shape.frets.end(), [&] (int f) { return f < -1 || f > board.numFrets(); }))
        return false;

    const auto sounding = soundingClasses (board, shape);
    const int n = board.stepsPerOctave();
    std::vector<int> classes;
    for (const int c : request.classes)
        classes.push_back (wrap (c, n));

    return std::all_of (sounding.begin(), sounding.end(), [&] (int c) { return contains (classes, c); })
        && std::all_of (classes.begin(), classes.end(), [&] (int c) { return contains (sounding, c) || contains (request.droppable, c); });
}

std::vector<std::optional<FrettedChord>> fretProgression (const Fretboard& board, const std::vector<FrettingRequest>& requests)
{
    std::vector<std::optional<FrettedChord>> result;
    // The same chords come back all along a piece.
    std::map<std::tuple<std::vector<int>, int, std::vector<int>>, std::vector<FrettedChord>> known;
    int previous = -1;

    // With written notes: the equally close shapes of each playable chord, chosen together at the end.
    std::vector<Choices> choices;
    std::vector<std::size_t> choiceOf; // index in `result` of each one
    const bool followsNotes = std::any_of (requests.begin(), requests.end(), [] (const auto& r) { return ! r.written.empty(); });

    for (const auto& request : requests)
    {
        auto& fretted = result.emplace_back();
        if (request.classes.empty())
            continue;

        auto key = std::tuple { request.classes, request.bass.value_or (-1), request.written };
        auto it = known.find (key);
        if (it == known.end())
            it = known.emplace (std::move (key), frettedShapes (board, request)).first;
        const auto& shapes = it->second;

        if (chosenShapeFits (board, request))
        {
            FrettedChord shape { GuitarVoicing { request.chosen }, {}, true, true, 0 };
            shape.distance = writtenDistance (shape.voicing.pitches (board), request.written, board.stepsPerOctave());
            const auto sounding = soundingClasses (board, shape.voicing);
            for (const int c : request.classes)
                if (! contains (sounding, wrap (c, board.stepsPerOctave())))
                    shape.dropped.push_back (c);
            const auto bass = bassFor (board, request);
            shape.bassKept = ! bass || lowestClass (board, shape.voicing) == wrap (*bass, board.stepsPerOctave());
            // A shape over another bass was picked for another inversion, unless no shape has this bass.
            if (shape.bassKept || shapes.empty() || ! shapes.front().bassKept)
                fretted = std::move (shape);
        }

        if (followsNotes)
        {
            if (fretted)
                choices.push_back ({ *fretted });
            else if (! shapes.empty())
                choices.emplace_back (shapes.begin(), std::find_if (shapes.begin(), shapes.end(), [&] (const auto& s) { return s.distance != shapes.front().distance; }));
            else
                continue;
            choiceOf.push_back (result.size() - 1);
            continue;
        }

        if (! fretted && ! shapes.empty())
        {
            // Stay near the previous hand position among the best-ranked shapes.
            std::size_t best = 0;
            int bestCost = std::numeric_limits<int>::max();
            for (std::size_t i = 0; i < std::min<std::size_t> (shapes.size(), 8); ++i)
            {
                const int position = shapes[i].voicing.lowestFret();
                const bool allOpen = position == 0; // no hand to move
                const int cost = static_cast<int> (i) + (previous < 0 || allOpen ? 0 : 2 * std::abs (position - previous) * 12 / board.stepsPerOctave());
                if (cost < bestCost)
                {
                    bestCost = cost;
                    best = i;
                }
            }
            fretted = shapes[best];
        }

        if (fretted && fretted->voicing.lowestFret() > 0)
            previous = fretted->voicing.lowestFret();
    }

    auto path = easiestPath (board, choices);
    for (std::size_t i = 0; i < path.size(); ++i)
        result[choiceOf[i]] = std::move (path[i]);
    return result;
}

} // namespace mbox::instrument
