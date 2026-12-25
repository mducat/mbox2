#include "mbox/instrument/ShapeChord.h"

#include <algorithm>
#include <set>

namespace mbox::instrument
{

namespace
{
    using theory::kDefaultDivisions;

    int semitoneClass (int step, int divisions)
    {
        return wrap (theory::edo::convert (step, divisions, kDefaultDivisions), kDefaultDivisions);
    }

    /** The built-in quality for the semitones above a root, when the name of the chord says no more. */
    const theory::ChordQuality& closestQuality (const std::set<int>& semitones)
    {
        using namespace theory;
        const ChordQuality* best = nullptr;
        for (const auto* q : chords::all())
        {
            const auto steps = q->stepsIn (kDefaultDivisions);
            if (std::all_of (steps.begin(), steps.end(), [&] (int s) { return semitones.contains (wrap (s, kDefaultDivisions)); })
                && (best == nullptr || q->intervals.size() > best->intervals.size()))
                best = q;
        }
        if (best != nullptr && best != &chords::power5)
            return *best;
        if (semitones.contains (4))
            return semitones.contains (10) ? chords::dominant7 : semitones.contains (11) ? chords::major7 : chords::major;
        if (semitones.contains (3))
            return semitones.contains (10) ? chords::minor7 : chords::minor;
        if (best != nullptr)
            return *best;
        return semitones.contains (5) ? chords::sus4 : semitones.contains (2) ? chords::sus2 : chords::power5;
    }
} // namespace

std::optional<ShapeChord> chordOfShape (const Fretboard& board, const std::vector<int>& frets, bool preferFlats,
                                        const std::optional<theory::ChordSymbol>& written)
{
    using namespace theory;
    const int n = board.stepsPerOctave();
    if (static_cast<int> (frets.size()) != board.numStrings())
        return std::nullopt;

    std::set<int> pitches;
    for (int s = 0; s < board.numStrings(); ++s)
        if (const int f = frets[static_cast<std::size_t> (s)]; f > board.numFrets())
            return std::nullopt;
        else if (f >= 0)
            pitches.insert (board.pitchAt (s, f));

    const std::vector<int> notes (pitches.begin(), pitches.end());
    const auto classes = PitchClassSet::fromNotes (notes, n);
    if (classes.toVector().size() < 2)
        return std::nullopt;
    const auto bass = PitchClass::fromNote (notes.front(), n);

    const auto finish = [&] (const Chord& chord, std::string symbol)
    {
        ShapeChord result { chord, std::move (symbol), notes, {} };
        for (const int step : chord.steps())
            if (const int s = wrap (step, n); ! classes.contains (PitchClass (chord.root().value() + s, n)))
                result.omitted.push_back (s);
        return result;
    };

    if (written)
    {
        std::set<int> named;
        const int root = written->root.value();
        for (const int i : written->intervals)
            named.insert (wrap (root + i, kDefaultDivisions));
        if (written->bass)
            named.insert (written->bass->value());

        const auto tones = classes.toVector();
        if (std::all_of (tones.begin(), tones.end(), [&] (PitchClass pc) { return named.contains (semitoneClass (pc.value(), n)); }))
        {
            auto symbol = written->text;
            if (! written->bass && semitoneClass (bass.value(), n) != root)
                symbol += "/" + bass.name (preferFlats);
            return finish (written->chordIn (n), std::move (symbol));
        }
    }

    if (const auto found = identifyChords (classes, bass); ! found.empty())
    {
        const auto& chord = found.front();
        auto symbol = chord.symbol (preferFlats);
        if (chord.root() != bass)
            symbol += "/" + bass.name (preferFlats);
        return finish (chord, std::move (symbol));
    }

    // Another chord: the root is the note its name starts with ("C#" before "C").
    auto symbol = describeChord (classes, bass, preferFlats);
    PitchClass root = bass;
    std::size_t length = 0;
    for (const auto pc : classes.toVector())
        if (const auto name = pc.name (preferFlats); symbol.starts_with (name) && name.size() > length)
        {
            length = name.size();
            root = pc;
        }

    std::set<int> semitones;
    for (const auto pc : classes.toVector())
        semitones.insert (semitoneClass (wrap (pc.value() - root.value(), n), n));

    const auto* quality = &closestQuality (semitones);
    if (const auto parsed = parseChordSymbol (symbol))
        quality = parsed->quality;
    else if (n == kDefaultDivisions && semitones == std::set<int> { 0, 4 })
        symbol = root.name (preferFlats) + "(no5)"; // describeChord names the interval: "C(M3)"
    else if (n == kDefaultDivisions && semitones == std::set<int> { 0, 3 })
        symbol = root.name (preferFlats) + "m(no5)";
    return finish (Chord (root, *quality), std::move (symbol));
}

} // namespace mbox::instrument
