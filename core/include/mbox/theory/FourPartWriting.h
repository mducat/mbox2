#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Scale.h"
#include "mbox/theory/VoiceLeadingCheck.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Four-part writing ("harmonisation à quatre voix", SATB chorale style):
    every chord of a progression is written for bass, tenor, alto and soprano,
    following the rules of classical harmony.

    Each chord is voiced inside the ranges of the four voices, with the
    classical doublings (the root first, the fifth of a 6/4 chord, the third
    of a diminished triad; never the leading tone or the seventh), the fifth
    left out when needed, no crossing and no unison (four different notes, so
    that the voicing survives being stored as a set of notes), at most an
    octave between neighbouring upper voices. The whole progression is then chosen at once (dynamic
    programming over every voicing of every chord) to avoid the faults that
    checkVoiceLeading() reports (parallel fifths and octaves, unresolved
    leading tone or seventh, hidden fifths / octaves, overlaps, leaps) and
    otherwise move the voices as little as possible, keeping common tones.

    Everything works in any N-TET: notes are note numbers of the tuning
    (octave * N + step; MIDI notes in 12-TET), the voice ranges are scaled to
    N, and the fifth is edo::fifth (N).
*/

/** One chord to write in four parts. */
struct FourPartChord
{
    Chord chord;
    std::optional<PitchClass> bass;     // chord tone in the bass (keeps the inversion); the root when missing
    std::vector<PitchClass> extraTones; // tones outside the chord's quality (9th, 11th...): kept when there is room
    std::optional<int> soprano;         // soprano note imposed (the melody), possibly not a chord tone
};

/** Where the soprano starts: the chord tone on top of the first chord ("position d'octave / de tierce / de quinte"). */
enum class SopranoStart
{
    automatic,
    octave, // the root on top
    third,
    fifth,
};

/** How far apart the three upper voices are. */
enum class FourPartSpacing
{
    automatic,
    close, // "position serrée": soprano - tenor within an octave
    open,  // "position large": soprano - tenor more than an octave
};

struct FourPartSettings
{
    std::optional<Scale> key; // the key (leading tone, dominant): major or minor
    SopranoStart start = SopranoStart::automatic;
    FourPartSpacing spacing = FourPartSpacing::automatic;
};

/** One way of writing the progression. */
struct FourPartRealisation
{
    std::vector<std::array<int, 4>> voices; // per chord: bass, tenor, alto, soprano (note numbers, ascending)
    std::vector<std::string> doublings;     // per chord, French: "fondamentale doublée", "quinte omise, fondamentale triplée"...
    std::vector<VoiceLeadingIssue> issues;  // checkVoiceLeading() of the result (with the key)
    int errors = 0, warnings = 0;
    SopranoStart start = SopranoStart::automatic;  // what the first chord turned out to be
    FourPartSpacing spacing = FourPartSpacing::automatic; // close / open when every chord is so, else automatic
    double movement = 0.0; // total motion of the three upper voices, in 12-TET semitones
    double cost = 0.0;     // the score minimised (lower is better)
    std::string label;     // French: "Position de tierce, serrée"
};

/** Range of a voice (inclusive), as 12-TET MIDI notes: scaled to N by realiseFourParts(). */
struct VoiceRange
{
    int low = 0, high = 0;
};

/** Bass E2-D4, tenor C3-G4, alto G3-D5, soprano C4-G5 (12-TET MIDI). */
std::array<VoiceRange, 4> fourPartRanges() noexcept;

/**
    The best four-part realisation of `chords` (empty when a chord can't be
    written, e.g. a soprano note out of reach of the other voices) with the
    given settings.
*/
std::optional<FourPartRealisation> realiseFourParts (const std::vector<FourPartChord>& chords, int divisions,
                                                     const FourPartSettings& settings);

/**
    Several distinct realisations, best first: the best one overall, then the
    best one for each soprano start (octave, third, fifth position) and
    spacing (close, open) that differs from those already found, at most
    `count`. With `settings.start` / `spacing` other than automatic, only
    those are tried.
*/
std::vector<FourPartRealisation> fourPartAlternatives (const std::vector<FourPartChord>& chords, int divisions,
                                                       const FourPartSettings& settings, int count = 4);

/** French name of a soprano start: "position d'octave", "position de tierce"... ("" for automatic). */
std::string sopranoStartName (SopranoStart start);

} // namespace mbox::theory
