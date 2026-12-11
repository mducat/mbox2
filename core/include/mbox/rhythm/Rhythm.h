#pragma once

#include <mbox/sound/Percussion.h>

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/**
    Rhythm theory: meters and their metrical hierarchy, Euclidean rhythms
    (Bjorklund), timelines (claves, bells), syncopation (measure of
    Longuet-Higgins & Lee, anticipations), swing, and the multi-voice rhythm
    section edited by the "Rythmes" tab.

    A pattern is one bar cut into `steps` equal steps. Each voice of a section
    has its own number of steps, so 3 against 4 (or 5 against 4...) is simply
    two voices of 12 and 16 steps (or 5 and 4) laid over the same bar.

    No JUCE dependency.
*/
namespace mbox::rhythm
{

//==============================================================================
// Meter
//==============================================================================

/**
    Time signature. `grouping` splits the bar into beats, counted in
    denominator units (7/8 = 2+2+3); empty means the usual grouping:
      - x/4, x/2: one beat per denominator unit;
      - compound meters (6/8, 9/8, 12/8...): groups of 3;
      - other odd meters (5/8, 7/8...): groups of 2 with a 3 at the end.
*/
struct Meter
{
    int numerator = 4;
    int denominator = 4;
    std::vector<int> grouping;

    /** Beats of the bar in denominator units (sums to numerator). */
    std::vector<int> groups() const;

    /** Length of the bar in quarter notes (6/8 = 3, 7/8 = 3.5). */
    double quarterNotes() const noexcept { return numerator * 4.0 / denominator; }

    /** Steps per bar of the usual grid: sixteenth notes (12 in 6/8, 16 in 4/4, 14 in 7/8). */
    int defaultSteps() const noexcept { return numerator * (16 / denominator > 0 ? 16 / denominator : 1); }

    bool isCompound() const noexcept { return denominator >= 4 && numerator > 3 && numerator % 3 == 0; }

    /** "4/4", "7/8 (2+2+3)" */
    std::string name() const;

    /** Parses "4/4", "7/8", "7/8 (3+2+2)" or "3+2+2/8"; nullopt when invalid. */
    static std::optional<Meter> parse (std::string_view text);

    friend bool operator== (const Meter&, const Meter&) = default;
};

/** The meters offered by the rhythm tab. */
const std::vector<Meter>& commonMeters();

/**
    Metrical weight of each of the `steps` positions of a bar of `meter`: the
    number of levels of the metrical hierarchy that the position belongs to
    (bar, half bar, beat, denominator pulse, then halves of the pulse or thirds
    for a ternary grid). The downbeat is the heaviest; a position off every
    level weighs 0.
*/
std::vector<int> metricalWeights (const Meter& meter, int steps);

//==============================================================================
// Patterns
//==============================================================================

/** One step of a pattern. */
enum class Step : std::uint8_t
{
    rest   = 0,
    hit    = 1,
    accent = 2
};

using Pattern = std::vector<Step>;

inline bool isOnset (Step s) noexcept { return s != Step::rest; }

/** "x..x..x." -> pattern ('x' hit, 'X' or '!' accent, anything else a rest; spaces and '|' ignored). */
Pattern parsePattern (std::string_view text);

/** Pattern -> "x..X..x." */
std::string toString (const Pattern& pattern);

/** Number of onsets. */
int countOnsets (const Pattern& pattern);

/** Indices of the onsets. */
std::vector<int> onsets (const Pattern& pattern);

/** Rotates so that step `by` becomes step 0 (by > 0 = starts later in the pattern, i.e. moves the hits earlier). */
Pattern rotate (const Pattern& pattern, int by);

/** Each onset moved to the nearest step of a grid of `steps` steps (accents kept). */
Pattern resample (const Pattern& pattern, int steps);

/** Inter-onset intervals in steps, cyclic ("x..x..x." -> 3 3 2). */
std::vector<int> intervals (const Pattern& pattern);

/** Intervals written "3-3-2" (empty pattern: ""). */
std::string intervalString (const Pattern& pattern);

//==============================================================================
// Generators
//==============================================================================

/**
    Euclidean rhythm E(pulses, steps): `pulses` onsets spread as evenly as
    possible over `steps` steps (Bjorklund's algorithm, as in Toussaint, "The
    Euclidean algorithm generates traditional musical rhythms", 2005), then
    rotated by `rotation` steps (positive = later).
    E(3,8) = x..x..x.  E(5,8) = x.xx.xx.  E(2,5) = x.x..
*/
Pattern euclidean (int pulses, int steps, int rotation = 0);

/** When the pattern is a rotation of E(k, n): the rotation (as euclidean() takes it); nullopt otherwise. */
std::optional<int> euclideanRotation (const Pattern& pattern);

/** A traditional timeline (clave, bell...). */
struct Timeline
{
    std::string_view name;
    std::string_view pattern;     // one bar, "x..x..x...x.x..."
    std::string_view description;
    Meter meter;
};

/** Son, rumba, bossa nova, tresillo, cinquillo, habanera, gahu, soukous, bembé bell... */
const std::vector<Timeline>& timelines();

/** Name of the timeline this pattern is exactly (after resampling to its grid), empty if none. */
std::string_view recogniseTimeline (const Pattern& pattern);

//==============================================================================
// Syncopation
//==============================================================================

/**
    Syncopation of a cyclic bar, after Longuet-Higgins & Lee (1984): every
    onset followed (before the next onset) by a silent step heavier than
    itself is syncopated by the difference of weights; the score is the sum.
    0 = no syncopation.
*/
int syncopation (const Pattern& pattern, const Meter& meter);

/**
    Adds syncopation by anticipation: the onsets that land on the heaviest
    positions are moved one step earlier, when that step is free (the beat is
    then left silent, as in "push" phrasing). amount 0..1 = share of those
    onsets that move (0 = unchanged, 1 = every movable onset).
*/
Pattern syncopate (const Pattern& pattern, const Meter& meter, double amount);

/** Off-beat pattern: an onset on every step halfway between two pulses (the "and" of each beat). */
Pattern offbeats (const Meter& meter, int steps);

//==============================================================================
// Swing
//==============================================================================

/** Grid that swing acts on. */
enum class SwingUnit : std::uint8_t
{
    eighth    = 0,
    sixteenth = 1
};

/** Length of the unit in quarter notes. */
inline double unitQuarterNotes (SwingUnit u) noexcept { return u == SwingUnit::eighth ? 0.5 : 0.25; }

/**
    Swung time of a time t (quarter notes): every pair of `unit`s is split
    `amount` : 1 - amount instead of 1:1. amount 0.5 = straight, 2/3 = triplet
    swing, 0.75 = dotted. Times on the unit grid move; the first of each pair
    and downbeats do not.
*/
double applySwing (double quarterNotes, SwingUnit unit, double amount) noexcept;

//==============================================================================
// Multi-voice section
//==============================================================================

/** What a voice of the section plays. */
struct VoiceSound
{
    enum class Kind : std::uint8_t
    {
        drum      = 0, // a percussion sound
        note      = 1, // a fixed note (piano / guitar)
        chordRoot = 2, // the root of the chord sounding (progression), in the bass
        chord     = 3  // the whole chord sounding (comping)
    };

    Kind kind = Kind::drum;
    sound::Drum drum = sound::Drum::kick;
    bool guitar = false; // pitched kinds: guitar instead of piano
    int note = 60;       // Kind::note: note number of the current tuning

    friend bool operator== (const VoiceSound&, const VoiceSound&) = default;
};

/** One line of the section. */
struct Voice
{
    std::string name;
    VoiceSound sound;
    Pattern pattern;
    float volume = 0.8f; // 0..1
    bool muted = false;
    bool solo = false;

    int steps() const noexcept { return static_cast<int> (pattern.size()); }

    friend bool operator== (const Voice&, const Voice&) = default;
};

/** Several voices over the same bar. */
struct Section
{
    Meter meter;
    double tempo = 100.0;  // quarter notes per minute
    double swing = 0.5;    // see applySwing
    SwingUnit swingUnit = SwingUnit::sixteenth;
    std::vector<Voice> voices;
    bool withComposition = false; // played (and exported) with the composition, over its chords

    static constexpr int kMinSteps = 2, kMaxSteps = 32, kMaxVoices = 12;

    /** Whether voice `index` is heard (not muted, and soloed if any voice is). */
    bool isAudible (int index) const;

    friend bool operator== (const Section&, const Section&) = default;
};

/** One onset of a voice in time. */
struct Hit
{
    int voice = 0;
    int step = 0;
    double time = 0.0;  // quarter notes from the start of the bar, swing applied
    float velocity = 0.8f;
};

/** The onsets of one bar, sorted by time (inaudible voices left out). */
std::vector<Hit> barHits (const Section& section);

/** Start of step `step` of a voice of `steps` steps in quarter notes, swing applied. */
double stepTime (const Section& section, int steps, int step) noexcept;

/** One chord of the piece the section is laid over (see realise). */
struct ChordSpan
{
    double start = 0.0;  // quarter notes from the start of the piece
    double length = 4.0; // quarter notes
    std::vector<int> voicing; // note numbers, ascending
    int bass = 48;       // note played by the "basse" voices: the root, low
};

/** One note (or drum hit) of the section laid over a piece. */
struct TimedEvent
{
    int voice = 0;
    double start = 0.0, length = 0.0; // quarter notes
    float velocity = 0.8f;
    bool isDrum = false;
    sound::Drum drum = sound::Drum::kick; // isDrum
    bool guitar = false;                 // pitched: guitar rather than piano
    std::vector<int> notes;              // pitched: note numbers, ascending
};

/**
    The section repeated bar after bar over `totalQuarterNotes` (from 0), with
    its swing: drums as they are, "note" voices on their note, "basse" voices
    on the bass of the chord sounding and "accords" voices on its voicing.
    A pitched note lasts until the next hit of its voice, and never past the
    end of its chord or of the piece. Inaudible voices are left out; where no
    chord sounds, pitched chord / bass voices are silent. Sorted by start.
*/
std::vector<TimedEvent> realise (const Section& section, double totalQuarterNotes, const std::vector<ChordSpan>& chords);

/** A preset that fills several voices at once (rock, bossa nova, son...). */
struct Groove
{
    std::string_view name;
    Meter meter;
    double swing = 0.5;
    SwingUnit swingUnit = SwingUnit::sixteenth;
    struct Line
    {
        std::string_view name;
        VoiceSound sound;
        std::string_view pattern;
    };
    std::vector<Line> lines;
};

const std::vector<Groove>& grooves();

/** The section of a groove (its tempo is `tempo`). */
Section fromGroove (const Groove& groove, double tempo = 100.0);

/** A new voice with a sound and an empty pattern of the meter's default length. */
Voice makeVoice (const Meter& meter, VoiceSound sound, std::string name);

/** Default section: kick, snare, hi-hat and a clave in 4/4. */
Section defaultSection();

/** Moves the section to another meter: each voice keeps the same density of steps per denominator unit. */
Section withMeter (Section section, const Meter& meter);

} // namespace mbox::rhythm
