#pragma once

#include <mbox/theory/Tuning.h>

#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace mbox::video
{

/** What a motif can read about the sound at one instant. All levels are 0..1, relative to the loudest moment. */
struct Moment
{
    float level = 0.0f;  // overall loudness
    float bass = 0.0f, mid = 0.0f, treble = 0.0f;
    float onset = 0.0f;  // 1 on an attack, then falls back in ~0.2 s
};

/** An attack: a note or a hit starts here. */
struct Onset
{
    double time = 0.0;     // seconds
    float strength = 0.0f; // 0..1
};

/** A voice going from one note of a chord to one of the next (indices in their steps). */
struct VoiceMove
{
    int from = 0, to = 0;
    float cents = 0.0f; // up or down, by the shortest way
};

/** A chord held for some time: the notes that stand out between two changes of harmony. */
struct HeldChord
{
    double start = 0.0, end = 0.0; // seconds
    std::vector<int> steps;        // of the tuning, ascending; at least one
    int root = 0;                  // one of the steps: the root when the chord has a name, else the bass

    // Voice leading. When two chords do not have as many notes, voices part or meet.
    std::vector<VoiceMove> moves; // from the chord before; empty for the first one
    std::vector<float> heights;   // of each step, in cents: follows the voices, without a jump of an octave
};

/**
    Spectral analysis of a whole recording, sampled kRate times per second and
    smoothed (instant attack, soft release) so that it can be drawn directly.

    Everything is computed beforehand: a motif reads any instant, past ones
    included, which is what makes a frame a pure function of time (seeking,
    preview and parallel rendering all give the same picture).
*/
class FeatureTrack
{
public:
    static constexpr double kRate = 60.0;
    static constexpr int kOctaves = 8;          // from C1 to C9
    static constexpr int kBandsPerOctave = 24;
    static constexpr int kBands = kOctaves * kBandsPerOctave;

    /** Progress 0..1; return false to cancel (the track is then empty). */
    using Progress = std::function<bool (float)>;

    FeatureTrack() = default;

    /** Analyses a mono recording. Uses every core; safe on a background thread. */
    static FeatureTrack analyse (std::span<const float> samples, double sampleRate, const theory::Tuning& tuning,
                                 const Progress& progress = {});

    bool empty() const noexcept { return frames == 0; }
    double duration() const noexcept { return seconds; }

    /** Steps per octave of the tuning: size of the chroma. */
    int divisions() const noexcept { return tuning.divisions(); }
    const theory::Tuning& getTuning() const noexcept { return tuning; }

    // Times out of the recording read as silence.
    Moment at (double time) const noexcept;

    /** Level of band `position` (0..kBands-1, fractional: interpolated). Band 0 is C1, 24 bands per octave. */
    float band (double time, float position) const noexcept;

    /** All the bands of an instant at once (kBands values). */
    void bands (double time, std::span<float> out) const noexcept;

    /** Level of each step of the tuning, all octaves together (divisions() values). */
    void chroma (double time, std::span<float> out) const noexcept;

    /** The same, below middle C only: the bass notes. */
    void bassChroma (double time, std::span<float> out) const noexcept;

    /** Attacks, in time order. */
    const std::vector<Onset>& onsets() const noexcept { return attacks; }

    /** The chords one after the other, in time order; silences are left out. */
    const std::vector<HeldChord>& chords() const noexcept { return harmony; }

private:
    struct Position { std::size_t a, b; float mix; bool valid; };
    Position locate (double time) const noexcept;
    void read (const std::vector<std::uint8_t>& data, std::size_t stride, double time, std::span<float> out) const noexcept;

    theory::Tuning tuning;
    double seconds = 0.0;
    std::size_t frames = 0;
    std::vector<Moment> moments;
    // 8 bits are enough for drawing, and keep half an hour under 40 MB.
    std::vector<std::uint8_t> bandData, chromaData, bassData;
    std::vector<Onset> attacks;
    std::vector<HeldChord> harmony;
};

} // namespace mbox::video
