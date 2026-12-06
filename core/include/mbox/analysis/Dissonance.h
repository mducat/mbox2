#pragma once

#include "mbox/analysis/Harmonics.h"

#include <span>
#include <vector>

/**
    Sensory dissonance (roughness) of chords as they actually sound: the
    spectrum of every note (the piano or guitar of the app, or ideal harmonic
    tones) is built in Hz, then every pair of partials adds its roughness
    (Plomp & Levelt's curve as parameterised by Sethares, see pairRoughness).

    Working in Hz makes it valid for any tuning: the same C major chord is
    smoother in 31-TET (purer thirds) than in 12-TET, and a 19-TET chord gets
    the roughness of its real intervals. No JUCE dependency.
*/
namespace mbox::analysis
{

/** Spectrum model of a note. */
enum class Timbre
{
    harmonic, // ideal harmonic tone, 1/n amplitudes (the spectrum tab's model)
    piano,    // the app's piano: stretched (inharmonic) partials, hammer spectrum
    guitar    // the app's guitar: harmonic partials, plucking point comb, brighter
};

/** "Harmonique", "Piano", "Guitare". */
const char* timbreName (Timbre timbre) noexcept;

/**
    Partials of one note of fundamental f0 (Hz), strongest = 1, below
    maxFrequencyHz. `source` is copied into every partial.
*/
std::vector<Partial> tonePartials (double f0, Timbre timbre, int source = 0, double maxFrequencyHz = 10000.0);

/** Partials of every note of a chord (fundamentals in Hz), sorted by frequency. */
std::vector<Partial> chordPartials (std::span<const double> fundamentalsHz, Timbre timbre, double maxFrequencyHz = 10000.0);

/** Total roughness of a chord: roughness (chordPartials (...)). 0 for less than one note. */
double chordRoughness (std::span<const double> fundamentalsHz, Timbre timbre);

/**
    Roughness of a minor second (C4-C#4, 12-TET) in this timbre: the unit
    chord roughness is measured in, so that the three timbres compare.
*/
double referenceRoughness (Timbre timbre);

/**
    Chord roughness mapped to 0..1, in units of referenceRoughness:
    1 - exp (-(r / ref - 0.8) / 2.2), 0 below. About 0.25 for a major triad
    in open position, 0.45-0.5 for a dominant seventh, 0.55 for a diminished
    seventh, 0.85 for a cluster of four semitones. Monotonic in r.
*/
double sensoryDissonance (double roughness, Timbre timbre);

/**
    Dissonance curve (Sethares): roughness of two notes of the same timbre,
    the lower at f0 and the upper `cents` above, for each value of `cents`.
    Its minima are the intervals the timbre makes consonant (3/2, 5/4... for
    harmonic tones), which is how a tuning can be matched to a timbre.
*/
std::vector<double> dissonanceCurve (double f0, Timbre timbre, std::span<const double> cents);

} // namespace mbox::analysis
