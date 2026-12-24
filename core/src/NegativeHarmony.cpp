#include "mbox/theory/NegativeHarmony.h"

#include "mbox/theory/NextChord.h"
#include "mbox/theory/Spelling.h"
#include "mbox/theory/Substitutions.h"

#include <algorithm>
#include <cmath>
#include <set>

namespace mbox::theory
{

namespace
{
    int fifthOf (int divisions) noexcept { return edo::fromSemitones (7, divisions); }

    /** Semitone classes of a quality, 0..11. */
    std::set<int> semitonesOf (const ChordQuality& q)
    {
        std::set<int> s;
        for (const int i : q.stepsIn (kDefaultDivisions))
            s.insert (mod12 (i));
        return s;
    }

    /** How a plain chord is renamed: the interval whose reflection is the new root, and the new quality. */
    struct Renaming
    {
        const ChordQuality* from;
        int rootInterval;
        const ChordQuality* to;
    };

    const Renaming* renamingOf (const std::set<int>& semitones)
    {
        static const Renaming table[] {
            { &chords::major, 7, &chords::minor },
            { &chords::minor, 7, &chords::major },
            { &chords::diminished, 6, &chords::diminished },
            { &chords::augmented, 8, &chords::augmented },
            { &chords::sus2, 7, &chords::sus4 },
            { &chords::sus4, 7, &chords::sus2 },
            { &chords::dominant7, 7, &chords::minor6 },
            { &chords::minor6, 7, &chords::dominant7 },
            { &chords::major7, 11, &chords::major7 },
            { &chords::minor7, 10, &chords::minor7 },
            { &chords::halfDiminished7, 10, &chords::dominant7 },
            { &chords::diminished7, 9, &chords::diminished7 },
            { &chords::augmented7, 8, &chords::augmented7 },
            { &chords::major6, 7, &chords::minor7 },
            { &chords::power5, 7, &chords::power5 },
        };
        for (const auto& r : table)
            if (semitonesOf (*r.from) == semitones)
                return &r;
        return nullptr;
    }

    /** The key the reflected chords belong to (the parallel one), which decides their spelling. */
    SpelledKey mirroredSpelling (const Key& key)
    {
        return SpelledKey::fromPitchClass (key.tonic, key.mode == Mode::Major);
    }

    /** Largest built-in quality contained in a set of semitones from the root; triads and power chords as a last resort. */
    const ChordQuality& coreQuality (const std::set<int>& semitones)
    {
        const ChordQuality* best = nullptr;
        for (const auto* q : chords::all())
        {
            const auto s = semitonesOf (*q);
            if (std::includes (semitones.begin(), semitones.end(), s.begin(), s.end())
                && (best == nullptr || q->intervals.size() > best->intervals.size()))
                best = q;
        }
        if (best != nullptr && best != &chords::power5)
            return *best;
        if (semitones.contains (4))
            return semitones.contains (10) ? chords::dominant7 : (semitones.contains (11) ? chords::major7 : chords::major);
        if (semitones.contains (3))
            return semitones.contains (10) ? chords::minor7 : chords::minor;
        return chords::power5;
    }
} // namespace

PitchClass negativePitchClass (PitchClass pc, PitchClass tonic) noexcept
{
    const int n = pc.divisions();
    return PitchClass (2 * tonic.convertedTo (n).value() + fifthOf (n) - pc.value(), n);
}

NegativeChord negativeChord (const Chord& chord, const std::vector<int>& notes, const Key& key)
{
    return negativeChord (chord, notes, key, key.tonic.convertedTo (chord.divisions()));
}

NegativeChord negativeChord (const Chord& chord, const std::vector<int>& notes, const Key& key, PitchClass tonic)
{
    const int n = chord.divisions();
    const auto chordSteps = chord.steps();

    // The notes as steps above the root: the plain chord, unless the voicing holds something else.
    std::set<int> steps;
    for (const int s : chordSteps)
        steps.insert (modN (s, n));
    std::set<int> played;
    for (const int note : notes)
        played.insert (chord.root().intervalTo (PitchClass::fromNote (note, n)));
    if (! std::includes (steps.begin(), steps.end(), played.begin(), played.end()))
        steps = played;

    // Names are 12-TET: the same intervals in semitones.
    const auto toSemitones = [n] (int s) { return mod12 (edo::convert (s, n, kDefaultDivisions)); };
    std::set<int> semitones;
    for (const int s : steps)
        semitones.insert (toSemitones (s));

    int rootStep = 0;                      // the note of the original whose reflection is the new root
    const ChordQuality* quality = nullptr;
    std::string suffix;
    std::vector<int> newSteps;
    if (const auto* renaming = renamingOf (semitones))
    {
        // The tuning's own chord: its thirds and fifths stay in tune even where the original's
        // tritone is rounded. Diminished chords are stacked minor thirds (F is 16 steps above B in 31-TET, not 15).
        const bool diminished = renaming->to == &chords::diminished || renaming->to == &chords::diminished7;
        rootStep = diminished ? renaming->rootInterval / 3 * edo::fromSemitones (3, n)
                              : edo::fromSemitones (renaming->rootInterval, n);
        quality = renaming->to;
        suffix = quality->symbol;
        for (const int s : quality->stepsIn (n))
            newSteps.push_back (modN (s, n));
    }
    else
    {
        // Extended chord: describeChord finds the simplest reading of the reflected set (here with the root on C).
        PitchClassSet reflected;
        for (const int s : semitones)
            reflected.insert (PitchClass (-s));
        const auto text = describeChord (reflected);
        std::size_t length = 0;
        int newRoot = 0;
        for (const auto pc : reflected.toVector())
            if (const auto name = pc.name(); text.starts_with (name) && name.size() > length)
            {
                length = name.size();
                newRoot = pc.value();
            }
        suffix = text.substr (length);

        std::set<int> fromRoot;
        for (const int s : semitones)
            fromRoot.insert (mod12 (-s - newRoot));
        quality = &coreQuality (fromRoot);
        for (const int s : steps)
            if (toSemitones (s) == mod12 (-newRoot))
                rootStep = s;
        for (const int s : steps)
            newSteps.push_back (modN (rootStep - s, n));
    }

    const auto root = negativePitchClass (chord.root().transposed (rootStep), tonic);
    NegativeChord result { Chord (root, *quality), std::move (newSteps), {}, {} };
    std::sort (result.steps.begin(), result.steps.end());

    const auto root12 = root.convertedTo (kDefaultDivisions);
    result.symbol = mirroredSpelling (key).spellDegree (root12).name() + suffix;
    result.numeral = numeralIn (key, Chord (root12, *quality));
    return result;
}

std::vector<int> voiceNegativeChord (const NegativeChord& chord, const std::vector<int>& previousNotes)
{
    // The exact notes, as a quality of the tuning: extensions included.
    const ChordQuality exact { "", "", chord.steps, chord.chord.divisions() };
    return voiceAfter (Chord (chord.chord.root(), exact), chord.chord.root(), previousNotes);
}

int negativeNote (int note, PitchClass tonic, double centre) noexcept
{
    const int n = tonic.divisions();
    const int sum = 2 * tonic.value() + fifthOf (n); // the mirror is at sum / 2, plus any number of half octaves
    const int octaves = static_cast<int> (std::lround ((2.0 * centre - sum) / n));
    return sum + octaves * n - note;
}

std::vector<std::string> negativePairs (const Key& key)
{
    const auto spelling = mirroredSpelling (key);
    std::vector<std::string> pairs;
    for (const int s : { 0, 1, 2, 3, 8, 9 })
    {
        const auto a = key.tonic.transposed (s);
        pairs.push_back (spelling.spellDegree (a).name() + " ↔ " + spelling.spellDegree (negativePitchClass (a, key.tonic)).name());
    }
    return pairs;
}

} // namespace mbox::theory
