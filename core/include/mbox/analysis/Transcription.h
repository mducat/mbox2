#pragma once

#include "mbox/theory/Chord.h"
#include "mbox/theory/Harmony.h"
#include "mbox/theory/PitchClass.h"
#include "mbox/theory/Tuning.h"

#include <functional>
#include <optional>
#include <span>
#include <string>
#include <vector>

/**
    Offline analysis of a recording (no JUCE dependency): tempo and beats,
    chord progression, melody and bass line.

    Everything is expressed in the Tuning given to analyseRecording(): chord
    roots and note numbers are steps of its N-division octave (MIDI notes in
    12-TET), so the same code transcribes a 12-, 19- or 31-TET recording, as
    long as the matching tuning is chosen.

    Pipeline
    --------
      1. Mono signal resampled to ~22 kHz, short-time Fourier transform
         (4096-point Hann window, 512 hop = 23 ms frames).
      2. Spectral peaks (parabolic interpolation). Their deviation from the
         tuning's grid gives the reference pitch of the recording
         (A4 = 440 Hz, 442 Hz...), which every later step compensates.
      3. Onset strength (log spectral flux) -> tempo (autocorrelation with a
         preference around 120 BPM) -> beats (dynamic programming, Ellis 2007).
      4. Chroma vectors with N bins (notes found by non-negative least squares
         on a dictionary of harmonic notes), averaged over quarter beats,
         matched against every chord of the dictionary (triads, sus, sevenths
         realised in N steps), with a bonus when the bass (notes below
         200 Hz) is on the root and when the chord belongs to the local key
         (40 s window; secondary dominants included). In 12-TET the notes
         also come from a small neural note transcriber (port of Basic Pitch,
         Spotify, Apache 2.0), mixed 70/30 with the least-squares notes: it
         separates the notes of dense mixes much better. The melody note is
         mostly taken out of the chroma first (a passing tone for the chord).
         The result is smoothed with a Viterbi pass (changing chord costs something, so the
         progression does not flicker). A "no chord" state covers silence.
         The weights are tuned on the test set of benchmark/ (README there).
      5. Pitch salience by harmonic summation (each peak votes for the
         fundamentals it could be a harmonic of), on a 10-cent grid. The bass
         is the most salient fundamental between 30 and 260 Hz, the melody the
         most salient one between 120 and 1500 Hz; both are tracked with a
         Viterbi pass that penalises big jumps and has an unvoiced state, then
         cut into notes of the tuning.
      6. Key: Krumhansl-Kessler profiles correlated with the overall chroma.

    This is a best-effort transcription meant as a starting point: dense mixes,
    distorted guitars or heavy drums will produce errors, and the melody is the
    *predominant* line (usually the voice or the lead instrument).
*/
namespace mbox::analysis
{

/** One note of the melody or the bass line. */
struct TranscribedNote
{
    double start = 0.0, end = 0.0; // seconds
    int note = 0;                  // note number of the tuning (= MIDI note in 12-TET)
    double centsOffset = 0.0;      // mean deviation of the sung / played pitch from that note
    float confidence = 0.0f;       // 0..1, relative salience
};

/** One chord of the progression, between two beats. */
struct TranscribedChord
{
    double start = 0.0, end = 0.0;           // seconds
    std::optional<theory::Chord> chord;      // nullopt = no chord (silence, drums only...)
    std::optional<theory::PitchClass> bass;  // detected bass when it is a chord tone other than the root (inversion)
    int beats = 0;                           // number of beats covered
    float confidence = 0.0f;                 // 0..1, template match

    /** "Am7", "C/E", "N.C." */
    std::string symbol (bool preferFlats = false) const;
};

struct TranscriptionOptions
{
    bool detectChords = true;
    bool detectMelody = true;
    bool detectBass = true;

    /** Add seventh chords (7, maj7, m7, m7b5, dim7) to the dictionary. */
    bool sevenths = true;

    /** 12-TET: help the chord notes with the neural note model (better chords, analysis ~2.5x slower on one core). */
    bool noteModel = true;

    /** Cost of changing chord, per beat (0 = no smoothing, ~1 = very stable). */
    double chordStability = 0.2;

    /** Estimate (and compensate) the recording's reference pitch. Off = trust the tuning's A4. */
    bool estimateReference = true;

    /** Notes shorter than this are dropped (seconds). */
    double minMelodyNote = 0.09, minBassNote = 0.12;
};

/** Result of analyseRecording(). Times are seconds from the start of the file. */
struct Transcription
{
    double duration = 0.0;
    int divisions = theory::kDefaultDivisions;

    double tempoBpm = 0.0;
    std::vector<double> beats;          // beat times

    /** Index (0..3) of the first beat that starts a 4/4 bar: the phase where chords change most often. */
    int firstDownbeat = 0;

    /** Estimated reference: offset of the recording from the tuning, in cents (+ = sharp). */
    double referenceOffsetCents = 0.0;

    std::optional<theory::PitchClass> keyTonic;
    theory::Mode keyMode = theory::Mode::Major;

    std::vector<TranscribedChord> chords; // contiguous segments, consecutive identical chords merged
    std::vector<TranscribedNote> melody, bass;

    /** Chroma (N values per beat interval, max = 1) of each beat interval, for display. */
    std::vector<std::vector<float>> beatChroma;

    bool cancelled = false;

    /** Position of a time on the beat grid (fractional beat index, extrapolated at the tempo outside). */
    double beatPosition (double seconds) const noexcept;
};

/**
    Called regularly with the progress (0..1). Return false to cancel: the
    analysis stops and returns a Transcription with cancelled = true.
*/
using ProgressCallback = std::function<bool (float progress)>;

/** Analyses a mono recording. Safe to call from a background thread. */
Transcription analyseRecording (std::span<const float> samples, double sampleRate,
                                const theory::Tuning& tuning,
                                const TranscriptionOptions& options = {},
                                const ProgressCallback& progress = {});

/**
    Roman numeral of a chord in a key ("V7", "ii6", "bVI"), with the inversion
    given by `bass`, when the chord belongs to the key's chords (diatonic,
    secondary, borrowed...). Empty otherwise. N-TET chords are compared through
    their closest 12-TET root.
*/
std::string romanNumeral (const theory::Chord& chord, std::optional<theory::PitchClass> bass,
                          theory::PitchClass tonic, theory::Mode mode);

// -- Building blocks (exposed for the tests) ---------------------------------

/** In-place radix-2 complex FFT; re / im sizes must be the same power of two. */
void fft (std::vector<double>& re, std::vector<double>& im);

/** Band-limited resampling (windowed-sinc low-pass, then interpolation). */
std::vector<float> resample (std::span<const float> samples, double fromRate, double toRate);

/** Tempo in BPM from an onset-strength envelope sampled every hopSeconds (0 if none). */
double estimateTempo (std::span<const float> onsetEnvelope, double hopSeconds);

/** Beat frame indices from an onset envelope and a tempo (Ellis' dynamic programming). */
std::vector<int> trackBeats (std::span<const float> onsetEnvelope, double hopSeconds, double tempoBpm);

/** Key of an N-bin chroma vector (Krumhansl-Kessler). */
std::pair<theory::PitchClass, theory::Mode> estimateKey (std::span<const float> chroma);

} // namespace mbox::analysis
