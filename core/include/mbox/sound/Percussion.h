#pragma once

#include <array>
#include <cstdint>
#include <string_view>

/**
    Synthesised percussion (no samples, no JUCE): kick, snare, hi-hats, clap,
    rim, clave, cowbell, toms, shaker, conga. Real-time safe: nothing
    allocates. Played by sound::VoicePool as Instrument::drum.
*/
namespace mbox::sound
{

enum class Drum : std::uint8_t
{
    kick = 0,
    snare,
    closedHat,
    openHat,
    clap,
    rim,
    clave,
    cowbell,
    lowTom,
    highTom,
    shaker,
    conga,
    count
};

inline constexpr int kNumDrums = static_cast<int> (Drum::count);

/** French display name: "Grosse caisse", "Caisse claire"... */
std::string_view drumName (Drum d) noexcept;

/** General MIDI percussion note (channel 10): kick 36, snare 38, closed hat 42... */
int generalMidiNote (Drum d) noexcept;

/** One percussion hit. */
class DrumVoice
{
public:
    void start (Drum kind, double sampleRate, float velocity, std::uint32_t noiseSeed) noexcept;

    /** Quick fade out (stop, or an open hi-hat choked by a closed one). */
    void release() noexcept;

    float next() noexcept;
    bool isActive() const noexcept { return active; }
    Drum kind() const noexcept { return drum; }

private:
    // Topology-preserving state variable filter (Zavalishin), low / band / high outputs.
    struct Svf
    {
        float g = 0, k = 1, ic1 = 0, ic2 = 0;
        void set (double cutoffHz, double q, double sampleRate) noexcept;
        struct Out { float low, band, high; };
        Out process (float x) noexcept;
    };

    float noise() noexcept;

    Drum drum = Drum::kick;
    double sr = 48000.0;
    float vel = 0.8f;
    std::uint32_t rng = 1;
    std::int64_t n = 0; // samples since start

    // Oscillators
    std::array<double, 6> phase {};
    double freqStart = 0, freqEnd = 0, sweepCoef = 0, freq = 0;

    // Envelopes (multiplicative decays)
    float ampEnv = 0, ampDecay = 0, noiseEnv = 0, noiseDecay = 0, releaseGain = 1, releaseDecay = 1;
    bool released = false;

    Svf f1, f2;
    bool active = false;
};

} // namespace mbox::sound
