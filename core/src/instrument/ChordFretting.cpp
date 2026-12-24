#include "mbox/instrument/ChordFretting.h"

#include "mbox/theory/ChordTones.h"

#include <algorithm>
#include <cstdlib>
#include <limits>
#include <map>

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

std::vector<FrettedChord> frettedShapes (const Fretboard& board, const FrettingRequest& request, std::size_t maxShapes)
{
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
                    result.push_back ({ std::move (v), dropped, bassKept, false });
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
        || std::any_of (shape.frets.begin(), shape.frets.end(), [&] (int f) { return f < -1 || f > board.numFrets(); })
        || ! fingerVoicing (shape.frets, board.stepsPerOctave()))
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
    std::map<std::pair<std::vector<int>, int>, std::vector<FrettedChord>> known;
    int previous = -1;

    for (const auto& request : requests)
    {
        auto& fretted = result.emplace_back();
        if (request.classes.empty())
            continue;

        auto key = std::pair { request.classes, request.bass.value_or (-1) };
        auto it = known.find (key);
        if (it == known.end())
            it = known.emplace (std::move (key), frettedShapes (board, request)).first;
        const auto& shapes = it->second;

        if (chosenShapeFits (board, request))
        {
            FrettedChord shape { GuitarVoicing { request.chosen }, {}, true, true };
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
    return result;
}

} // namespace mbox::instrument
