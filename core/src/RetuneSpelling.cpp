#include "mbox/theory/RetuneSpelling.h"

#include "mbox/theory/ChordSymbol.h"

#include <algorithm>
#include <cstdlib>

namespace mbox::theory
{

namespace
{
    /** Fifths from the root to a chord tone, `semitones` above it (a 9th is 14). */
    int fifthsAbove (int semitones, const std::vector<int>& intervals)
    {
        const auto has = [&] (int i) { return std::find (intervals.begin(), intervals.end(), i) != intervals.end(); };
        switch (semitones)
        {
            case 6:  return -6;                                              // b5
            case 8:  return has (7) ? -4 : 8;                                // b6, or #5
            case 9:  return has (3) && has (6) && ! has (7) ? -9 : 3;        // the seventh of dim7, or a sixth
            case 15: return 9;                                               // #9
            case 18: return 6;                                               // #11
            default: break;
        }
        constexpr int usual[] { 0, -5, 2, -3, 4, -1, -6, 1, -4, 3, -2, 5 };
        return usual[mod12 (semitones)];
    }
} // namespace

void RetuneSpelling::setChord (const Chord& chord, const std::string& symbol, NoteNaming naming)
{
    const auto pc = chord.root().convertedTo (kDefaultDivisions);
    const auto parsed = parseChordSymbol (symbol, nullptr, naming);
    const bool told = parsed && parsed->writtenRoot && parsed->root == pc;
    chordRoot = told ? *parsed->writtenRoot : key.spellDegree (pc);

    tones.clear();
    if (told)
        for (const int i : parsed->intervals)
            tones.push_back (SpelledPitchClass::fromLineOfFifths (chordRoot.lineOfFifths() + fifthsAbove (i, parsed->intervals)));
    else
        tones = spellChord (Chord (pc, chord.quality()), chordRoot);
    if (told && parsed->bass && parsed->writtenBass)
        tones.push_back (*parsed->writtenBass);
}

std::optional<SpelledPitchClass> RetuneSpelling::settled (int note) const
{
    const PitchClass pc (note);
    for (const auto& t : tones)
        if (t.pitchClass() == pc)
            return t;
    for (int k = 0; k < kNumLetters; ++k) // the notes of the key signature
        if (const auto t = SpelledPitchClass::fromLineOfFifths (key.signature().fifths() - 1 + k); t.pitchClass() == pc)
            return t;
    return std::nullopt;
}

SpelledPitchClass RetuneSpelling::spell (int note, std::optional<int> next) const
{
    if (const auto s = settled (note))
        return *s;
    const auto degree = key.spellDegree (PitchClass (note));
    if (next && std::abs (*next - note) == 1)
        if (const auto to = settled (*next))
            // A semitone between two letters: five fifths down when it goes up (C# to D).
            return SpelledPitchClass::fromLineOfFifths (to->lineOfFifths() + (*next > note ? 5 : -5));
    return degree;
}

int RetuneSpelling::shiftIn (int note, SpelledPitchClass written, int divisions)
{
    const int octave = note >= 0 ? note / kDefaultDivisions : (note - kDefaultDivisions + 1) / kDefaultDivisions;
    const int closest = octave * divisions + edo::fromSemitones (mod12 (note), divisions);
    return spelledNoteIn (SpelledNote::fromMidi (note, written), divisions) - closest;
}

} // namespace mbox::theory
