#include "SpectrumMotifs.h"

#include "SpectrumTools.h"

namespace mbox::video
{

using namespace spectrum;

namespace
{
    /**
        Convex polygon that hides what is behind it, unlike Canvas::fill() which
        adds its light. Half a pixel larger than its outline, so that no gap
        shows between two faces that share an edge.
    */
    template <std::size_t N>
    void cover (Canvas& canvas, const std::array<Point, N>& p, Colour colour)
    {
        float area = 0.0f, top = p[0].y, bottom = p[0].y, left = p[0].x, right = p[0].x;
        for (std::size_t i = 0; i < N; ++i)
        {
            const Point a = p[i], b = p[(i + 1) % N];
            if (! std::isfinite (a.x) || ! std::isfinite (a.y))
                return;
            area += a.x * b.y - b.x * a.y;
            top = std::min (top, a.y);
            bottom = std::max (bottom, a.y);
            left = std::min (left, a.x);
            right = std::max (right, a.x);
        }
        if (std::abs (area) < 1.0e-3f)
            return;

        struct Edge { float nx, ny, k; };
        std::array<Edge, N> edges {};
        std::size_t count = 0;
        for (std::size_t i = 0; i < N; ++i)
        {
            const Point a = p[i], b = p[(i + 1) % N];
            const float dx = b.x - a.x, dy = b.y - a.y, length = std::sqrt (dx * dx + dy * dy);
            if (length < 1.0e-4f)
                continue;
            const float s = (area > 0.0f ? 1.0f : -1.0f) / length; // normals towards the inside
            const float nx = -dy * s, ny = dx * s;
            edges[count++] = { nx, ny, -(nx * a.x + ny * a.y) };
        }

        const auto w = static_cast<float> (canvas.width()), h = static_cast<float> (canvas.height());
        const int y0 = static_cast<int> (std::clamp (std::floor (top - 1.0f), 0.0f, h));
        const int y1 = static_cast<int> (std::clamp (std::ceil (bottom + 1.0f), 0.0f, h));
        for (int y = y0; y < y1; ++y)
        {
            const float py = static_cast<float> (y) + 0.5f;
            float from = std::max (0.0f, left - 1.0f), to = std::min (w, right + 1.0f);
            for (std::size_t e = 0; e < count; ++e)
            {
                const float rest = edges[e].ny * py + edges[e].k + 1.0f; // inside where nx * x + rest > 0
                if (edges[e].nx > 1.0e-5f)
                    from = std::max (from, -rest / edges[e].nx - 0.5f);
                else if (edges[e].nx < -1.0e-5f)
                    to = std::min (to, -rest / edges[e].nx + 0.5f);
                else if (rest <= 0.0f)
                    to = from;
            }
            if (! (to > from))
                continue;
            const int x0 = static_cast<int> (from), x1 = std::min (canvas.width(), static_cast<int> (std::ceil (to)));
            float* out = canvas.row (y) + x0 * 3;
            for (int x = x0; x < x1; ++x, out += 3)
            {
                const float px = static_cast<float> (x) + 0.5f;
                float inside = 1.0f;
                for (std::size_t e = 0; e < count; ++e)
                    inside = std::min (inside, edges[e].nx * px + edges[e].ny * py + edges[e].k + 1.0f);
                if (inside <= 0.0f)
                    continue;
                out[0] += inside * (colour.r - out[0]);
                out[1] += inside * (colour.g - out[1]);
                out[2] += inside * (colour.b - out[2]);
            }
        }
    }

    /** A face waiting for its turn: the furthest are painted first. */
    struct Face
    {
        std::array<Point, 4> corners;
        float depth;
        Colour colour;
    };

    void paint (Canvas& canvas, std::vector<Face>& faces)
    {
        std::sort (faces.begin(), faces.end(), [] (const Face& a, const Face& b) { return a.depth > b.depth; });
        for (const auto& f : faces)
            cover (canvas, f.corners, f.colour);
    }

    const Vec kLight = unit ({ -0.5f, 0.75f, -0.6f }); // in the axes of the picture: over the left shoulder

    /** Light sent back by a lit surface: how much of its colour, and how much white. */
    struct Shade { float diffuse, shine; };
    Shade shade (Vec turnedNormal)
    {
        const float d = std::max (0.0f, dot (turnedNormal, kLight));
        const float s = std::max (0.0f, dot (turnedNormal, unit (kLight + Vec { 0.0f, 0.0f, -1.0f })));
        const float s4 = s * s * s * s, s16 = s4 * s4 * s4 * s4;
        return { 0.16f + 0.84f * d, s16 * s16 };
    }
} // namespace

// -- Bars: the equaliser, with its peaks and its reflection --------------------------------
void drawBars (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [density, width, reflection, peaks] = parameters<4> (style);
    const auto w = static_cast<float> (canvas.width()), h = static_cast<float> (canvas.height());
    const float size = 0.5f * std::min (w, h);
    const float gain = gainOf (style.reaction);
    const int bars = std::clamp (static_cast<int> (std::lround (density * w / size)), 12, 160);
    const float margin = 0.05f * w, pitch = (w - 2.0f * margin) / static_cast<float> (bars), thick = width * pitch;
    const float ground = 0.70f * h, tallest = 0.58f * h;

    // Peaks: held by what the bar was during the last second, then falling.
    constexpr int kPast = 24;
    std::vector<Bands> past (kPast);
    for (int k = 0; k < kPast; ++k)
        track.bands (time - 0.05 * k, past[static_cast<std::size_t> (k)]);
    const float fall = 0.5f + 2.0f * style.speed;

    for (int i = 0; i < bars; ++i)
    {
        const float from = static_cast<float> (i) / static_cast<float> (bars), to = static_cast<float> (i + 1) / static_cast<float> (bars);
        const auto height = [&] (int k)
        {
            const float v = gain * peakIn (past[static_cast<std::size_t> (k)], from, to);
            return v / std::sqrt (1.0f + v * v * 0.35f); // strong reactions stay in the picture
        };
        const float level = std::min (1.0f, height (0));
        float peak = level;
        for (int k = 1; k < kPast; ++k)
        {
            const float age = 0.05f * static_cast<float> (k);
            peak = std::max (peak, std::min (1.0f, height (k)) - fall * age * age);
        }

        const float x = margin + (static_cast<float> (i) + 0.5f) * pitch, half = 0.5f * thick;
        const auto colour = tint (style, from);
        const float tall = std::max (0.006f * h, level * tallest);
        constexpr int kSlices = 12; // brighter towards the top
        for (int s = 0; s < kSlices; ++s)
        {
            const float a = static_cast<float> (s) / kSlices, b = static_cast<float> (s + 1) / kSlices;
            const float light = 0.22f + 0.70f * b * (0.35f + 0.65f * level);
            const std::array<Point, 4> slice { { { x - half, ground - a * tall }, { x + half, ground - a * tall }, { x + half, ground - b * tall }, { x - half, ground - b * tall } } };
            canvas.fill (slice, colour * light);
            const float away = 0.45f * b * level;
            const std::array<Point, 4> mirrored { { { x - half, ground + 0.012f * h + 0.42f * a * tall }, { x + half, ground + 0.012f * h + 0.42f * a * tall },
                                                    { x + half, ground + 0.012f * h + 0.42f * b * tall }, { x - half, ground + 0.012f * h + 0.42f * b * tall } } };
            canvas.fill (mirrored, colour * (reflection * (1.0f - b) * (1.0f - away)));
        }
        if (whole (peaks) == 0)
            continue;
        const float y = ground - std::max (tall, peak * tallest) - 0.012f * h;
        canvas.line ({ x - half, y }, { x + half, y }, std::max (1.0f, 0.007f * h), mix (colour, { 1.0f, 1.0f, 1.0f }, 0.35f) * (0.15f + 0.85f * std::min (1.0f, 2.0f * peak)));
    }
}

// -- Sparks: a fountain where each frequency throws its own, and a burst per attack ------------
void drawSparks (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [jets, height, rays, thickness] = parameters<4> (style);
    const auto w = static_cast<float> (canvas.width()), h = static_cast<float> (canvas.height());
    const float size = 0.5f * std::min (w, h);
    const float gain = gainOf (style.reaction);
    const float pace = 0.6f + 0.8f * style.speed; // slow motion .. quick
    const float ground = 0.94f * h;

    // The fountain. Sparks leave at fixed instants, so each one keeps its path from a frame to the next.
    constexpr double kEvery = 1.0 / 30.0;
    constexpr float kLife = 1.5f;
    const int columns = whole (jets);
    const auto newest = static_cast<std::int64_t> (std::floor (time / kEvery));
    const int emissions = static_cast<int> (kLife / pace / static_cast<float> (kEvery));
    const float gravity = 1.9f * h;
    Bands bands;
    for (int k = 0; k <= emissions; ++k)
    {
        const std::int64_t tick = newest - k;
        const double born = static_cast<double> (tick) * kEvery;
        track.bands (born, bands);
        const float age = static_cast<float> (time - born) * pace;
        if (age < 0.0f || age >= kLife)
            continue;
        for (int c = 0; c < columns; ++c)
        {
            const float across = (static_cast<float> (c) + 0.5f) / static_cast<float> (columns);
            const float v = std::min (1.3f, gain * levelAt (bands, across));
            const auto id = static_cast<std::uint32_t> (tick * columns + c);
            if (v < 0.03f + 0.35f * scatter (id, 1))
                continue;
            const float rise = (0.55f + 1.15f * std::sqrt (v)) * (0.8f + 0.2f * scatter (id, 2)) * height * h;
            const float drift = (scatter (id, 3) - 0.5f) * 0.35f * size;
            const auto place = [&] (float t) { return Point { (0.05f + 0.90f * across) * w + drift * t, ground - rise * t + 0.5f * gravity * t * t }; };
            const float left = 1.0f - age / kLife;
            const Point head = place (age), tail = place (std::max (0.0f, age - 0.035f));
            if (head.y > h)
                continue;
            canvas.line (tail, head, thickness * size * (0.007f + 0.010f * v), mix (tint (style, across), { 1.0f, 1.0f, 1.0f }, 0.5f * std::max (0.0f, 1.0f - 4.0f * age)) * (std::sqrt (left) * (0.55f + 0.75f * std::min (1.0f, v))));
        }
    }

    // One burst per attack: the louder a frequency at that moment, the further its sparks fly.
    constexpr double kBurst = 1.3;
    const int count = whole (rays);
    const auto& onsets = track.onsets();
    const auto end = std::upper_bound (onsets.begin(), onsets.end(), time, [] (double t, const Onset& o) { return t < o.time; });
    for (auto it = end; it != onsets.begin();)
    {
        --it;
        const float age = static_cast<float> (time - it->time) * pace;
        if (time - it->time > kBurst / pace)
            break;
        const auto id = static_cast<std::uint32_t> (it - onsets.begin());
        const Point centre { w * (0.18f + 0.64f * scatter (id, 21)), h * (0.18f + 0.30f * scatter (id, 22)) };
        const float left = std::max (0.0f, 1.0f - age / static_cast<float> (kBurst));
        const float power = std::sqrt (std::max (0.1f, it->strength));
        track.bands (it->time + 0.05, bands);
        for (int r = 0; r < count; ++r)
        {
            const auto ray = id * 131u + static_cast<std::uint32_t> (r);
            const float across = scatter (ray, 23), angle = kTurn * scatter (ray, 24);
            const float v = std::min (1.3f, gain * levelAt (bands, across));
            const float reach = size * power * (0.12f + 0.85f * std::sqrt (v)) * (0.6f + 0.4f * scatter (ray, 25));
            const auto place = [&] (float t)
            {
                const float out = reach * (1.0f - std::exp (-3.5f * t)); // slowed down by the air
                return Point { centre.x + std::cos (angle) * out, centre.y + std::sin (angle) * out + 0.16f * size * t * t };
            };
            canvas.line (place (std::max (0.0f, age - 0.06f)), place (age), thickness * size * 0.013f * (0.5f + 0.5f * left), tint (style, across) * (1.3f * power * left * (0.5f + 0.5f * std::min (1.0f, v))));
        }
        canvas.glow (centre, size * 0.42f * power, Colour { 1.0f, 0.93f, 0.80f } * (0.40f * power * std::max (0.0f, 1.0f - 6.0f * age)));
    }
}

// -- Lava: one drop per zone of the spectrum, which merge when they swell ------------------------
void drawLava (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [howMany, size, shine, aura] = parameters<4> (style);
    const int w = canvas.width(), h = canvas.height();
    const float unit = 0.5f * static_cast<float> (std::min (w, h));
    const float wide = static_cast<float> (w) / (2.0f * unit), high = static_cast<float> (h) / (2.0f * unit);
    const float gain = gainOf (style.reaction);
    Bands bands;
    track.bands (time, bands);

    const int count = whole (howMany);
    struct Drop { float x, y, power; Colour colour; };
    std::vector<Drop> drops (static_cast<std::size_t> (count));
    const double slow = time * 0.16 * static_cast<double> (style.speed);
    for (int i = 0; i < count; ++i)
    {
        const auto n = static_cast<std::uint32_t> (i);
        const float across = (static_cast<float> (i) + 0.5f) / static_cast<float> (count);
        const float v = std::min (1.6f, gain * peakIn (bands, static_cast<float> (i) / static_cast<float> (count), static_cast<float> (i + 1) / static_cast<float> (count)));
        const float a = kTurn * (turnsAt (slow, 0.7 + 0.6 * scatter (n, 31)) + scatter (n, 32));
        const float b = kTurn * (turnsAt (slow, 0.5 + 0.7 * scatter (n, 33)) + scatter (n, 34));
        // Large and slow at the bass end, small at the treble end.
        const float radius = size * (0.17f - 0.08f * across) * (0.55f + 1.30f * std::sqrt (v));
        drops[static_cast<std::size_t> (i)] = { wide * 0.78f * std::sin (a), high * 0.72f * std::sin (b + 0.5f * a), radius * radius, tint (style, across) * (0.30f + 0.85f * std::min (1.0f, v)) };
    }

    // One row at a time, drop after drop: loops that the compiler turns into vector code.
    enum { kField, kDx, kDy, kRed, kGreen, kBlue, kSums };
    const auto columnCount = static_cast<std::size_t> (w);
    std::array<std::vector<float>, kSums> sums;
    for (auto& s : sums)
        s.resize (columnCount);
    std::vector<float> columns (columnCount), pull (columnCount);
    for (std::size_t x = 0; x < columnCount; ++x)
        columns[x] = (static_cast<float> (x) + 0.5f) / unit - wide;

    for (int y = 0; y < h; ++y)
    {
        const float py = (static_cast<float> (y) + 0.5f) / unit - high;
        for (auto& s : sums)
            std::fill (s.begin(), s.end(), 0.0f);
        for (const auto& d : drops)
        {
            // Copies, and one output per loop: the compiler then knows that nothing overlaps.
            const float centre = d.x, power = d.power, ey = py - d.y, ey2 = ey * ey + 0.0015f;
            const float* const px = columns.data();
            float* const pulls = pull.data();
            for (int x = 0; x < w; ++x)
            {
                const float ex = px[x] - centre;
                pulls[x] = power / (ex * ex + ey2);
            }
            const auto add = [pulls, w] (std::vector<float>& sum, float k)
            {
                float* const out = sum.data();
                for (int x = 0; x < w; ++x)
                    out[x] += k * pulls[x];
            };
            add (sums[kField], 1.0f);
            add (sums[kRed], d.colour.r); // each drop tints what it holds
            add (sums[kGreen], d.colour.g);
            add (sums[kBlue], d.colour.b);
            float* const dx = sums[kDx].data();
            float* const dy = sums[kDy].data();
            const float k = -2.0f / power;
            for (int x = 0; x < w; ++x)
                dx[x] += k * pulls[x] * pulls[x] * (px[x] - centre);
            for (int x = 0; x < w; ++x)
                dy[x] += k * pulls[x] * pulls[x] * ey;
        }

        float* out = canvas.row (y);
        for (std::size_t x = 0; x < columnCount; ++x, out += 3)
        {
            const float field = sums[kField][x], dx = sums[kDx][x], dy = sums[kDy][x];
            if (field < 0.25f)
                continue; // too far from every drop to be seen
            const auto colour = Colour { sums[kRed][x], sums[kGreen][x], sums[kBlue][x] } * (1.0f / field);

            // Distance to the surface (field = 1), in pixels: an edge as sharp at any size.
            const float slope = std::sqrt (dx * dx + dy * dy) + 1.0e-4f;
            const float inside = std::clamp ((field - 1.0f) / slope * unit + 0.5f, 0.0f, 1.0f);
            // A rounded thickness: flat in the middle, steep at the edge, lit from the upper left.
            const float up = std::sqrt (std::max (0.0f, 1.0f - 1.0f / std::max (1.0f, field)));
            const float tilt = std::sqrt (std::max (0.0f, 1.0f - up * up)) / (slope + 4.0f * field); // no crease where two drops meet
            const float lit = std::max (0.0f, 0.42f * dx * tilt + 0.55f * dy * tilt + 0.72f * up);
            const float spark = shine * std::pow (std::max (0.0f, 0.23f * dx * tilt + 0.30f * dy * tilt + 0.93f * up), 40.0f);
            const float amount = inside * (0.20f + 0.85f * lit) + (1.0f - inside) * aura * (field * field * field - 0.0156f);
            out[0] += colour.r * amount + inside * spark;
            out[1] += colour.g * amount + inside * spark;
            out[2] += colour.b * amount + inside * spark;
        }
    }
}

// -- Planet: a ball whose regions rise with their frequency ---------------------------------------
void drawPlanet (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [extent, relief, regions, facets] = parameters<4> (style);
    const float gain = gainOf (style.reaction);
    const auto now = track.at (time);
    const Camera camera (canvas, turnsAt (time, 0.10 * style.speed), 0.35f, 4.2f, 1.0f);
    const float size = 0.5f * static_cast<float> (std::min (canvas.width(), canvas.height()));
    skyOfStars (canvas, turnsAt (time, 0.006 * style.speed), 0.4f + 0.6f * now.treble);

    Bands bands;
    track.bands (time, bands);
    bands = softened (bands);
    const int up = whole (facets) / 2, round = 2 * up;
    const float radius = extent + 0.05f * gain * now.bass;

    canvas.glow (camera.flat ({}), size * (0.95f + 0.35f * now.bass), tint (style, 0.1f) * (0.08f + 0.30f * now.bass + 0.15f * now.onset));

    struct Node { Vec at; float across, v; };
    std::vector<Node> nodes (static_cast<std::size_t> ((up + 1) * round));
    for (int j = 0; j <= up; ++j)
        for (int i = 0; i < round; ++i)
        {
            const float a = kTurn * static_cast<float> (i) / static_cast<float> (round), b = 0.5f * kTurn * static_cast<float> (j) / static_cast<float> (up);
            const Vec d { std::sin (b) * std::cos (a), -std::cos (b), std::sin (b) * std::sin (a) };
            // Soft patches over the ball, each one tied to a frequency.
            const Vec q = d * regions;
            const float patch = std::sin (3.1f * q.x + 1.7f * std::sin (2.3f * q.y + 0.6f)) + std::sin (2.7f * q.y + 1.9f * std::sin (2.1f * q.z + 2.0f))
                              + std::sin (3.3f * q.z + 1.5f * std::sin (2.6f * q.x + 4.0f));
            const float across = std::clamp (0.5f + 0.24f * patch, 0.0f, 1.0f);
            const float v = bounded (2.0f * gain * levelAt (bands, across), 1.2f);
            nodes[static_cast<std::size_t> (j * round + i)] = { camera.turn (d * (radius + relief * v)), across, v };
        }

    std::vector<Face> faces;
    faces.reserve (static_cast<std::size_t> (up * round));
    for (int j = 0; j < up; ++j)
        for (int i = 0; i < round; ++i)
        {
            const auto& a = nodes[static_cast<std::size_t> (j * round + i)];
            const auto& b = nodes[static_cast<std::size_t> (j * round + (i + 1) % round)];
            const auto& c = nodes[static_cast<std::size_t> ((j + 1) * round + (i + 1) % round)];
            const auto& d = nodes[static_cast<std::size_t> ((j + 1) * round + i)];
            const Vec middle = (a.at + b.at + c.at + d.at) * 0.25f;
            Vec normal = unit (cross (c.at - a.at, d.at - b.at)); // the diagonals: right at the poles too
            if (dot (normal, middle) < 0.0f)
                normal = normal * -1.0f;
            if (! camera.faces (middle, normal))
                continue;
            const auto lit = shade (normal);
            const float v = 0.25f * (a.v + b.v + c.v + d.v);
            const auto colour = tint (style, 0.25f * (a.across + b.across + c.across + d.across));
            const float edge = 1.0f - std::min (1.0f, std::abs (normal.z)); // the outline catches the light
            const float shine = 0.35f * lit.shine;
            faces.push_back ({ { camera.flat (a.at), camera.flat (b.at), camera.flat (c.at), camera.flat (d.at) }, middle.z,
                               colour * (0.42f * lit.diffuse + 0.75f * std::min (1.0f, v) + 0.18f * edge * edge) + Colour { shine, shine, shine } });
        }
    paint (canvas, faces);
}

// -- City: towers, the bass in the middle and the treble in the suburbs -----------------------------
void drawCity (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [streets, height, width, tilt] = parameters<4> (style);
    const float gain = gainOf (style.reaction);
    const auto now = track.at (time);
    const Camera camera (canvas, 0.09f + turnsAt (time, 0.05 * style.speed), tilt, 4.4f, 0.70f, 0.10f);

    const int side = whole (streets);
    const float cell = 2.7f / static_cast<float> (side), half = width * cell;
    // The sound spreads from the centre: the outer rings are a little late.
    constexpr int kRings = 12;
    std::array<Bands, kRings> rings;
    for (int r = 0; r < kRings; ++r)
        track.bands (time - 0.014 * r, rings[static_cast<std::size_t> (r)]);

    struct Tower { float x, z, depth, height, across, v; };
    std::vector<Tower> towers;
    towers.reserve (static_cast<std::size_t> (side * side));
    for (int i = 0; i < side; ++i)
        for (int j = 0; j < side; ++j)
        {
            const float x = (static_cast<float> (i) - 0.5f * static_cast<float> (side - 1)) * cell, z = (static_cast<float> (j) - 0.5f * static_cast<float> (side - 1)) * cell;
            const float far = std::sqrt (x * x + z * z) / (0.5f * static_cast<float> (side) * cell);
            if (far > 1.02f)
                continue;
            const float own = scatter (static_cast<std::uint32_t> (i), static_cast<std::uint32_t> (j));
            const float across = std::clamp (0.92f * far + 0.16f * (own - 0.5f), 0.0f, 1.0f);
            const auto ring = static_cast<std::size_t> (std::min (kRings - 1, static_cast<int> (far * (kRings - 1))));
            const float v = bounded (1.9f * gain * peakIn (rings[ring], across - 0.02f, across + 0.02f), 1.7f);
            towers.push_back ({ x, z, camera.turn ({ x, 0.0f, z }).z, 0.035f + 0.05f * own + height * v, across, v });
        }
    std::sort (towers.begin(), towers.end(), [] (const Tower& a, const Tower& b) { return a.depth > b.depth; });

    for (const auto& t : towers)
    {
        const float haze = 1.0f - 0.22f * std::clamp (t.depth + 0.7f, 0.0f, 2.2f);
        const auto colour = tint (style, t.across) * haze;
        const float on = std::min (1.0f, t.v);
        const auto corner = [&] (int c, float y)
        {
            constexpr std::array<Point, 4> square { { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } } };
            const Point q = square[static_cast<std::size_t> (c & 3)];
            return camera.turn ({ t.x + half * q.x, y, t.z + half * q.y });
        };
        for (int s = 0; s < 4; ++s)
        {
            constexpr std::array<Vec, 4> sides { { { 0.0f, 0.0f, -1.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { -1.0f, 0.0f, 0.0f } } };
            const Vec normal = camera.turn (sides[static_cast<std::size_t> (s)]);
            if (! camera.faces (corner (s, 0.0f), normal))
                continue;
            const float lit = 0.35f + 0.65f * std::max (0.0f, dot (normal, kLight));
            const int floors = std::clamp (static_cast<int> (t.height / 0.07f), 1, 14); // darker towards the street
            for (int k = 0; k < floors; ++k)
            {
                const float y0 = t.height * static_cast<float> (k) / static_cast<float> (floors), y1 = t.height * static_cast<float> (k + 1) / static_cast<float> (floors);
                const float up = static_cast<float> (k + 1) / static_cast<float> (floors);
                const std::array<Point, 4> wall { camera.flat (corner (s, y0)), camera.flat (corner (s + 1, y0)), camera.flat (corner (s + 1, y1)), camera.flat (corner (s, y1)) };
                cover (canvas, wall, colour * (lit * (0.06f + 0.10f * up + 0.75f * on * up * up)));
            }
        }
        const std::array<Point, 4> roof { camera.flat (corner (0, t.height)), camera.flat (corner (1, t.height)), camera.flat (corner (2, t.height)), camera.flat (corner (3, t.height)) };
        cover (canvas, roof, mix (colour, { 1.0f, 1.0f, 1.0f }, 0.30f * on) * (0.20f + 0.85f * on + 0.10f * now.onset));
    }
}

// -- Knot: a tube that swells where its frequency sounds ----------------------------------------------
void drawKnot (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [loops, thickness, swelling] = parameters<3> (style);
    const float gain = gainOf (style.reaction);
    const auto now = track.at (time);
    const Camera camera (canvas, turnsAt (time, 0.08 * style.speed), 0.45f + 0.25f * std::sin (kTurn * turnsAt (time, 0.03 * style.speed)), 4.6f, 0.94f);
    const float size = 0.5f * static_cast<float> (std::min (canvas.width(), canvas.height()));
    skyOfStars (canvas, turnsAt (time, 0.005 * style.speed), 0.3f + 0.7f * now.treble);
    canvas.glow (camera.flat ({}), size * 0.9f, tint (style, 0.5f) * (0.05f + 0.25f * now.onset));

    Bands bands;
    track.bands (time, bands);
    bands = softened (bands);
    const float lobes = 3.0f + 2.0f * loops; // odd, or the tube would close after one turn
    const auto curve = [lobes] (float u) // u in turns; three lobes: the trefoil
    {
        const float a = 2.0f * kTurn * u, b = lobes * kTurn * u, r = 0.52f + 0.21f * std::cos (b);
        return Vec { r * std::cos (a), 0.30f * std::sin (b), r * std::sin (a) };
    };

    constexpr int kAlong = 420, kAround = 20;
    struct Node { Vec at, normal; };
    std::vector<Node> nodes (static_cast<std::size_t> (kAlong * kAround));
    std::vector<float> across (kAlong), level (kAlong);
    for (int i = 0; i < kAlong; ++i)
    {
        const float u = static_cast<float> (i) / kAlong;
        const Vec p = curve (u), q = curve (u + 0.002f);
        const Vec along = unit (q - p), side = unit (cross (along, p + q)), up = cross (side, along);
        // The spectrum there and back on every lobe: the ends meet.
        const float w = 1.0f - std::abs (2.0f * (lobes * u - std::floor (lobes * u)) - 1.0f);
        const float v = bounded (2.0f * gain * levelAt (bands, w), 1.8f);
        across[static_cast<std::size_t> (i)] = w;
        level[static_cast<std::size_t> (i)] = v;
        const float radius = thickness + 0.018f * gain * now.bass + swelling * v;
        for (int k = 0; k < kAround; ++k)
        {
            const float a = kTurn * static_cast<float> (k) / kAround;
            const Vec out = side * std::cos (a) + up * std::sin (a);
            nodes[static_cast<std::size_t> (i * kAround + k)] = { camera.turn (p + out * radius), camera.turn (out) };
        }
    }

    std::vector<Face> faces;
    faces.reserve (static_cast<std::size_t> (kAlong * kAround / 2));
    for (int i = 0; i < kAlong; ++i)
        for (int k = 0; k < kAround; ++k)
        {
            const int i1 = (i + 1) % kAlong, k1 = (k + 1) % kAround;
            const auto& a = nodes[static_cast<std::size_t> (i * kAround + k)];
            const auto& b = nodes[static_cast<std::size_t> (i1 * kAround + k)];
            const auto& c = nodes[static_cast<std::size_t> (i1 * kAround + k1)];
            const auto& d = nodes[static_cast<std::size_t> (i * kAround + k1)];
            const Vec middle = (a.at + b.at + c.at + d.at) * 0.25f;
            const Vec normal = unit (a.normal + b.normal + c.normal + d.normal);
            Vec flat = unit (cross (c.at - a.at, d.at - b.at));
            if (dot (flat, normal) < 0.0f)
                flat = flat * -1.0f;
            if (! camera.faces (middle, flat))
                continue;
            const auto lit = shade (flat);
            const float haze = 1.0f - 0.45f * std::clamp (middle.z + 0.6f, 0.0f, 1.4f);
            const float shine = 0.55f * lit.shine * haze;
            const float v = std::min (1.0f, level[static_cast<std::size_t> (i)]);
            faces.push_back ({ { camera.flat (a.at), camera.flat (b.at), camera.flat (c.at), camera.flat (d.at) }, middle.z,
                               tint (style, across[static_cast<std::size_t> (i)]) * (haze * (0.45f * lit.diffuse + 0.70f * v * (0.45f + 0.55f * lit.diffuse))) + Colour { shine, shine, shine } });
        }
    paint (canvas, faces);
}

// -- Galaxy: thousands of stars, the bass in the core and the treble at the rim --------------------------
void drawGalaxy (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
{
    const auto [branches, winding, stars, tilt] = parameters<4> (style);
    const float gain = gainOf (style.reaction);
    const auto now = track.at (time);
    const Camera camera (canvas, -turnsAt (time, 0.045 * style.speed), tilt, 3.4f, 0.98f);
    const float size = 0.5f * static_cast<float> (std::min (canvas.width(), canvas.height()));
    skyOfStars (canvas, turnsAt (time, 0.003 * style.speed), 0.5f);

    Bands bands;
    track.bands (time, bands);

    // Each attack sends a wave through the disc.
    struct Wave { float radius, power; };
    std::vector<Wave> waves;
    const auto& onsets = track.onsets();
    const auto end = std::upper_bound (onsets.begin(), onsets.end(), time, [] (double t, const Onset& o) { return t < o.time; });
    for (auto it = end; it != onsets.begin() && waves.size() < 6;)
    {
        --it;
        const auto age = static_cast<float> (time - it->time);
        if (age > 1.4f)
            break;
        waves.push_back ({ 1.1f * age, it->strength * (1.0f - age / 1.4f) });
    }

    const auto count = static_cast<std::uint32_t> (whole (stars)), arms = static_cast<std::uint32_t> (whole (branches));
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const float r = 0.04f + 1.12f * std::pow (scatter (i, 41), 0.62f);
        const float spread = (scatter (i, 42) + scatter (i, 43) + scatter (i, 44) - 1.5f) * 0.13f;
        const float arm = static_cast<float> (i % arms) / static_cast<float> (arms);
        const float angle = kTurn * (arm + spread + winding * std::log (r + 0.10f));
        const float across = std::clamp ((r - 0.04f) / 1.12f, 0.0f, 1.0f);
        const float v = std::min (1.6f, gain * levelAt (bands, std::clamp (across + 0.05f * (scatter (i, 45) - 0.5f), 0.0f, 1.0f)));

        float lift = 0.0f, flash = 0.0f;
        for (const auto& wave : waves)
        {
            const float d = (r - wave.radius) / 0.07f;
            const float k = wave.power * std::exp (-d * d);
            lift += k;
            flash += k;
        }
        const float side = scatter (i, 46) - 0.5f; // above or below the disc
        const float y = side * (0.16f * std::exp (-3.0f * r) + 0.03f + 0.75f * v) + 0.10f * gain * lift;
        const Vec p = camera.turn ({ r * std::cos (angle), y, r * std::sin (angle) });
        const float near = camera.perspective (p);
        const float own = scatter (i, 47);
        const auto colour = mix (tint (style, across), { 1.0f, 1.0f, 1.0f }, 0.25f + 0.35f * std::min (1.0f, flash));
        const float light = (0.16f + 0.25f * own) + 0.85f * std::min (1.0f, v) + 0.6f * std::min (1.0f, flash);
        canvas.disc (camera.flat (p), near * (0.0022f + 0.0028f * own * own + 0.0050f * std::min (1.0f, v)), colour * light);
    }
    canvas.glow (camera.flat ({}), size * (0.22f + 0.16f * gain * now.bass), mix (tint (style, 0.05f), { 1.0f, 0.95f, 0.85f }, 0.35f) * (0.15f + 0.35f * now.bass));
}

} // namespace mbox::video
