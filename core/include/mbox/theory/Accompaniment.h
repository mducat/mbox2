#pragma once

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
};

/** Every style, in the order of a menu. */
inline constexpr AccompanimentStyle kAccompanimentStyles[] {
    AccompanimentStyle::block,      AccompanimentStyle::repeated, AccompanimentStyle::arpeggioUp,
    AccompanimentStyle::arpeggioUpDown, AccompanimentStyle::alberti, AccompanimentStyle::bassChord,
    AccompanimentStyle::comping,    AccompanimentStyle::strumming,
};

/** French name for menus: "Accords plaqués", "Basse d'Alberti"... (UTF-8). */
std::string_view accompanimentName (AccompanimentStyle);

/** Stable identifier for saved projects: "block", "alberti"... */
std::string_view accompanimentId (AccompanimentStyle);

/** Style of an identifier (accompanimentId), block when unknown. */
AccompanimentStyle accompanimentFromId (std::string_view id);

/** One stroke of the accompaniment: notes struck together (or strummed). */
struct AccompanimentEvent
{
    std::vector<int> notes;  // note numbers of the tuning, ascending
    double start = 0.0;      // in quarter-note beats from the start of the chord
    double length = 0.0;     // in beats (never past the end of the chord)
    float velocity = 0.75f;  // 0..1, accents on the strong beats
    bool upStroke = false;   // strumming: strum from the highest string down to the lowest

    friend bool operator== (const AccompanimentEvent&, const AccompanimentEvent&) = default;
};

/**
    Realises one chord of a progression in a style.

    `voicing`: the chord as written (note numbers, ascending; sorted here if
    not). `beats`: its duration in quarter-note beats. `divisions`: steps per
    octave of the tuning (for the alternating bass).

    Patterns start again at every chord and are cut at its end, so a 2-beat
    chord gets the first half of a 4-beat pattern. Events are sorted by start.
*/
std::vector<AccompanimentEvent> realiseAccompaniment (const std::vector<int>& voicing, double beats,
                                                      AccompanimentStyle style, int divisions = 12);

} // namespace mbox::theory
