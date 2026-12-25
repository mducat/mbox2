#include "SpectrumMotifs.h"

#include "SpectrumTools.h"

#include <vector>

namespace mbox::video
{

using namespace spectrum;

namespace
{
    constexpr Colour kWhite { 1.0f, 1.0f, 1.0f };

    float smooth (float v)
    {
        const float x = std::clamp (v, 0.0f, 1.0f);
        return x * x * (3.0f - 2.0f * x);
    }

    float halfSide (const Canvas& c) { return 0.5f * static_cast<float> (std::min (c.width(), c.height())); }

    /** What a particle becomes when its frequency sounds: larger, brighter, whiter. `size` in units of the scene. */
    void particle (Canvas& canvas, const Camera& camera, Vec turned, float size, Colour colour, float light, float v)
    {
        const float on = std::min (1.0f, v);
        canvas.disc (camera.flat (turned), camera.perspective (turned) * size * (1.0f + 1.3f * on), mix (colour, kWhite, 0.15f + 0.25f * on) * (light * (0.30f + 0.90f * on)));
    }

    /** Dimmer at the back of a scene about one unit deep. */
    float haze (Vec turned) { return 1.0f - 0.40f * std::clamp (0.5f + 0.6f * turned.z, 0.0f, 1.0f); }

    /** Direction number i of n, evenly spread over the sphere. */
    Vec direction (std::uint32_t i, std::uint32_t n)
    {
        const float y = 1.0f - 2.0f * (static_cast<float> (i) + 0.5f) / static_cast<float> (n), r = std::sqrt (std::max (0.0f, 1.0f - y * y));
        const float a = kTurn * static_cast<float> (std::fmod (static_cast<double> (i) * 0.6180339887498949, 1.0));
        return { r * std::cos (a), y, r * std::sin (a) };
    }

    /** One long path along the Aizawa attractor, centred, about one unit in radius. */
    const std::vector<Vec>& attractorPath()
    {
        static const std::vector<Vec> path = []
        {
            constexpr double a = 0.95, b = 0.7, c = 0.6, d = 3.5, e = 0.25, f = 0.1, step = 0.01;
            double x = 0.1, y = 0.0, z = 0.0;
            std::vector<Vec> points;
            points.reserve (60000);
            for (int i = -1000; i < 60000; ++i) // the beginning is not on the attractor yet
            {
                const double dx = (z - b) * x - d * y, dy = d * x + (z - b) * y;
                const double dz = c + a * z - z * z * z / 3.0 - (x * x + y * y) * (1.0 + e * z) + f * z * x * x * x;
                x += step * dx;
                y += step * dy;
                z += step * dz;
                if (i >= 0)
                    points.push_back (Vec { static_cast<float> (x), static_cast<float> (z - 0.65), static_cast<float> (y) } * 0.60f);
            }
            return points;
        }();
        return path;
    }
} // namespace

// -- Attractor: particles carried by a chaotic stream ---------------------------------------------
void drawAttractor (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [particles, grain, spread, tilt] = parameters<4> (style);
    const float gain = gainOf (style.reaction);
    const auto now = track.at (time);
    const Camera camera (canvas, turnsAt (time, 0.05 * style.speed), tilt, 3.6f, 0.86f);
    Bands bands;
    track.bands (time, bands);
    bands = softened (bands);

    const auto& path = attractorPath();
    const auto length = static_cast<double> (path.size() - 1);
    const double flow = time * 70.0 * style.speed; // steps of the path
    const float swell = 1.0f + 0.10f * gain * now.bass;
    const auto count = static_cast<std::uint32_t> (whole (particles));
    for (std::uint32_t i = 0; i < count; ++i)
    {
        double at = std::fmod (length * i / count + flow, length);
        if (at < 0.0)
            at += length;
        const auto k = static_cast<std::size_t> (at);
        const auto t = static_cast<float> (at - static_cast<double> (k));
        const Vec on = path[k] * (1.0f - t) + path[k + 1] * t;
        // The ends of the path do not meet: a particle fades out at one and in at the other.
        const auto end = static_cast<float> (std::min (at, length - at) / 200.0);

        const float across = std::clamp (std::sqrt (on.x * on.x + on.z * on.z) * 1.05f + 0.08f * (scatter (i, 51) - 0.5f), 0.0f, 1.0f); // bass on the axis
        const float v = bounded (2.0f * gain * levelAt (bands, across), 1.6f);
        const Vec stray { scatter (i, 52) - 0.5f, scatter (i, 53) - 0.5f, scatter (i, 54) - 0.5f };
        const Vec p = camera.turn (on * (swell + spread * v) + stray * (0.03f + 1.375f * spread * v));
        particle (canvas, camera, p, grain * (0.0030f + 0.0025f * scatter (i, 55)), tint (style, across), haze (p) * std::min (1.0f, end) * std::min (1.2f, 0.16f + 1.9f * across), v); // the axis is crowded
    }
}

// -- Tornado: the bass on the ground, the treble at the top -----------------------------------------
void drawTornado (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [particles, width, twist, balance] = parameters<4> (style);
    const float gain = gainOf (style.reaction);
    const auto now = track.at (time);
    const Camera camera (canvas, 0.0f, 0.24f, 3.6f, 0.84f, -0.06f);
    Bands bands;
    track.bands (time, bands);
    bands = softened (bands);

    const float spin = turnsAt (time, 0.50 * style.speed), sway = kTurn * turnsAt (time, 0.11 * style.speed);
    const auto count = static_cast<std::uint32_t> (whole (particles));
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const bool dust = i % 6 == 0; // thrown up around the foot
        float up = scatter (i, 61) + turnsAt (time, 0.12 * style.speed * (0.7 + 0.6 * scatter (i, 62)));
        up -= std::floor (up);
        const float v = bounded (1.8f * gain * levelAt (bands, dust ? 0.12f * scatter (i, 63) : up), 1.6f);
        const float wall = 0.80f + 0.35f * scatter (i, 64);
        const float radius = dust ? (0.15f + 0.65f * std::sqrt (scatter (i, 65))) * (1.0f + 0.25f * v) : (0.07f + width * std::pow (up, 1.5f)) * wall * (1.0f + 0.55f * v);
        const float height = dust ? up * (0.05f + 0.22f * v) : up * 1.60f;
        const float angle = kTurn * (scatter (i, 66) + spin + twist * std::log (1.0f / (radius + 0.05f)));
        const float lean = balance * (height + 0.15f);
        const Vec p = camera.turn ({ radius * std::cos (angle) + lean * std::sin (2.4f * height + sway), height - 0.80f, radius * std::sin (angle) + lean * std::cos (1.9f * height + sway) });
        const float ends = std::min ({ 1.0f, 12.0f * up, 7.0f * (1.0f - up) });
        particle (canvas, camera, p, 0.0032f + 0.0030f * scatter (i, 67), tint (style, dust ? 0.02f : up), ends * haze (p) * (dust ? 0.7f : std::min (1.0f, 0.16f + 1.5f * up)), v); // crowded at the foot
    }
    canvas.glow (camera.flat (camera.turn ({ 0.0f, -0.78f, 0.0f })), halfSide (canvas) * (0.30f + 0.25f * now.bass), tint (style, 0.05f) * (0.06f + 0.35f * now.bass));
}

// -- Ocean: the sound falls in the middle and moves away in waves --------------------------------------
void drawRipples (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [points, crest, delay, tilt] = parameters<4> (style);
    const float gain = gainOf (style.reaction);
    const Camera camera (canvas, 0.06f + turnsAt (time, 0.03 * style.speed), tilt, 3.6f, 0.86f, 0.05f);

    constexpr int kPast = 48;
    std::vector<Bands> past (kPast);
    for (int k = 0; k < kPast; ++k)
    {
        auto& b = past[static_cast<std::size_t> (k)];
        track.bands (time - static_cast<double> (delay) * k / (kPast - 1), b);
        b = softened (b);
    }

    const int side = whole (points);
    const float swell = kTurn * turnsAt (time, 0.12 * style.speed);
    for (int i = 0; i < side; ++i)
        for (int j = 0; j < side; ++j)
        {
            const float x = 2.4f * (static_cast<float> (i) / static_cast<float> (side - 1) - 0.5f), z = 2.4f * (static_cast<float> (j) / static_cast<float> (side - 1) - 0.5f);
            const float r = std::sqrt (x * x + z * z) / 1.2f;
            if (r >= 1.0f)
                continue;
            // Mirrored spectrum around the circle, so that it closes without a seam.
            const float across = std::abs (std::atan2 (z, x)) / (0.5f * kTurn);
            const float at = r * (kPast - 1);
            const auto k = static_cast<std::size_t> (at);
            const auto next = std::min (k + 1, past.size() - 1);
            const float t = at - static_cast<float> (k);
            // In the middle all the directions meet: they must agree on the height.
            const float spread = smooth (r * 4.0f), where = 0.25f + spread * (across - 0.25f);
            const float v = bounded (2.2f * gain * ((1.0f - t) * levelAt (past[k], where) + t * levelAt (past[next], where)), 1.5f) * (1.0f - 0.55f * r);
            const float wave = 0.022f * (std::sin (5.0f * x + swell) + std::sin (4.0f * z - 2.0f * swell + 1.0f));
            const Vec p = camera.turn ({ x, wave + crest * v - 0.10f, z });
            particle (canvas, camera, p, 0.0046f * 104.0f / points, tint (style, where), haze (p) * std::min (1.0f, 6.0f * (1.0f - r)), 1.2f * v);
        }
}

// -- Hyperspace: stars rushing to the eye ------------------------------------------------------------------
void drawHyperspace (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [particles, trail, weight, rotation] = parameters<4> (style);
    const float gain = gainOf (style.reaction);
    const auto now = track.at (time);
    const float size = halfSide (canvas);
    const Point centre { 0.5f * static_cast<float> (canvas.width()), 0.5f * static_cast<float> (canvas.height()) };
    Bands bands;
    track.bands (time, bands);
    const float roll = turnsAt (time, static_cast<double> (rotation) * style.speed);

    const auto count = static_cast<std::uint32_t> (whole (particles));
    constexpr float kNear = 0.06f;
    for (std::uint32_t i = 0; i < count; ++i)
    {
        float far = scatter (i, 71) - turnsAt (time, 0.45 * style.speed * (0.6 + 0.8 * scatter (i, 72)));
        far -= std::floor (far); // 1: just appeared, 0: past the eye
        const float side = scatter (i, 73);
        const float across = 1.0f - std::abs (2.0f * side - 1.0f); // bass at the top, treble at the bottom, both ways round
        const float v = bounded (1.6f * gain * levelAt (bands, across), 1.5f);
        const float radius = 0.07f + 0.75f * std::sqrt (scatter (i, 74));
        const float a = kTurn * (side + roll), sx = std::sin (a), sy = -std::cos (a);
        const auto place = [&] (float depth)
        {
            const float k = size * radius * 0.42f / (depth + kNear);
            return Point { centre.x + k * sx, centre.y + k * sy };
        };
        const float light = std::min (1.0f, 5.0f * (1.0f - far)) * (1.0f - 0.75f * far) * (0.22f + 1.0f * std::min (1.0f, v));
        const float thickness = weight * size * (0.0020f + 0.0035f * std::min (1.0f, v)) * std::min (3.5f, 0.55f / (far + kNear));
        canvas.line (place (far), place (far + 0.012f + trail * v * (0.3f + far)), thickness, mix (tint (style, across), kWhite, 0.25f) * light);
    }
    canvas.glow (centre, size * (0.10f + 0.22f * now.bass + 0.25f * now.onset), mix (tint (style, 0.1f), kWhite, 0.6f) * (0.05f + 0.16f * now.bass + 0.25f * now.onset));
}

// -- Morph: a cloud that goes from one solid to the next -------------------------------------------------------
void drawMorph (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [form, particles, grain, spread] = parameters<4> (style);
    const float gain = gainOf (style.reaction);
    const auto now = track.at (time);
    const Camera camera (canvas, turnsAt (time, 0.09 * style.speed), 0.42f, 3.8f, 0.94f);
    Bands bands;
    track.bands (time, bands);
    bands = softened (bands);

    const auto count = static_cast<std::uint32_t> (whole (particles));
    constexpr int kShapes = 4;
    const auto shape = [count] (int which, std::uint32_t i)
    {
        const Vec d = direction (i, count);
        switch (which)
        {
            case 1: // torus: the equator of the sphere outside, its poles inside
            {
                const float a = std::atan2 (d.z, d.x), b = 0.5f * kTurn * d.y, r = 0.50f + 0.24f * std::cos (b);
                return Vec { r * std::cos (a), 0.24f * std::sin (b), r * std::sin (a) };
            }
            case 2: // cube: the sphere pushed onto its faces
                return d * (0.46f / std::max ({ std::abs (d.x), std::abs (d.y), std::abs (d.z) }));
            case 3: // double helix and its rungs
            {
                const float turns = 0.42f * kTurn * 3.0f * d.y;
                if (i % 5 == 0)
                {
                    const float level = std::round (d.y * 14.0f) / 14.0f, a = 0.42f * kTurn * 3.0f * level, r = 0.60f * (scatter (i, 82) - 0.5f);
                    return Vec { r * std::cos (a), 0.80f * level, r * std::sin (a) };
                }
                const float a = turns + (i % 2 == 0 ? 0.0f : 0.5f * kTurn);
                return Vec { 0.30f * std::cos (a), 0.80f * d.y, 0.30f * std::sin (a) } + Vec { scatter (i, 83) - 0.5f, scatter (i, 84) - 0.5f, scatter (i, 85) - 0.5f } * 0.07f;
            }
            default: return d * 0.60f;
        }
    };

    // Each solid holds, then the particles leave one after the other.
    const double phase = std::max (0.0, time) * 0.40 * style.speed;
    const int only = whole (form); // 0: one after the other
    const int from = only > 0 ? only - 1 : static_cast<int> (std::fmod (std::floor (phase), kShapes)), to = (from + 1) % kShapes;
    const float moved = only > 0 ? 0.0f : static_cast<float> ((phase - std::floor (phase) - 0.55) / 0.45);
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const float across = std::clamp ((static_cast<float> (i) + 0.5f) / static_cast<float> (count) + 0.05f * (scatter (i, 86) - 0.5f), 0.0f, 1.0f); // from the top to the bottom of the sphere
        const float v = bounded (2.0f * gain * levelAt (bands, 1.0f - across), 1.5f);
        const float t = smooth (moved * 1.5f - 0.5f * scatter (i, 87));
        Vec p = shape (from, i);
        if (t > 0.0f)
            p = p * (1.0f - t) + shape (to, i) * t + direction (i, count) * (0.9f * t * (1.0f - t)); // around, not through
        p = p * (1.0f + 0.05f * gain * now.bass + (0.10f + spread * scatter (i, 88)) * v);
        const Vec q = camera.turn (p);
        particle (canvas, camera, q, grain * (0.0034f + 0.0022f * scatter (i, 89)), tint (style, 1.0f - across), haze (q), v);
    }
}

// -- Supernova: a star that every attack blows up ---------------------------------------------------------------
void drawSupernova (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [fragments, range, life, heart] = parameters<4> (style);
    const float gain = gainOf (style.reaction);
    const auto now = track.at (time);
    const Camera camera (canvas, turnsAt (time, 0.06 * style.speed), 0.30f, 3.6f, 0.95f);
    const float size = halfSide (canvas);
    skyOfStars (canvas, turnsAt (time, 0.004 * style.speed), 0.5f);

    // The shells of the last attacks.
    const float pace = 0.6f + 0.8f * style.speed;
    Bands bands;
    const auto& onsets = track.onsets();
    const auto end = std::upper_bound (onsets.begin(), onsets.end(), time, [] (double t, const Onset& o) { return t < o.time; });
    int shells = 0;
    for (auto it = end; it != onsets.begin() && shells < 10; ++shells)
    {
        --it;
        const float age = static_cast<float> (time - it->time) * pace;
        if (age >= life)
            break;
        const auto id = static_cast<std::uint32_t> (it - onsets.begin());
        const float power = std::sqrt (std::clamp (it->strength, 0.08f, 1.0f)), left = 1.0f - age / life;
        const float travelled = 1.0f - std::exp (-2.2f * age);
        const Camera tilted (canvas, scatter (id, 91) + turnsAt (time, 0.06 * style.speed), 0.30f, 3.6f, 0.95f);
        track.bands (it->time + 0.05, bands); // what was sounding then
        const auto count = static_cast<std::uint32_t> (fragments * (0.35f + 0.65f * power));
        for (std::uint32_t i = 0; i < count; ++i)
        {
            // Plumes: neighbours carry close frequencies, placed differently at each attack.
            const Vec d = direction (i, count);
            const float across = std::clamp (0.5f + 0.25f * (std::sin (2.6f * d.x + kTurn * scatter (id, 95)) + std::sin (2.9f * d.y + kTurn * scatter (id, 96)) + std::sin (2.3f * d.z + kTurn * scatter (id, 97)))
                                             + 0.10f * (scatter (i, id + 92) - 0.5f), 0.0f, 1.0f);
            const float v = bounded (1.8f * gain * levelAt (bands, across), 1.5f);
            const float reach = range * power * (0.40f + 0.85f * v) * (0.70f + 0.40f * scatter (i, id + 93));
            const Vec p = tilted.turn (d * (reach * travelled + 0.08f));
            canvas.disc (tilted.flat (p), tilted.perspective (p) * (0.0050f + 0.0060f * std::min (1.0f, v)) * (0.5f + 0.5f * left),
                         mix (tint (style, across), kWhite, 0.5f * std::max (0.0f, 1.0f - 3.0f * age)) * (haze (p) * left * (0.45f + 0.95f * std::min (1.0f, v)) * std::min (1.0f, 0.05f + 1.6f * travelled * travelled)));
        }
    }

    // What remains of the star: it follows the sound between two attacks.
    track.bands (time, bands);
    constexpr std::uint32_t kCore = 700;
    for (std::uint32_t i = 0; i < kCore; ++i)
    {
        const float across = scatter (i, 94);
        const float v = bounded (1.8f * gain * levelAt (bands, across), 1.5f);
        const Vec p = camera.turn (direction (i, kCore) * heart * (0.07f + 0.04f * gain * now.bass + 0.16f * v));
        particle (canvas, camera, p, 0.0035f, tint (style, across), 0.30f, v);
    }
    canvas.glow (camera.flat ({}), heart * size * (0.18f + 0.40f * now.onset + 0.10f * now.bass), mix (tint (style, 0.1f), kWhite, 0.5f) * (0.08f + 0.12f * now.level + 0.40f * now.onset));
}

} // namespace mbox::video
