#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include <mbox/analysis/Transcription.h>
#include <mbox/theory/Chord.h>
#include <mbox/theory/Tuning.h>

#include <cmath>
#include <numbers>
#include <random>

using namespace mbox;
using Catch::Matchers::WithinAbs;

namespace
{
    constexpr double kRate = 44100.0;
    constexpr double kPi = std::numbers::pi;

    /** Plucked harmonic tone (1/h partials, exponential decay) added to `out`. */
    void addTone (std::vector<float>& out, double hz, double start, double length, double amplitude, int harmonics = 8, double decay = 1.5)
    {
        const auto first = static_cast<std::size_t> (start * kRate);
        const auto count = static_cast<std::size_t> (length * kRate);
        for (std::size_t i = 0; i < count && first + i < out.size(); ++i)
        {
            const double t = static_cast<double> (i) / kRate;
            const double env = std::min (1.0, t / 0.01) * std::exp (-decay * t) * std::min (1.0, (length - t) / 0.02);
            double v = 0.0;
            for (int h = 1; h <= harmonics; ++h)
            {
                const double f = hz * h;
                if (f > 10000.0)
                    break;
                v += std::sin (2.0 * kPi * f * t) / h;
            }
            out[first + i] += static_cast<float> (amplitude * env * v);
        }
    }

    void addClick (std::vector<float>& out, double start, std::mt19937& rng)
    {
        std::uniform_real_distribution<float> noise (-1.0f, 1.0f);
        const auto first = static_cast<std::size_t> (start * kRate);
        for (std::size_t i = 0; i < 1500 && first + i < out.size(); ++i)
            out[first + i] += 0.25f * noise (rng) * std::exp (-static_cast<float> (i) / 250.0f);
    }

    struct Song
    {
        std::vector<float> audio;
        std::vector<theory::Chord> chords;   // one per bar
        std::vector<int> bassNotes;          // one per beat
        std::vector<int> melodyNotes;        // one per beat
        double beatSeconds = 0.5;
    };

    /**
        I - vi - IV - V twice at 120 BPM in an N-TET tuning: block chords in
        octave 4, the root in octave 2 on each beat, a melody in octave 5 on
        each beat, and a click on every beat.
    */
    Song makeSong (const theory::Tuning& tuning)
    {
        using namespace theory;
        const int n = tuning.divisions();
        auto pc = [n] (int semitones) { return PitchClass (edo::fromSemitones (semitones, n), n); };

        Song song;
        song.chords = { Chord (pc (0), chords::major), Chord (pc (9), chords::minor), Chord (pc (5), chords::major), Chord (pc (7), chords::major) };
        song.chords.insert (song.chords.end(), song.chords.begin(), song.chords.end());

        const int melody[][4] { { 4, 7, 12, 7 }, { 9, 12, 16, 12 }, { 9, 5, 12, 9 }, { 11, 7, 14, 11 } };

        const double beat = song.beatSeconds;
        const double total = static_cast<double> (song.chords.size()) * 4 * beat + 1.0;
        song.audio.assign (static_cast<std::size_t> (total * kRate), 0.0f);
        std::mt19937 rng (7);

        for (std::size_t bar = 0; bar < song.chords.size(); ++bar)
        {
            const auto& chord = song.chords[bar];
            const double barStart = 0.25 + static_cast<double> (bar) * 4 * beat;
            for (const int note : chord.voicing (tuning.noteOf (chord.root(), 4)))
                addTone (song.audio, tuning.frequencyOf (note), barStart, 4 * beat, 0.12, 6, 0.6);

            for (int b = 0; b < 4; ++b)
            {
                const double t = barStart + b * beat;
                const int bassNote = tuning.noteOf (chord.root(), 2);
                addTone (song.audio, tuning.frequencyOf (bassNote), t, beat * 0.95, 0.35, 6, 2.0);
                song.bassNotes.push_back (bassNote);

                const int melodyNote = 6 * n + edo::fromSemitones (melody[bar % 4][b], n); // from C5
                addTone (song.audio, tuning.frequencyOf (melodyNote), t, beat * 0.9, 0.3, 8, 1.0);
                song.melodyNotes.push_back (melodyNote);

                addClick (song.audio, t, rng);
            }
        }
        return song;
    }

    double chordAccuracy (const Song& song, const analysis::Transcription& tr)
    {
        int good = 0, total = 0;
        for (std::size_t bar = 0; bar < song.chords.size(); ++bar)
        {
            for (int b = 0; b < 4; ++b)
            {
                const double t = 0.25 + (static_cast<double> (bar) * 4 + b + 0.5) * song.beatSeconds;
                ++total;
                for (const auto& c : tr.chords)
                    if (t >= c.start && t < c.end && c.chord && *c.chord == song.chords[bar])
                        ++good;
            }
        }
        return static_cast<double> (good) / total;
    }

    double noteAccuracy (const std::vector<int>& expected, const std::vector<analysis::TranscribedNote>& found, double beat)
    {
        int good = 0;
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            const double t = 0.25 + (static_cast<double> (i) + 0.4) * beat;
            for (const auto& note : found)
                if (t >= note.start && t < note.end && note.note == expected[i])
                    ++good;
        }
        return static_cast<double> (good) / static_cast<double> (expected.size());
    }
} // namespace

TEST_CASE ("FFT of a sine peaks at its bin", "[transcription]")
{
    std::vector<double> re (64), im (64, 0.0);
    for (std::size_t i = 0; i < re.size(); ++i)
        re[i] = std::cos (2.0 * kPi * 5.0 * static_cast<double> (i) / 64.0);
    analysis::fft (re, im);
    CHECK_THAT (std::hypot (re[5], im[5]), WithinAbs (32.0, 1.0e-9));
    CHECK_THAT (std::hypot (re[6], im[6]), WithinAbs (0.0, 1.0e-9));
}

TEST_CASE ("Resampling keeps frequency and amplitude", "[transcription]")
{
    std::vector<float> in (44100);
    for (std::size_t i = 0; i < in.size(); ++i)
        in[i] = static_cast<float> (0.5 * std::sin (2.0 * kPi * 1000.0 * static_cast<double> (i) / 44100.0));
    const auto out = analysis::resample (in, 44100.0, 22050.0);
    REQUIRE (out.size() == 22050);

    float peak = 0.0f;
    int crossings = 0;
    for (std::size_t i = 1000; i < 21000; ++i)
    {
        peak = std::max (peak, std::abs (out[i]));
        if ((out[i - 1] < 0.0f) != (out[i] < 0.0f))
            ++crossings;
    }
    CHECK_THAT (peak, WithinAbs (0.5, 0.01));
    CHECK (std::abs (crossings - 2 * 1000 * 20000 / 22050) <= 2);
}

TEST_CASE ("Roman numerals of detected chords", "[transcription]")
{
    using namespace theory;
    const PitchClass c (0);
    CHECK (analysis::romanNumeral (Chord (PitchClass (7), chords::dominant7), std::nullopt, c, Mode::Major) == "V7");
    CHECK (analysis::romanNumeral (Chord (PitchClass (0), chords::major), PitchClass (4), c, Mode::Major) == "I6");
    CHECK (analysis::romanNumeral (Chord (PitchClass (9), chords::minor), std::nullopt, c, Mode::Major) == "vi");
    CHECK (analysis::romanNumeral (Chord (PitchClass (8), chords::major), std::nullopt, c, Mode::Major) == "bVI");
    CHECK (analysis::romanNumeral (Chord (PitchClass (1), chords::augmented), std::nullopt, c, Mode::Major).empty());
}

TEST_CASE ("Key estimation from a chroma vector", "[transcription]")
{
    // Notes of G major, tonic and dominant emphasised.
    std::vector<float> chroma (12, 0.0f);
    for (const int pc : { 7, 9, 11, 0, 2, 4, 6 })
        chroma[static_cast<std::size_t> (pc)] = 1.0f;
    chroma[7] = 2.0f;
    chroma[2] = 1.6f;
    const auto [tonic, mode] = analysis::estimateKey (chroma);
    CHECK (tonic.value() == 7);
    CHECK (mode == theory::Mode::Major);
}

TEST_CASE ("Transcribes a synthetic 12-TET song", "[transcription]")
{
    const theory::Tuning tuning;
    const auto song = makeSong (tuning);

    float lastProgress = -1.0f;
    bool monotonic = true;
    const auto tr = analysis::analyseRecording (song.audio, kRate, tuning, {}, [&] (float p)
    {
        monotonic = monotonic && p >= lastProgress;
        lastProgress = p;
        return true;
    });

    CHECK_FALSE (tr.cancelled);
    CHECK (monotonic);
    CHECK (lastProgress == 1.0f);
    CHECK_THAT (tr.tempoBpm, WithinAbs (120.0, 3.0));
    CHECK (std::abs (tr.referenceOffsetCents) < 5.0);
    REQUIRE (tr.keyTonic.has_value());
    CHECK (tr.keyTonic->value() == 0);
    CHECK (tr.keyMode == theory::Mode::Major);

    CHECK (chordAccuracy (song, tr) > 0.85);
    CHECK (noteAccuracy (song.bassNotes, tr.bass, song.beatSeconds) > 0.8);
    CHECK (noteAccuracy (song.melodyNotes, tr.melody, song.beatSeconds) > 0.75);

    // Beats land on the clicks (within 30 ms).
    int onGrid = 0;
    for (const double b : tr.beats)
    {
        const double phase = std::fmod (b - 0.25 + 10.0 * song.beatSeconds, song.beatSeconds);
        if (std::min (phase, song.beatSeconds - phase) < 0.03)
            ++onGrid;
    }
    CHECK (onGrid >= static_cast<int> (tr.beats.size()) * 8 / 10);

    // Beat grid maps times to beats.
    if (tr.beats.size() > 4)
        CHECK_THAT (tr.beatPosition (tr.beats[3]), WithinAbs (3.0, 1.0e-9));
}

TEST_CASE ("Compensates a recording tuned to A = 446 Hz", "[transcription]")
{
    const auto sharp = theory::Tuning().withConcertA (446.0);
    const auto song = makeSong (sharp);
    const auto tr = analysis::analyseRecording (song.audio, kRate, theory::Tuning());

    CHECK_THAT (tr.referenceOffsetCents, WithinAbs (1200.0 * std::log2 (446.0 / 440.0), 4.0));
    CHECK (chordAccuracy (song, tr) > 0.85);
    CHECK (noteAccuracy (song.melodyNotes, tr.melody, song.beatSeconds) > 0.75);
}

TEST_CASE ("Transcribes a 19-TET song in 19-TET", "[transcription][microtonal]")
{
    const auto tuning = theory::Tuning::equal (19);
    const auto song = makeSong (tuning);
    const auto tr = analysis::analyseRecording (song.audio, kRate, tuning);

    CHECK (tr.divisions == 19);
    CHECK (chordAccuracy (song, tr) > 0.85);
    CHECK (noteAccuracy (song.bassNotes, tr.bass, song.beatSeconds) > 0.8);
    CHECK (noteAccuracy (song.melodyNotes, tr.melody, song.beatSeconds) > 0.75);
}

TEST_CASE ("Analysis can be cancelled", "[transcription]")
{
    const auto song = makeSong (theory::Tuning());
    const auto tr = analysis::analyseRecording (song.audio, kRate, theory::Tuning(), {}, [] (float p) { return p < 0.3f; });
    CHECK (tr.cancelled);
    CHECK (tr.chords.empty());
}

TEST_CASE ("Silence gives no chord and no notes", "[transcription]")
{
    const std::vector<float> silence (static_cast<std::size_t> (kRate * 3), 0.0f);
    const auto tr = analysis::analyseRecording (silence, kRate, theory::Tuning());
    CHECK (tr.melody.empty());
    CHECK (tr.bass.empty());
    for (const auto& c : tr.chords)
        CHECK_FALSE (c.chord.has_value());
}

TEST_CASE ("Downbeat follows the chord changes", "[transcription]")
{
    const theory::Tuning tuning;
    const auto song = makeSong (tuning);
    const auto tr = analysis::analyseRecording (song.audio, kRate, tuning);
    REQUIRE (tr.beats.size() > 8);
    // Bars start at 0.25 s + k * 2 s.
    const double downbeat = tr.beats[static_cast<std::size_t> (tr.firstDownbeat)];
    const double phase = std::fmod (downbeat - 0.25 + 8.0, 2.0);
    CHECK (std::min (phase, 2.0 - phase) < 0.05);
}

TEST_CASE ("Recognises a seventh chord", "[transcription]")
{
    const theory::Tuning tuning;
    std::vector<float> audio (static_cast<std::size_t> (kRate * 4), 0.0f);
    const theory::Chord g7 (theory::PitchClass (7), theory::chords::dominant7);
    for (double t = 0.0; t < 3.5; t += 0.5)
    {
        for (const int note : g7.voicing (55))
            addTone (audio, tuning.frequencyOf (note), t, 0.5, 0.12, 6, 0.8);
        addTone (audio, tuning.frequencyOf (43), t, 0.45, 0.3, 6, 2.0);
    }
    const auto tr = analysis::analyseRecording (audio, kRate, tuning);
    int found = 0;
    for (const auto& c : tr.chords)
        if (c.chord && *c.chord == g7)
            found += c.beats;
    CHECK (found >= 4);

    analysis::TranscriptionOptions triadsOnly;
    triadsOnly.sevenths = false;
    const auto triads = analysis::analyseRecording (audio, kRate, tuning, triadsOnly);
    for (const auto& c : triads.chords)
        if (c.chord)
            CHECK (c.chord->quality().intervals.size() == 3);
}

#include "../src/analysis/NoteModel.h"

TEST_CASE ("Note model hears the notes of a chord", "[transcription]")
{
    // C major triad (C4 E4 G4), harmonic tones, 3 s at 22050 Hz.
    const double rate = analysis::detail::NotePosteriorgram::sampleRate;
    std::vector<float> audio (static_cast<std::size_t> (rate * 3), 0.0f);
    for (const int midi : { 60, 64, 67 })
    {
        const double f0 = 440.0 * std::pow (2.0, (midi - 69) / 12.0);
        for (std::size_t i = 0; i < audio.size(); ++i)
            for (int h = 1; h <= 6; ++h)
                audio[i] += static_cast<float> (0.1 / h * std::sin (2.0 * kPi * f0 * h * static_cast<double> (i) / rate));
    }
    const auto notes = analysis::detail::transcribeNotes (audio);
    REQUIRE (notes.frames.size() > 200);
    CHECK_THAT (notes.times[86], WithinAbs (86 * 256 / rate, 0.02));

    std::array<double, 88> mean {};
    for (std::size_t t = 20; t + 20 < notes.frames.size(); ++t)
        for (std::size_t k = 0; k < 88; ++k)
            mean[k] += notes.frames[t][k];
    std::vector<int> top;
    for (int pass = 0; pass < 3; ++pass)
    {
        const auto it = std::max_element (mean.begin(), mean.end());
        top.push_back (static_cast<int> (it - mean.begin()) + 21);
        *it = -1.0;
    }
    std::sort (top.begin(), top.end());
    CHECK (top == std::vector<int> { 60, 64, 67 });
}
