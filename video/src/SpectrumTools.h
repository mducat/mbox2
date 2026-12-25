#pragma once

#include "mbox/video/Motifs.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <numbers>

/** What the motifs of the frequencies share: reading the spectrum, repeatable chance, a camera. */
namespace mbox::video::spectrum
{

constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
using Bands = std::array<float, FeatureTrack::kBands>;

inline int whole (float v) { return static_cast<int> (std::lround (v)); }

/** 1 for the default setting, 0.25 .. 2.5 at the ends. */
inline float gainOf (float setting) { return setting < 0.5f ? 0.25f + 1.5f * setting : 1.0f + 3.0f * (setting - 0.5f); }

inline float turnsAt (double time, double turnsPerSecond) { return static_cast<float> (std::fmod (time * turnsPerSecond, 1.0)); }

/** The useful part of the spectrum, `across` 0 (bass) .. 1 (treble), contrasted so that the peaks stand out. */
inline float levelAt (const Bands& b, float across)
{
    const float p = (0.04f + 0.80f * std::clamp (across, 0.0f, 1.0f)) * (FeatureTrack::kBands - 1);
    const auto i = static_cast<std::size_t> (p);
    const auto j = std::min (i + 1, b.size() - 1);
    const float v = b[i] + (p - static_cast<float> (i)) * (b[j] - b[i]);
    return v * v;
}

/** Loudest level between two positions: a narrow peak is never missed. */
inline float peakIn (const Bands& b, float from, float to)
{
    constexpr int kReads = 6;
    float best = 0.0f;
    for (int i = 0; i < kReads; ++i)
        best = std::max (best, levelAt (b, from + (to - from) * (static_cast<float> (i) + 0.5f) / kReads));
    return best;
}

/** The spectrum blurred over a third of an octave each way, for surfaces: a lone peak makes a hill rather than a needle. */
inline Bands softened (const Bands& b)
{
    constexpr int kReach = 8;
    Bands out {};
    for (int i = 0; i < FeatureTrack::kBands; ++i)
    {
        float sum = 0.0f;
        for (int k = -kReach; k <= kReach; ++k)
        {
            const float v = b[static_cast<std::size_t> (std::clamp (i + k, 0, FeatureTrack::kBands - 1))];
            sum += static_cast<float> (kReach + 1 - std::abs (k)) * v * v;
        }
        out[static_cast<std::size_t> (i)] = std::sqrt (sum) / static_cast<float> (kReach + 1); // levelAt() squares it
    }
    return out;
}

/** Follows small values and never exceeds `most`. */
inline float bounded (float v, float most) { return v / (1.0f + v / most); }

/** Always the same number 0..1 for the same integers. */
inline float scatter (std::uint32_t a, std::uint32_t b = 0)
{
    std::uint32_t v = a * 0x9e3779b1u ^ (b + 0x7f4a7c15u) * 0x85ebca6bu;
    v = (v ^ (v >> 15)) * 0x2c1b3c6du;
    v = (v ^ (v >> 12)) * 0x297a2d39u;
    return static_cast<float> ((v ^ (v >> 15)) >> 8) / 16777216.0f;
}

/** Position on the palette of a frequency: from one end to the other without coming back. */
inline Colour tint (const Style& style, float across) { return paletteColour (style.palette, 0.02f + (style.palette == Palette::notes ? 0.80f : 0.48f) * across); }

// -- Space ---------------------------------------------------------------------------

struct Vec
{
    float x = 0.0f, y = 0.0f, z = 0.0f;

    friend Vec operator+ (Vec a, Vec b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
    friend Vec operator- (Vec a, Vec b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    friend Vec operator* (Vec a, float k) { return { a.x * k, a.y * k, a.z * k }; }
};

inline float dot (Vec a, Vec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec cross (Vec a, Vec b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
inline Vec unit (Vec a)
{
    const float l = std::sqrt (dot (a, a));
    return l > 1.0e-9f ? a * (1.0f / l) : Vec { 0.0f, 1.0f, 0.0f };
}

/** Looks at the origin (y up) from `distance`, after turning the scene around y (turns) and tilting it (radians, > 0: from above). */
class Camera
{
public:
    Camera (const Canvas& c, float yawTurns, float tilt, float dist, float zoom, float lift = 0.0f)
        : cy (std::cos (yawTurns * kTurn)), sy (std::sin (yawTurns * kTurn)), ct (std::cos (tilt)), st (std::sin (tilt)), distance (dist),
          scale (zoom * dist * 0.5f * static_cast<float> (std::min (c.width(), c.height()))),
          centre { 0.5f * static_cast<float> (c.width()), 0.5f * static_cast<float> (c.height()) + lift * 0.5f * static_cast<float> (std::min (c.width(), c.height())) }
    {
    }

    /** To the axes of the picture: x right, y up, z away from the eye (0 = the origin of the scene). */
    Vec turn (Vec p) const
    {
        const float x = cy * p.x + sy * p.z, z = cy * p.z - sy * p.x;
        return { x, ct * p.y + st * z, ct * z - st * p.y };
    }

    /** A turned point: where it falls, in pixels. */
    Point flat (Vec t) const
    {
        const float k = perspective (t);
        return { centre.x + k * t.x, centre.y - k * t.y };
    }

    /** Pixels per unit of the scene at that depth. */
    float perspective (Vec t) const { return scale / std::max (0.05f * distance, distance + t.z); }

    /** Whether the eye is on the side that the normal of a face points to. */
    bool faces (Vec turnedPoint, Vec turnedNormal) const { return dot (turnedPoint + Vec { 0.0f, 0.0f, distance }, turnedNormal) < 0.0f; }

private:
    float cy, sy, ct, st, distance, scale;
    Point centre;
};

/** A few faint stars behind the scene. */
inline void skyOfStars (Canvas& canvas, float turn, float light)
{
    const float size = 0.5f * static_cast<float> (std::min (canvas.width(), canvas.height()));
    const auto w = static_cast<float> (canvas.width()), h = static_cast<float> (canvas.height());
    for (std::uint32_t i = 0; i < 160; ++i)
    {
        float x = scatter (i, 11) + turn;
        x -= std::floor (x);
        const float v = scatter (i, 13);
        canvas.disc ({ x * w, scatter (i, 12) * h }, size * (0.0012f + 0.0022f * v), Colour { 0.75f, 0.82f, 1.0f } * (light * (0.15f + 0.6f * v * v)));
    }
}

} // namespace mbox::video::spectrum
