#pragma once

#include "mbox/analysis/Dissonance.h"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

/**
    Which scale suits a sound? (W. A. Sethares, "Tuning, Timbre, Spectrum,
    Scale".)

    The dissonance curve of a spectrum dips at the intervals where the partials
    of the two notes meet. For harmonic tones these are the just ratios (3/2,
    5/4...), hence the usual scales; the partials of a bell, a metal bar or a
    gong meet elsewhere and call for other scales. The two notes may have
    different spectra: that is how gamelan and Thai tunings are explained (a
    metallophone playing with a voice or a string).

    Spectra are lists of ratios to the note's nominal frequency, so nothing
    here assumes harmonic partials, the octave, or 12 notes. No JUCE dependency.
*/
namespace mbox::analysis
{

/** One partial of a spectrum: frequency relative to the note, amplitude (strongest = 1). */
struct SpectrumPartial
{
    double ratio = 1.0;
    double amplitude = 1.0;

    friend bool operator== (const SpectrumPartial&, const SpectrumPartial&) = default;
};

/** A timbre: its partials, by ascending ratio. */
using Spectrum = std::vector<SpectrumPartial>;

enum class SpectrumPreset
{
    harmonic, // 1/n, the spectrum tab's model
    piano,    // the app's piano (stretched partials, depends on the register)
    guitar,   // the app's guitar
    clarinet, // odd harmonics only
    bell,     // tuned church bell: hum, prime, minor third (tierce), fifth, nominal...
    bar,      // free metal bar (glockenspiel, vibraphone bars before tuning)
    renat,    // Thai xylophone (measured by Sethares)
    bonang    // gong chime of the gamelan (measured by Sethares)
};

struct SpectrumPresetInfo
{
    SpectrumPreset preset;
    const char* id;          // stable, saved with the project
    const char* name;        // French, UTF-8
    const char* description; // French, UTF-8
};

/** Every preset, in the order of the UI list. */
std::span<const SpectrumPresetInfo> spectrumPresets() noexcept;

/** Spectrum of a preset for a note of fundamental f0 (only the piano and the guitar depend on it). */
Spectrum presetSpectrum (SpectrumPreset preset, double f0);

/** Largest number of partials of a spectrum made by normaliseSpectrum(). */
inline constexpr std::size_t kMaxSpectrumPartials = 16;

/** Drops silent or invalid partials, sorts by ratio, keeps the strongest kMaxSpectrumPartials, scales the strongest to 1. */
Spectrum normaliseSpectrum (Spectrum spectrum);

/**
    The same spectrum with its octave partial moved to pseudoOctaveCents:
    ratio r becomes r^(cents / 1200). With harmonic partials at 1284 cents
    (2.1 instead of 2), the "octave" 2.1/1 is consonant and 2/1 is not.
*/
Spectrum stretchSpectrum (Spectrum spectrum, double pseudoOctaveCents);

/** Roughness between a note at f0 (spectrum `low`) and one `cents` above it (spectrum `high`), pairs of partials of the two notes only. */
double intervalRoughness (double f0, const Spectrum& low, const Spectrum& high, double cents);

/** intervalRoughness() for each value of `cents`. */
std::vector<double> dissonanceCurve (double f0, const Spectrum& low, const Spectrum& high, std::span<const double> cents);

/** Longest period looked for by timbrePeriod(), in cents. */
inline constexpr double kMaxPeriodCents = 2000.0;

/** A dip of the dissonance curve: an interval the timbre makes consonant. */
struct ConsonantInterval
{
    double cents = 0.0;
    double roughness = 0.0;
    double prominence = 0.0; // depth of the dip under the lower of its two shoulders, relative to the highest point of the curve
    std::int64_t num = 0, den = 0; // simple ratio within 4 cents (3/2), 0/0 if none

    bool hasRatio() const noexcept { return den > 0; }
    std::string ratioText() const; // "3/2", empty if none
};

/**
    Dips of the dissonance curve in ]0, maxCents], ascending, located to 0.1
    cent. Dips shallower than minProminence are ripples: left out.
*/
std::vector<ConsonantInterval> consonantIntervals (double f0, const Spectrum& low, const Spectrum& high,
                                                   double maxCents = kMaxPeriodCents, double minProminence = 0.012);

/** A scale drawn from the dips of a curve. */
struct TimbreScale
{
    std::vector<double> stepCents; // ascending, starts with 0, without the period
    double periodCents = 1200.0;
    bool periodFromTimbre = false; // false: no clear dip around the octave, 1200 cents assumed
};

/**
    The interval the scale repeats at: the octave when the curve clearly dips
    there (within 15 cents), otherwise its deepest dip between 1000 and 1400
    cents (the pseudo-octave of a stretched timbre), otherwise up to 2000 cents
    (the 3/1 of odd harmonics, as in the Bohlen-Pierce scale), otherwise 1200.
    Pass the dips up to 2000 cents (kMaxPeriodCents).
*/
TimbreScale timbrePeriod (std::span<const ConsonantInterval> intervals);

/**
    Scale of at most maxNotes notes per period on the deepest dips, at least
    minGapCents apart. It has fewer notes when the timbre offers fewer dips.
*/
TimbreScale timbreScale (std::span<const ConsonantInterval> intervals, int maxNotes, double minGapCents = 45.0);

/** How an equal division of the period falls on the dips of a curve. */
struct DivisionFit
{
    int divisions = 12;
    double meanErrorCents = 0.0; // distance from each dip to the nearest step, weighted by prominence
    double relativeError = 0.0;  // the same in steps: 0.25 for a division taken at random
};

/** Fit of one tuning, given by the cents of its steps and its period, to the dips (up to the longest one). */
DivisionFit fitSteps (std::span<const ConsonantInterval> intervals, std::span<const double> stepCents, double periodCents);

/**
    Equal divisions of periodCents that suit the timbre: those more precise
    than every smaller one, with a relative error under 0.16 (chance gives 0.25).
    Ascending.
    With harmonic tones: 12, 19, 31... per octave.
*/
std::vector<DivisionFit> bestDivisions (std::span<const ConsonantInterval> intervals, double periodCents,
                                        int minDivisions = 5, int maxDivisions = 53);

/** A spectrum measured in a recording. */
struct MeasuredSpectrum
{
    double fundamentalHz = 0.0; // the lowest strong partial (ratio 1)
    Spectrum spectrum;
};

/**
    Partials of a single note in a mono recording, measured just after its
    loudest moment (up to 0.7 s). nullopt for silence or no clear partial.
*/
std::optional<MeasuredSpectrum> measureSpectrum (std::span<const float> samples, double sampleRate, std::size_t maxPartials = 12);

/** A note to synthesise from its partials. */
struct SpectrumNote
{
    double frequencyHz = 261.63;
    Spectrum spectrum;
    double startSeconds = 0.0;
};

/**
    Additive synthesis of notes, exactly the partials the curve is computed
    from (a struck sound, dying away slowly enough to hear the beats).
    Peak level at most 0.5.
*/
std::vector<float> renderSpectrumNotes (std::span<const SpectrumNote> notes, double sampleRate, double noteSeconds = 1.8);

} // namespace mbox::analysis
