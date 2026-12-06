#pragma once

#include "mbox/analysis/Dissonance.h"
#include "mbox/theory/FunctionalAnalysis.h"
#include "mbox/theory/NextChord.h"
#include "mbox/theory/Tuning.h"

#include <optional>
#include <string>
#include <vector>

/**
    Tension of the chords of a progression, and the tension curve of the
    composition: how tense each chord is, and which chords follow an arc that
    the user draws (rise, climax, release).

    The tension of a chord mixes two measures, both 0..1:
      - sensory: the roughness of the chord as voiced and played (piano,
        guitar or harmonic tones), from its spectrum in Hz
        (analysis::chordRoughness, Plomp-Levelt / Sethares). It follows the
        real tuning: 12, 19 or 31-TET chords get the roughness of their real
        intervals, and the voicing (register, spacing) matters;
      - tonal: where the chord stands in its key (tonalTension): tonic < sub-
        dominant < dominant, raised by sevenths, inversions, applied, borrowed
        and chromatic chords, and by the distance of the local key from the
        home key (a modulation is tense, coming home releases).
    No JUCE dependency.
*/
namespace mbox::theory
{

/** Tension of one chord. */
struct ChordTension
{
    double roughness = 0.0; // raw roughness (analysis::chordRoughness)
    double sensory = 0.0;   // 0..1 (analysis::sensoryDissonance)
    double tonal = 0.0;     // 0..1 (tonalTension)
    double total = 0.0;     // weighted mix of both
    std::string tonalReason; // "dominante, septième", "emprunt, loin de Do majeur"... (French)
    Key key;                 // local key the chord was read in
    HarmonicFunction function = HarmonicFunction::Tonic;
    bool explained = true;   // false: no key explains it (functionally foreign chord)
};

/** How the two measures are mixed: total = sensoryWeight * sensory + (1 - sensoryWeight) * tonal. */
struct TensionSettings
{
    analysis::Timbre timbre = analysis::Timbre::piano;
    double sensoryWeight = 0.5;
};

/**
    Tonal tension (0..1) of a chord as functionally analysed, and in `why` (if
    given) the reasons in French. `home` is the key of the piece.
*/
double tonalTension (const ChordFunction& chord, const Key& home, std::string* why = nullptr);

/** One chord with the notes it is played with (note numbers of `tuning`, ascending). */
struct PlayedChord
{
    Chord chord;
    std::vector<int> notes;
};

/** Sensory part only: roughness of the notes as played in `tuning` with `timbre`. */
double voicedRoughness (const std::vector<int>& notes, const Tuning& tuning, analysis::Timbre timbre);

/** Tension of every chord of a progression (one per chord). */
std::vector<ChordTension> progressionTension (const std::vector<PlayedChord>& chords, const Tuning& tuning,
                                              const Key& home, const TensionSettings& settings = {});

// -- Target curve ---------------------------------------------------------------

/**
    The arc the composer wants: one target tension (0..1) per quarter-note
    beat. Empty = no target.
*/
struct TensionCurve
{
    std::vector<double> values;

    bool empty() const noexcept { return values.empty(); }
    int beats() const noexcept { return static_cast<int> (values.size()); }

    /** Target at a time in beats (linear between beats, held past the ends). 0 if empty. */
    double at (double beat) const noexcept;

    /** Mean target over [startBeat, startBeat + lengthBeats): what a chord lasting that long should reach. */
    double over (double startBeat, double lengthBeats) const noexcept;
};

/** Ready-made arcs. */
enum class CurveShape
{
    arc,      // calm, rises to a climax at 2/3, releases at the end
    rise,     // keeps rising to the end
    fall,     // tense start, releases
    waves     // two arcs (two phrases)
};

const char* curveShapeName (CurveShape shape) noexcept; // "Arc", "Montée"...

TensionCurve makeCurve (CurveShape shape, int beats);

/**
    How well a tension matches a target: 1 when equal, 0 when 0.35 or more
    away (linear in between).
*/
double tensionFit (double tension, double target) noexcept;

// -- Suggestions that follow the curve -------------------------------------------

struct TensionSuggestion
{
    ChordSuggestion suggestion;
    std::vector<int> notes;  // voicing in the request's tuning (theory::voiceAfter)
    ChordTension tension;    // measured in context (inserted after `after`)
    double fit = 0.0;        // tensionFit against the target (0 without target)
    double score = 0.0;      // what they are sorted by
};

struct TensionRequest
{
    std::vector<PlayedChord> chords; // the progression, as played
    int after = -1;                  // insert after this chord (-1: at the start)
    Key home;
    Tuning tuning = Tuning::equal (12);
    TensionSettings settings;
    std::optional<double> target;    // nullopt: keep the harmonic order, just measure
    int maxSuggestions = 12;
};

/**
    The next-chord suggestions (suggestNextChords, a wider pool), each voiced
    after the current chord and measured in context. With a target, they are
    re-ranked by 0.35 * harmonic score + 0.65 * tensionFit, so the chords that
    reach the wanted tension come first while staying idiomatic.
*/
std::vector<TensionSuggestion> suggestForTension (const TensionRequest& request);

/**
    Writes chords after the end of the progression until the curve is covered,
    each lasting `beatsPerChord`, so that their tension follows it: a beam
    search over the suggestions (the harmony stays idiomatic), the last chord
    favouring the home tonic. `startBeat` is where the first new chord starts
    (the length of the existing progression). Returns the chords to append.
*/
std::vector<TensionSuggestion> completeAlongCurve (const TensionRequest& request, const TensionCurve& curve,
                                                   double startBeat, int beatsPerChord);

} // namespace mbox::theory
