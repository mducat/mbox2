#pragma once

#include "mbox/theory/Extensions.h"
#include "mbox/theory/Harmony.h"

#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Melody harmonisation: from a melody and a key, several chord progressions
    that fit it, each in its own style (plain I-IV-V, functional with sevenths,
    secondary dominants, modal mixture, jazz colours).

    The melody is cut into slots of a fixed harmonic rhythm (one chord per bar,
    per half bar...). Each chord of the key is scored against the melody notes
    of a slot (chord tones on strong beats are good, sustained foreign notes and
    "avoid notes" are bad, short passing notes cost little; in the jazz style
    the 9th, 11th and 13th count as tensions), and each chord-to-chord motion by
    its functional strength (motionStrength). A k-best Viterbi then finds the
    best progressions of each style, ending on the tonic.

    Like the rest of the functional harmony model, this works on the 12-step
    chromatic scale: melody notes of another N-TET are read at their closest
    12-TET pitch class, and voiceUnderMelody() realises the chords back in N.
*/

/** One melody note: note number of an N-division tuning (MIDI in 12-TET), start and length in quarter-note beats. */
struct MelodyNote
{
    int note = 60;
    double start = 0.0;
    double beats = 1.0;

    double end() const noexcept { return start + beats; }

    friend bool operator== (const MelodyNote&, const MelodyNote&) noexcept = default;
};

enum class HarmonizationStyle
{
    Simple,      // triads I, IV, V first, diatonic only
    Functional,  // diatonic triads and sevenths, ii - V - I
    Secondary,   // + secondary dominants (V/V, V7/ii...), which must resolve
    Modal,       // + modal mixture (iv, bVI, bVII in major; IV, Picardy I in minor)
    Jazz         // sevenths only, tensions (9, 11, 13) on the melody, ii - V chains
};

/** All styles, in display order. */
const std::vector<HarmonizationStyle>& allHarmonizationStyles();

/** Short French name of the style ("Classique", "Jazz"...), UTF-8. */
const char* harmonizationStyleName (HarmonizationStyle style) noexcept;

/** One-line French explanation of the style, UTF-8. */
const char* harmonizationStyleDescription (HarmonizationStyle style) noexcept;

struct HarmonizerOptions
{
    int divisions = kDefaultDivisions;  // of the melody note numbers
    double chordBeats = 4.0;            // harmonic rhythm: one chord every chordBeats beats
    bool endOnTonic = true;             // last chord = I / i
    int maxResults = 6;                 // number of harmonisations returned
};

/** A chord of a harmonisation. */
struct HarmonizedChord
{
    RomanChord chord;                       // key, root, quality, function (root position)
    Extension extension = Extension::None;  // jazz: 9th / 11th when the melody holds it
    double start = 0.0, beats = 4.0;        // position in the melody, in beats
    std::string numeral;                    // "V7/V", "ii9", "bVI"
    std::string symbol;                     // "D7", "Dm9", "Ab"
    double fit = 1.0;                       // share of the slot's melody (by weighted length) that fits the chord

    /** Chord tones in semitones above the root (extensions included), ascending. */
    std::vector<int> intervals() const;
};

struct Harmonization
{
    HarmonizationStyle style = HarmonizationStyle::Functional;
    std::string name;         // "Fonctionnelle", "Fonctionnelle (variante)"
    std::string description;  // style description
    std::vector<HarmonizedChord> chords;
    double score = 0.0;       // internal score (comparable only within a style)
    double fit = 0.0;         // share of the whole melody that fits the chords, 0..1

    /** "I - IV - V7 - I". */
    std::string numerals() const;
};

/**
    Several harmonisations of `melody` in `key`, the best of each style first,
    then variants (other good progressions that differ enough). Identical
    progressions are given only once. Empty when the melody is empty.
*/
std::vector<Harmonization> harmonizeMelody (const Key& key, const std::vector<MelodyNote>& melody,
                                            const HarmonizerOptions& options = {});

/**
    Other chords for chord `index` of `harmonization` (same slot), best first,
    scored against the melody and the chords around it in the harmonisation's
    style (the current chord included, so the caller can find its position).
*/
std::vector<HarmonizedChord> chordAlternatives (const Key& key, const std::vector<MelodyNote>& melody,
                                                const Harmonization& harmonization, int index,
                                                const HarmonizerOptions& options = {}, int maxCount = 12);

/**
    Keyboard voicing of each chord, under the melody: a bass in the bass staff
    and the upper voices below the lowest melody note of the chord's slot,
    each chord moving as little as possible from the previous one. Notes are
    note numbers of an N-division tuning (MIDI in 12-TET), ascending.
*/
std::vector<std::vector<int>> voiceUnderMelody (const Harmonization& harmonization,
                                                const std::vector<MelodyNote>& melody, int divisions);

/**
    Likely key of the melody (Krumhansl-Kessler profiles on the notes weighted
    by length, the first and last notes counting extra), in 12 divisions.
*/
Key guessMelodyKey (const std::vector<MelodyNote>& melody, int divisions = kDefaultDivisions);

} // namespace mbox::theory
