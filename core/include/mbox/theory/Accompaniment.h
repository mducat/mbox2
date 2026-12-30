#pragma once

#include <cstdint>
#include <string_view>
#include <vector>

namespace mbox::theory
{

/**
    How a chord is played over its duration: plain block chords, or an
    accompaniment pattern that breaks the voicing up in time.

    Every pattern works on the voicing as it is written (note numbers of any
    N-TET, ascending): the lowest note is the bass, the others the upper
    voices. Nothing assumes 12 steps per octave, except the alternating bass
    which looks for the chord's fifth at the nearest step of the tuning.
*/
enum class AccompanimentStyle
{
    block,          // the chord struck once and held (the default)
    repeated,       // the chord struck on every beat
    arpeggioUp,     // eighth notes going up the voicing, held like a pedal
    arpeggioUpDown, // eighth notes up then down the voicing, held like a pedal
    alberti,        // Alberti bass: low - high - middle - high, in eighth notes
    bassChord,      // "pompe" / stride: bass alone on 1 and 3 (fifth below on 3), upper voices on 2 and 4
    comping,        // jazz comping, Charleston rhythm: on 1, and anticipated on the "and" of 2
    strumming,      // guitar strumming, down - down up - up down up (eighth notes)
    rolled,         // the chord struck once and held, its notes one after the other from the lowest (the wavy line of a score)
    tremolo,        // the lower and upper notes of the chord in fast alternation
    written,        // the strokes written for each chord (ChordStroke), as in the pieces of the library; a chord without any is a block
};

/** Every style, in the order of a menu. */
inline constexpr AccompanimentStyle kAccompanimentStyles[] {
    AccompanimentStyle::block,      AccompanimentStyle::repeated, AccompanimentStyle::arpeggioUp,
    AccompanimentStyle::arpeggioUpDown, AccompanimentStyle::alberti, AccompanimentStyle::bassChord,
    AccompanimentStyle::comping,    AccompanimentStyle::strumming, AccompanimentStyle::rolled,
    AccompanimentStyle::tremolo,    AccompanimentStyle::written,
};

/** French name for menus: "Accords plaqués", "Basse d'Alberti"... (UTF-8). */
std::string_view accompanimentName (AccompanimentStyle);

/** Stable identifier for saved projects: "block", "alberti"... */
std::string_view accompanimentId (AccompanimentStyle);

/** Style of an identifier (accompanimentId), block when unknown. */
AccompanimentStyle accompanimentFromId (std::string_view id);

/** How a chord is struck. */
enum class ChordGesture
{
    together, // its notes at once
    rolled,   // arpeggiated: from the lowest note up, quickly, each one held
    tremolo   // lower and upper notes in fast alternation; a note alone is repeated
};

/** One stroke of the accompaniment: notes struck together (or strummed). */
struct AccompanimentEvent
{
    std::vector<int> notes;  // note numbers of the tuning, ascending
    double start = 0.0;      // in quarter-note beats from the start of the chord
    double length = 0.0;     // in beats (never past the end of the chord)
    float velocity = 0.75f;  // 0..1, accents on the strong beats
    bool upStroke = false;   // strumming: strum from the highest string down to the lowest

    bool rolled = false;     // the notes one after the other (ChordGesture::rolled)

    friend bool operator== (const AccompanimentEvent&, const AccompanimentEvent&) = default;
};

/** A written stroke: when some notes of a chord are played, and for how long. */
struct ChordStroke
{
    int start = 0;           // ticks from the start of the chord
    int length = 12;         // ticks; may ring past the end of the chord
    std::uint32_t notes = 0; // bit i: the i-th note of the voicing, from the lowest; 0: all of them
    ChordGesture gesture = ChordGesture::together;

    friend bool operator== (const ChordStroke&, const ChordStroke&) = default;
};

/**
    Realises the strokes written for a chord. The ones past its end (`beats`, a
    chord made shorter) are left out; no stroke at all is a silent chord.
    `tremoloStep`: see tremoloStepFor.
*/
std::vector<AccompanimentEvent> realiseStrokes (const std::vector<int>& voicing, double beats, const std::vector<ChordStroke>& strokes,
                                                double tremoloStep = 0.125);

/** Quarter notes between two strokes of a tremolo: thirty-seconds, or a slower value when the tempo makes them too fast to play. */
double tremoloStepFor (double quartersPerMinute) noexcept;

/** Strikes the notes of a chord in a tremolo from `start`, `length` quarter notes long. */
std::vector<AccompanimentEvent> realiseTremolo (const std::vector<int>& notes, double start, double length, double tremoloStep, float velocity = 0.55f);

/**
    Realises one chord of a progression in a style.

    `voicing`: the chord as written (note numbers, ascending; sorted here if
    not). `beats`: its duration in quarter-note beats. `divisions`: steps per
    octave of the tuning (for the alternating bass). `tremoloStep`: see tremoloStepFor.

    Patterns start again at every chord and are cut at its end, so a 2-beat
    chord gets the first half of a 4-beat pattern. Events are sorted by start.
*/
std::vector<AccompanimentEvent> realiseAccompaniment (const std::vector<int>& voicing, double beats,
                                                      AccompanimentStyle style, int divisions = 12, double tremoloStep = 0.125);

} // namespace mbox::theory
