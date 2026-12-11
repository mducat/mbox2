#include <mbox/sound/Percussion.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace mbox::sound
{

namespace
{
    constexpr double kTwoPi = 2.0 * std::numbers::pi;

    float decayFor (double tauSeconds, double sampleRate) noexcept
    {
        return static_cast<float> (std::exp (-1.0 / (std::max (1.0e-4, tauSeconds) * sampleRate)));
    }

    // Frequencies of the six square oscillators of an analog hi-hat / cymbal.
    constexpr std::array<double, 6> kMetal { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };
} // namespace

std::string_view drumName (Drum d) noexcept
{
    switch (d)
    {
        case Drum::kick:      return "Grosse caisse";
        case Drum::snare:     return "Caisse claire";
        case Drum::closedHat: return "Charleston ferm\xc3\xa9";
        case Drum::openHat:   return "Charleston ouvert";
        case Drum::clap:      return "Clap";
        case Drum::rim:       return "Rimshot";
        case Drum::clave:     return "Clave";
        case Drum::cowbell:   return "Cloche";
        case Drum::lowTom:    return "Tom grave";
        case Drum::highTom:   return "Tom aigu";
        case Drum::shaker:    return "Shaker";
        case Drum::conga:     return "Conga";
        case Drum::count:     break;
    }
    return "?";
}

int generalMidiNote (Drum d) noexcept
{
    switch (d)
    {
        case Drum::kick:      return 36;
        case Drum::snare:     return 38;
        case Drum::closedHat: return 42;
        case Drum::openHat:   return 46;
        case Drum::clap:      return 39;
        case Drum::rim:       return 37;
        case Drum::clave:     return 75;
        case Drum::cowbell:   return 56;
        case Drum::lowTom:    return 45;
        case Drum::highTom:   return 50;
        case Drum::shaker:    return 70;
        case Drum::conga:     return 63;
        case Drum::count:     break;
    }
    return 36;
}

//==============================================================================
void DrumVoice::Svf::set (double cutoffHz, double q, double sampleRate) noexcept
{
    const double fc = std::clamp (cutoffHz, 10.0, 0.49 * sampleRate);
    g = static_cast<float> (std::tan (std::numbers::pi * fc / sampleRate));
    k = static_cast<float> (1.0 / std::max (0.1, q));
    ic1 = ic2 = 0.0f;
}

DrumVoice::Svf::Out DrumVoice::Svf::process (float x) noexcept
{
    const float a1 = 1.0f / (1.0f + g * (g + k));
    const float a2 = g * a1;
    const float a3 = g * a2;
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    return { v2, v1, x - k * v1 - v2 };
}

float DrumVoice::noise() noexcept
{
    rng = rng * 1664525u + 1013904223u;
    return static_cast<float> (static_cast<std::int32_t> (rng)) / 2147483648.0f;
}

void DrumVoice::start (Drum kind, double sampleRate, float velocity, std::uint32_t noiseSeed) noexcept
{
    drum = kind;
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    vel = std::clamp (velocity, 0.0f, 1.0f);
    rng = noiseSeed | 1u;
    n = 0;
    phase.fill (0.0);
    released = false;
    releaseGain = 1.0f;
    releaseDecay = decayFor (0.015, sr);
    ampEnv = noiseEnv = 1.0f;
    freqStart = freqEnd = freq = 0.0;
    sweepCoef = 0.0;

    switch (kind)
    {
        case Drum::kick:
            freqStart = 150.0; freqEnd = 48.0; sweepCoef = decayFor (0.035, sr);
            ampDecay = decayFor (0.32, sr); noiseDecay = decayFor (0.003, sr);
            f1.set (3000.0, 0.7, sr);
            break;
        case Drum::snare:
            ampDecay = decayFor (0.06, sr); noiseDecay = decayFor (0.11, sr);
            f1.set (1800.0, 0.7, sr);
            f2.set (7000.0, 0.7, sr);
            break;
        case Drum::closedHat:
        case Drum::openHat:
            ampDecay = decayFor (kind == Drum::closedHat ? 0.022 : 0.24, sr);
            f1.set (9500.0, 1.0, sr);
            f2.set (7000.0, 0.7, sr);
            break;
        case Drum::clap:
            f1.set (1200.0, 1.6, sr);
            break;
        case Drum::rim:
            ampDecay = decayFor (0.011, sr); noiseDecay = decayFor (0.004, sr);
            f1.set (4000.0, 0.7, sr);
            break;
        case Drum::clave:
            ampDecay = decayFor (0.045, sr);
            break;
        case Drum::cowbell:
            ampDecay = decayFor (0.025, sr); noiseDecay = decayFor (0.22, sr);
            f1.set (800.0, 1.4, sr);
            break;
        case Drum::lowTom:
        case Drum::highTom:
            freqStart = kind == Drum::lowTom ? 150.0 : 245.0;
            freqEnd   = kind == Drum::lowTom ? 98.0 : 168.0;
            sweepCoef = decayFor (0.07, sr);
            ampDecay = decayFor (kind == Drum::lowTom ? 0.3 : 0.22, sr);
            noiseDecay = decayFor (0.006, sr);
            f1.set (2500.0, 0.7, sr);
            break;
        case Drum::shaker:
            noiseDecay = decayFor (0.055, sr);
            f1.set (6500.0, 1.1, sr);
            break;
        case Drum::conga:
            freqStart = 360.0; freqEnd = 300.0; sweepCoef = decayFor (0.015, sr);
            ampDecay = decayFor (0.17, sr); noiseDecay = decayFor (0.004, sr);
            f1.set (3000.0, 0.8, sr);
            break;
        case Drum::count:
            break;
    }
    freq = freqStart;
    active = kind != Drum::count;
}

void DrumVoice::release() noexcept
{
    released = true;
}

float DrumVoice::next() noexcept
{
    if (! active)
        return 0.0f;

    const double t = static_cast<double> (n++) / sr;
    float out = 0.0f;
    float level = 0.0f; // envelope driving the end of the note

    auto sine = [this] (std::size_t i, double f)
    {
        phase[i] += f / sr;
        phase[i] -= std::floor (phase[i]);
        return static_cast<float> (std::sin (kTwoPi * phase[i]));
    };
    auto square = [this] (std::size_t i, double f)
    {
        phase[i] += f / sr;
        phase[i] -= std::floor (phase[i]);
        return phase[i] < 0.5 ? 1.0f : -1.0f;
    };
    auto sweep = [this]
    {
        freq = freqEnd + (freq - freqEnd) * sweepCoef;
        return freq;
    };

    switch (drum)
    {
        case Drum::kick:
        {
            const float body = sine (0, sweep()) * ampEnv;
            const float click = f1.process (noise()).low * noiseEnv * 0.35f;
            out = 0.95f * body + click;
            level = ampEnv;
            ampEnv *= ampDecay; noiseEnv *= noiseDecay;
            break;
        }
        case Drum::snare:
        {
            const float tone = (0.6f * sine (0, 185.0) + 0.4f * sine (1, 330.0)) * ampEnv;
            const float nz = f2.process (f1.process (noise()).high).low * noiseEnv;
            out = 0.45f * tone + 0.8f * nz;
            level = std::max (ampEnv, noiseEnv);
            ampEnv *= ampDecay; noiseEnv *= noiseDecay;
            break;
        }
        case Drum::closedHat:
        case Drum::openHat:
        {
            float metal = 0.0f;
            for (std::size_t i = 0; i < kMetal.size(); ++i)
                metal += square (i, kMetal[i] * 1.6);
            const float src = metal / 6.0f + 0.4f * noise();
            out = 0.7f * f2.process (f1.process (src).band).high * ampEnv;
            level = ampEnv;
            ampEnv *= ampDecay;
            break;
        }
        case Drum::clap:
        {
            float e = 0.0f;
            for (int k = 0; k < 3; ++k)
                if (t >= 0.011 * k)
                    e = std::max (e, static_cast<float> (std::exp (-(t - 0.011 * k) / 0.005)));
            if (t >= 0.022)
                e = std::max (e, 0.6f * static_cast<float> (std::exp (-(t - 0.022) / 0.11)));
            out = 1.4f * f1.process (noise()).band * e;
            level = t < 0.03 ? 1.0f : e;
            break;
        }
        case Drum::rim:
        {
            const float tone = (0.6f * sine (0, 1650.0) + 0.5f * sine (1, 480.0)) * ampEnv;
            out = 0.7f * tone + 0.4f * f1.process (noise()).high * noiseEnv;
            level = ampEnv;
            ampEnv *= ampDecay; noiseEnv *= noiseDecay;
            break;
        }
        case Drum::clave:
        {
            out = 0.75f * (sine (0, 2480.0) + 0.15f * sine (1, 4960.0)) * ampEnv;
            level = ampEnv;
            ampEnv *= ampDecay;
            break;
        }
        case Drum::cowbell:
        {
            const float src = 0.5f * (square (0, 540.0) + square (1, 800.0));
            const float e = 0.65f * ampEnv + 0.35f * noiseEnv;
            out = 0.6f * f1.process (src).band * e;
            level = e;
            ampEnv *= ampDecay; noiseEnv *= noiseDecay;
            break;
        }
        case Drum::lowTom:
        case Drum::highTom:
        case Drum::conga:
        {
            const double f = sweep();
            float body = sine (0, f);
            if (drum == Drum::conga)
                body = 0.8f * body + 0.2f * sine (1, f * 1.52);
            out = 0.85f * body * ampEnv + 0.25f * f1.process (noise()).low * noiseEnv;
            level = ampEnv;
            ampEnv *= ampDecay; noiseEnv *= noiseDecay;
            break;
        }
        case Drum::shaker:
        {
            const float attack = static_cast<float> (std::min (1.0, t / 0.012));
            out = 0.8f * f1.process (noise()).band * attack * noiseEnv;
            level = t < 0.012 ? 1.0f : noiseEnv;
            if (t >= 0.012)
                noiseEnv *= noiseDecay;
            break;
        }
        case Drum::count:
            break;
    }

    if (released)
    {
        releaseGain *= releaseDecay;
        level *= releaseGain;
    }

    if ((level < 1.0e-4f && t > 0.01) || t > 3.0)
        active = false;

    return out * vel * releaseGain;
}

} // namespace mbox::sound
