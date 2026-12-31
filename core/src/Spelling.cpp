#include "mbox/theory/Spelling.h"
#include "mbox/i18n/Translation.h"
#include "mbox/theory/NoteNaming.h"

#include <algorithm>
#include <array>
#include <cstdlib>

namespace mbox::theory
{

namespace
{
    // Position of each natural letter on the line of fifths (F C G D A E B = -1..5).
    constexpr std::array kLetterFifths { 0, 2, 4, -1, 1, 3, 5 };

    // Order in which sharps are added to a key signature (F C G D A E B); flats use the reverse.
    constexpr std::array kSharpOrder { Letter::F, Letter::C, Letter::G, Letter::D, Letter::A, Letter::E, Letter::B };

    // Chromatic degree (0..6) of each semitone above the tonic: 1 = b2, 3 = b3, 6 = #4, 8 = b6, 10 = b7.
    constexpr std::array kDegreeOfSemitone { 0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6 };

    // Default generic size (letters spanned) of each chord interval, by semitones mod 12.
    constexpr std::array kGenericOfSemitone { 0, 1, 1, 2, 2, 3, 4, 4, 4, 5, 6, 6 };

    int floorDiv (int a, int b) noexcept
    {
        const int q = a / b;
        return (a % b != 0 && ((a < 0) != (b < 0))) ? q - 1 : q;
    }
} // namespace

// ---------------------------------------------------------------------------

int SpelledPitchClass::lineOfFifths() const noexcept
{
    return kLetterFifths[static_cast<std::size_t> (letter)] + 7 * alter;
}

std::string SpelledPitchClass::name() const
{
    std::string s = letterName (static_cast<int> (letter));
    if (alter > 0)
    {
        // Double sharps are written "x" (Fx), as on the staff.
        for (int i = 0; i < alter / 2; ++i) s += 'x';
        if (alter % 2 != 0)                 s += '#';
    }
    for (int i = 0; i < -alter; ++i)
        s += 'b';
    return s;
}

SpelledPitchClass SpelledPitchClass::fromLineOfFifths (int position) noexcept
{
    const int alter = floorDiv (position + 1, kNumLetters); // F = -1 .. B = 5
    const int natural = position - alter * kNumLetters;
    const auto letter = std::find (kLetterFifths.begin(), kLetterFifths.end(), natural) - kLetterFifths.begin();
    return { letterAt (static_cast<int> (letter)), alter };
}

SpelledPitchClass SpelledPitchClass::withLetter (Letter l, PitchClass pc) noexcept
{
    int d = mod12 (pc.value() - naturalPitchClass (l));
    if (d > 5)
        d -= 12;
    return { l, d };
}

SpelledNote SpelledNote::fromMidi (int midiNote, SpelledPitchClass spelling) noexcept
{
    const int c = midiNote - naturalPitchClass (spelling.letter) - spelling.alter;
    return { spelling, floorDiv (c, 12) - 1 };
}

int chromaticStepsIn (int divisions) noexcept { return 7 * edo::fifth (divisions) - 4 * divisions; }

int noteIn (const SpelledNote& note, int n) noexcept
{
    const int chroma = chromaticStepsIn (n);
    if (n == kDefaultDivisions || chroma <= 0)
        return floorDiv (note.midi(), kDefaultDivisions) * n + edo::fromSemitones (mod12 (note.midi()), n);
    const int natural = modN (kLetterFifths[static_cast<std::size_t> (note.pitch.letter)] * edo::fifth (n), n);
    return (note.octave + 1) * n + natural + note.pitch.alter * chroma;
}

int spelledNoteIn (const SpelledNote& note, int divisions) noexcept
{
    const int octave = note.octave + 1;
    for (int l = 0; l < kNumLetters; ++l)
        if (noteIn ({ { letterAt (l), 0 }, note.octave }, divisions) != octave * divisions + edo::fromSemitones (naturalPitchClass (letterAt (l)), divisions))
            return floorDiv (note.midi(), kDefaultDivisions) * divisions + edo::fromSemitones (mod12 (note.midi()), divisions);
    return noteIn (note, divisions);
}

PitchClass spelledPitchIn (const SpelledPitchClass& pitch, int divisions) noexcept
{
    return PitchClass (spelledNoteIn ({ pitch, 4 }, divisions), divisions);
}

// ---------------------------------------------------------------------------

int KeySignature::alterationOf (Letter l) const noexcept
{
    const auto it = std::find (kSharpOrder.begin(), kSharpOrder.end(), l);
    const int sharpIndex = static_cast<int> (it - kSharpOrder.begin());

    if (fifthsCount > 0 && sharpIndex < fifthsCount)
        return 1;
    if (fifthsCount < 0 && (kNumLetters - 1 - sharpIndex) < -fifthsCount)
        return -1;
    return 0;
}

std::vector<Letter> KeySignature::accidentalLetters() const
{
    std::vector<Letter> result;
    const int n = std::min (std::abs (fifthsCount), kNumLetters);
    for (int i = 0; i < n; ++i)
        result.push_back (fifthsCount > 0 ? kSharpOrder[static_cast<std::size_t> (i)]
                                          : kSharpOrder[static_cast<std::size_t> (kNumLetters - 1 - i)]);
    return result;
}

// ---------------------------------------------------------------------------

SpelledKey SpelledKey::fromPitchClass (PitchClass tonic, bool minor)
{
    return withMode (tonic, minor ? -3 : 0);
}

SpelledKey SpelledKey::withMode (PitchClass tonic, int modeFifths)
{
    SpelledKey best { SpelledPitchClass::withLetter (Letter::C, tonic), modeFifths };
    int bestFifths = 1000;

    for (int i = 0; i < kNumLetters; ++i)
    {
        const SpelledKey candidate { SpelledPitchClass::withLetter (letterAt (i), tonic), modeFifths };
        if (std::abs (candidate.tonic.alter) > 1)
            continue;

        const int f = candidate.signature().fifths();
        if (std::abs (f) < std::abs (bestFifths) || (std::abs (f) == std::abs (bestFifths) && f < bestFifths))
        {
            best = candidate;
            bestFifths = f;
        }
    }
    return best;
}

KeySignature SpelledKey::signature() const noexcept
{
    // E.g. a minor key shares the signature of its relative major, three fifths higher.
    return KeySignature (tonic.lineOfFifths() + modeFifths);
}

SpelledKey SpelledKey::fromScale (const Scale& scale)
{
    const auto tonic = scale.tonic().convertedTo (kDefaultDivisions);
    const auto pcs = Scale (tonic, scale.type()).pitchClasses();

    // Diatonic modes: find the major scale with the same notes.
    for (int offset = -5; offset <= 1; ++offset)
    {
        const auto majorTonic = tonic.transposed (7 * offset);
        if (Scale (majorTonic, scales::major).pitchClasses() == pcs)
            return withMode (tonic, offset);
    }

    const bool minorThird = pcs.contains (tonic.transposed (3)) && ! pcs.contains (tonic.transposed (4));
    return fromPitchClass (tonic, minorThird);
}

SpelledPitchClass SpelledKey::spellDegree (PitchClass pc) const noexcept
{
    const int semis = tonic.pitchClass().intervalTo (pc);
    const auto degree = kDegreeOfSemitone[static_cast<std::size_t> (semis)];
    return SpelledPitchClass::withLetter (letterAt (static_cast<int> (tonic.letter) + degree), pc);
}

// ---------------------------------------------------------------------------

int genericInterval (const ChordQuality& quality, int intervalIndex) noexcept
{
    const int semis = quality.intervals[static_cast<std::size_t> (intervalIndex)];
    const int octaves = floorDiv (semis, 12);
    int generic = kGenericOfSemitone[static_cast<std::size_t> (mod12 (semis))];

    // 9 semitones is a sixth (C6, Cm6) except over a diminished fifth, where it is
    // a diminished seventh (Cdim7 = C Eb Gb Bbb).
    if (mod12 (semis) == 9)
    {
        const auto& iv = quality.intervals;
        if (std::find (iv.begin(), iv.end(), 6) != iv.end())
            generic = 6;
    }

    // Augmented sixth chords (It+6, Fr+6, Ger+6, rooted on b6): 10 semitones is an
    // augmented sixth (Ab-F#), and the French tritone an augmented fourth (Ab-D).
    if (quality.symbol.find ("+6") != std::string_view::npos || quality.name.find ("augmented sixth") != std::string_view::npos)
    {
        if (mod12 (semis) == 10) generic = 5;
        if (mod12 (semis) == 6)  generic = 3;
    }
    return octaves * kNumLetters + generic;
}

std::vector<SpelledPitchClass> spellChord (const Chord& chord, SpelledPitchClass root)
{
    const auto& quality = chord.quality();
    std::vector<SpelledPitchClass> result;
    result.reserve (quality.intervals.size());

    for (std::size_t i = 0; i < quality.intervals.size(); ++i)
    {
        const auto letter = letterAt (static_cast<int> (root.letter) + genericInterval (quality, static_cast<int> (i)));
        result.push_back (SpelledPitchClass::withLetter (letter, root.pitchClass().transposed (quality.intervals[i])));
    }
    return result;
}

std::vector<SpelledPitchClass> spellChord (const Chord& chord, const SpelledKey& key)
{
    return spellChord (chord, key.spellDegree (chord.root()));
}

} // namespace mbox::theory
