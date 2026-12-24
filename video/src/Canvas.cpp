#include "mbox/video/Canvas.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace mbox::video
{

namespace
{
    /** Ordered dither, -0.5..0.5: hides the steps of dark gradients, and costs the encoder less than noise. */
    float dither (int x, int y) noexcept
    {
        static constexpr std::array<int, 64> bayer {
             0, 32,  8, 40,  2, 34, 10, 42, 48, 16, 56, 24, 50, 18, 58, 26,
            12, 44,  4, 36, 14, 46,  6, 38, 60, 28, 52, 20, 62, 30, 54, 22,
             3, 35, 11, 43,  1, 33,  9, 41, 51, 19, 59, 27, 49, 17, 57, 25,
            15, 47,  7, 39, 13, 45,  5, 37, 63, 31, 55, 23, 61, 29, 53, 21 };
        return (static_cast<float> (bayer[static_cast<std::size_t> ((y & 7) * 8 + (x & 7))]) + 0.5f) / 64.0f - 0.5f;
    }

    /** Running average over 2 * radius + 1 pixels, along one axis, edges repeated. */
    void boxBlur (const float* in, float* out, int count, int step, int radius)
    {
        const float scale = 1.0f / static_cast<float> (2 * radius + 1);
        for (int c = 0; c < 3; ++c)
        {
            auto at = [&] (int i) { return in[std::clamp (i, 0, count - 1) * step + c]; };
            float sum = 0.0f;
            for (int i = -radius; i <= radius; ++i)
                sum += at (i);
            for (int i = 0; i < count; ++i)
            {
                out[i * step + c] = sum * scale;
                sum += at (i + radius + 1) - at (i - radius);
            }
        }
    }
}

Colour fromHsv (float hue, float s, float v) noexcept
{
    const float h = (hue - std::floor (hue)) * 6.0f;
    auto channel = [&] (float offset)
    {
        const float k = std::fmod (offset + h, 6.0f);
        return v * (1.0f - s * std::clamp (std::min (k, 4.0f - k), 0.0f, 1.0f));
    };
    return { channel (5.0f), channel (3.0f), channel (1.0f) };
}

Canvas::Canvas (int width, int height)
    : w (std::max (1, width)), h (std::max (1, height)), light (static_cast<std::size_t> (w) * static_cast<std::size_t> (h) * 3)
{
}

void Canvas::clear (Colour c)
{
    for (std::size_t i = 0; i < light.size(); i += 3)
    {
        light[i] = c.r;
        light[i + 1] = c.g;
        light[i + 2] = c.b;
    }
}

void Canvas::line (Point a, Point b, float thickness, Colour c)
{
    // Thinner than a pixel: one pixel wide, dimmer.
    float gain = 1.0f;
    if (thickness < 1.0f)
    {
        gain = std::max (0.0f, thickness);
        thickness = 1.0f;
    }
    if (! (std::isfinite (a.x) && std::isfinite (a.y) && std::isfinite (b.x) && std::isfinite (b.y)) || gain <= 0.0f)
        return;

    const float reach = 0.5f * thickness + 0.5f;
    const float dx = b.x - a.x, dy = b.y - a.y;
    const float length2 = dx * dx + dy * dy;
    const float length = std::sqrt (length2);
    const float inverse = length2 > 1.0e-9f ? 1.0f / length2 : 0.0f;

    const int y0 = std::max (0, static_cast<int> (std::floor (std::max (-1.0f, std::min (a.y, b.y) - reach))));
    const int y1 = std::min (h - 1, static_cast<int> (std::ceil (std::min (static_cast<float> (h), std::max (a.y, b.y) + reach))));
    const float left = std::min (a.x, b.x) - reach, right = std::max (a.x, b.x) + reach;

    for (int y = y0; y <= y1; ++y)
    {
        const float py = static_cast<float> (y) + 0.5f;
        float from = left, to = right;
        if (std::abs (dy) > 1.0e-3f)
        {
            // The band of the infinite line on this row.
            const float centre = a.x + (py - a.y) * dx / dy;
            const float half = reach * length / std::abs (dy);
            from = std::max (from, centre - half);
            to = std::min (to, centre + half);
        }
        const int x0 = static_cast<int> (std::max (0.0f, std::floor (from - 0.5f)));
        const int x1 = static_cast<int> (std::min (static_cast<float> (w - 1), std::ceil (to)));
        for (int x = x0; x <= x1; ++x)
        {
            const float px = static_cast<float> (x) + 0.5f;
            const float t = std::clamp (((px - a.x) * dx + (py - a.y) * dy) * inverse, 0.0f, 1.0f);
            const float ex = px - a.x - t * dx, ey = py - a.y - t * dy;
            const float cover = reach - std::sqrt (ex * ex + ey * ey);
            if (cover > 0.0f)
                add (x, y, c, std::min (1.0f, cover) * gain);
        }
    }
}

void Canvas::polyline (std::span<const Point> points, float thickness, Colour c, bool closed)
{
    if (points.size() < 2)
        return;

    // Joints would be lit twice by separate segments: each pixel keeps the best
    // coverage of the segments around it. Done by drawing each segment without
    // the round end it shares with the next one.
    float gain = 1.0f;
    if (thickness < 1.0f)
    {
        gain = std::max (0.0f, thickness);
        thickness = 1.0f;
    }
    if (gain <= 0.0f)
        return;
    const float reach = 0.5f * thickness + 0.5f;
    const std::size_t count = points.size();
    const std::size_t segments = closed ? count : count - 1;

    auto distance2 = [] (float px, float py, Point a, Point b)
    {
        const float dx = b.x - a.x, dy = b.y - a.y, l = dx * dx + dy * dy;
        const float t = l > 1.0e-9f ? std::clamp (((px - a.x) * dx + (py - a.y) * dy) / l, 0.0f, 1.0f) : 0.0f;
        const float ex = px - a.x - t * dx, ey = py - a.y - t * dy;
        return ex * ex + ey * ey;
    };

    for (std::size_t s = 0; s < segments; ++s)
    {
        const Point a = points[s], b = points[(s + 1) % count];
        const bool hasPrevious = closed || s > 0, hasNext = closed || s + 1 < segments;
        const Point previous = hasPrevious ? points[(s + count - 1) % count] : a;
        const Point next = hasNext ? points[(s + 2) % count] : b;
        if (! (std::isfinite (a.x) && std::isfinite (a.y) && std::isfinite (b.x) && std::isfinite (b.y)))
            continue;

        const float dx = b.x - a.x, dy = b.y - a.y, length = std::sqrt (dx * dx + dy * dy);
        const int y0 = std::max (0, static_cast<int> (std::floor (std::max (-1.0f, std::min (a.y, b.y) - reach))));
        const int y1 = std::min (h - 1, static_cast<int> (std::ceil (std::min (static_cast<float> (h), std::max (a.y, b.y) + reach))));
        for (int y = y0; y <= y1; ++y)
        {
            const float py = static_cast<float> (y) + 0.5f;
            float from = std::min (a.x, b.x) - reach, to = std::max (a.x, b.x) + reach;
            if (std::abs (dy) > 1.0e-3f)
            {
                const float centre = a.x + (py - a.y) * dx / dy, half = reach * length / std::abs (dy);
                from = std::max (from, centre - half);
                to = std::min (to, centre + half);
            }
            const int x0 = static_cast<int> (std::max (0.0f, std::floor (from - 0.5f)));
            const int x1 = static_cast<int> (std::min (static_cast<float> (w - 1), std::ceil (to)));
            for (int x = x0; x <= x1; ++x)
            {
                const float px = static_cast<float> (x) + 0.5f;
                const float d = distance2 (px, py, a, b);
                if (d >= reach * reach)
                    continue;
                // The closest of the neighbouring segments owns the pixel (the earlier one on a tie).
                if ((hasPrevious && distance2 (px, py, previous, a) <= d) || (hasNext && distance2 (px, py, b, next) < d))
                    continue;
                add (x, y, c, std::min (1.0f, reach - std::sqrt (d)) * gain);
            }
        }
    }
}

void Canvas::disc (Point centre, float radius, Colour c)
{
    float gain = 1.0f;
    if (radius < 0.7f) // too small to be seen whole
    {
        gain = std::max (0.0f, radius / 0.7f);
        gain *= gain;
        radius = 0.7f;
    }
    line (centre, centre, 2.0f * radius, c * gain);
}

void Canvas::ring (Point p, float radius, float thickness, Colour c)
{
    float gain = 1.0f;
    if (thickness < 1.0f)
    {
        gain = std::max (0.0f, thickness);
        thickness = 1.0f;
    }
    if (radius <= 0.0f || gain <= 0.0f || ! std::isfinite (radius))
        return;
    const float reach = 0.5f * thickness + 0.5f, outer = radius + reach, inner = std::max (0.0f, radius - reach);
    const int y0 = static_cast<int> (std::max (0.0f, std::floor (p.y - outer)));
    const int y1 = static_cast<int> (std::min (static_cast<float> (h - 1), std::ceil (p.y + outer)));
    for (int y = y0; y <= y1; ++y)
    {
        const float dy = static_cast<float> (y) + 0.5f - p.y;
        const float o2 = outer * outer - dy * dy, i2 = inner * inner - dy * dy;
        if (o2 <= 0.0f)
            continue;
        const float o = std::sqrt (o2), i = i2 > 0.0f ? std::sqrt (i2) : 0.0f;
        auto span = [&] (float from, float to)
        {
            const int x0 = static_cast<int> (std::max (0.0f, std::floor (from)));
            const int x1 = static_cast<int> (std::min (static_cast<float> (w - 1), std::ceil (to)));
            for (int x = x0; x <= x1; ++x)
            {
                const float dx = static_cast<float> (x) + 0.5f - p.x;
                const float cover = reach - std::abs (std::sqrt (dx * dx + dy * dy) - radius);
                if (cover > 0.0f)
                    add (x, y, c, std::min (1.0f, cover) * gain);
            }
        };
        if (i > 3.0f)
        {
            // Two arcs, whole pixels apart so that none is lit twice.
            const float leftEnd = std::floor (p.x - i + 1.0f), rightStart = std::max (leftEnd + 1.0f, std::floor (p.x + i - 1.0f));
            span (p.x - o - 1.0f, leftEnd);
            span (rightStart, p.x + o + 1.0f);
        }
        else
            span (p.x - o - 1.0f, p.x + o + 1.0f);
    }
}

void Canvas::glow (Point p, float radius, Colour c)
{
    if (! (radius > 0.5f) || ! std::isfinite (p.x) || ! std::isfinite (p.y))
        return;
    const int y0 = static_cast<int> (std::max (0.0f, std::floor (p.y - radius)));
    const int y1 = static_cast<int> (std::min (static_cast<float> (h - 1), std::ceil (p.y + radius)));
    const int x0 = static_cast<int> (std::max (0.0f, std::floor (p.x - radius)));
    const int x1 = static_cast<int> (std::min (static_cast<float> (w - 1), std::ceil (p.x + radius)));
    const float inverse = 1.0f / (radius * radius);
    for (int y = y0; y <= y1; ++y)
    {
        const float dy = static_cast<float> (y) + 0.5f - p.y;
        for (int x = x0; x <= x1; ++x)
        {
            const float dx = static_cast<float> (x) + 0.5f - p.x;
            const float k = 1.0f - (dx * dx + dy * dy) * inverse;
            if (k > 0.0f)
                add (x, y, c, k * k * k);
        }
    }
}

void Canvas::fill (std::span<const Point> points, Colour c)
{
    if (points.size() < 3)
        return;
    float top = points[0].y, bottom = points[0].y;
    for (const auto& p : points)
    {
        if (! std::isfinite (p.x) || ! std::isfinite (p.y))
            return;
        top = std::min (top, p.y);
        bottom = std::max (bottom, p.y);
    }
    const int y0 = static_cast<int> (std::max (0.0f, std::floor (top)));
    const int y1 = static_cast<int> (std::min (static_cast<float> (h - 1), std::ceil (bottom)));

    constexpr int kLines = 4; // scan lines per pixel; exact coverage along x
    coverage.resize (static_cast<std::size_t> (w) + 2);
    std::vector<float> crossings;
    for (int y = y0; y <= y1; ++y)
    {
        std::fill (coverage.begin(), coverage.end(), 0.0f);
        bool any = false;
        for (int s = 0; s < kLines; ++s)
        {
            const float py = static_cast<float> (y) + (static_cast<float> (s) + 0.5f) / kLines;
            crossings.clear();
            for (std::size_t i = 0; i < points.size(); ++i)
            {
                const Point a = points[i], b = points[(i + 1) % points.size()];
                if ((a.y <= py) != (b.y <= py))
                    crossings.push_back (a.x + (py - a.y) * (b.x - a.x) / (b.y - a.y));
            }
            std::sort (crossings.begin(), crossings.end());
            for (std::size_t i = 0; i + 1 < crossings.size(); i += 2)
            {
                const float from = std::clamp (crossings[i], 0.0f, static_cast<float> (w));
                const float to = std::clamp (crossings[i + 1], 0.0f, static_cast<float> (w));
                if (to <= from)
                    continue;
                any = true;
                // Coverage stored as differences: a running sum gives each pixel.
                auto edge = [&] (float x, float sign)
                {
                    const auto i0 = static_cast<std::size_t> (x);
                    const float frac = x - static_cast<float> (i0);
                    coverage[i0] += sign * (1.0f - frac);
                    coverage[i0 + 1] += sign * frac;
                };
                edge (from, 1.0f);
                edge (to, -1.0f);
            }
        }
        if (! any)
            continue;
        float sum = 0.0f;
        for (int x = 0; x < w; ++x)
        {
            sum += coverage[static_cast<std::size_t> (x)];
            if (sum > 1.0e-3f)
                add (x, y, c, sum / kLines);
        }
    }
}

void Canvas::finish (float halo)
{
    if (halo > 0.0f)
    {
        constexpr int kScale = 4;
        const int sw = (w + kScale - 1) / kScale, sh = (h + kScale - 1) / kScale;
        const auto size = static_cast<std::size_t> (sw) * static_cast<std::size_t> (sh) * 3;
        small.assign (size, 0.0f);
        scratch.resize (size);
        for (int y = 0; y < h; ++y)
        {
            const float* in = row (y);
            float* out = small.data() + static_cast<std::size_t> (y / kScale) * static_cast<std::size_t> (sw) * 3;
            for (int x = 0; x < w; ++x)
                for (int c = 0; c < 3; ++c)
                    out[(x / kScale) * 3 + c] += std::min (2.0f, in[x * 3 + c]) * (1.0f / (kScale * kScale));
        }

        // Three passes of a box are close to a Gaussian.
        const int radius = std::max (1, std::min (w, h) / 150);
        for (int pass = 0; pass < 3; ++pass)
        {
            for (int y = 0; y < sh; ++y)
                boxBlur (small.data() + static_cast<std::size_t> (y) * static_cast<std::size_t> (sw) * 3,
                         scratch.data() + static_cast<std::size_t> (y) * static_cast<std::size_t> (sw) * 3, sw, 3, radius);
            for (int x = 0; x < sw; ++x)
                boxBlur (scratch.data() + x * 3, small.data() + x * 3, sh, sw * 3, radius);
        }

        const float amount = 1.6f * halo;
        for (int y = 0; y < h; ++y)
        {
            float* out = row (y);
            const float fy = std::clamp ((static_cast<float> (y) + 0.5f) / kScale - 0.5f, 0.0f, static_cast<float> (sh - 1));
            const int iy = static_cast<int> (fy);
            const float ty = fy - static_cast<float> (iy);
            const float* r0 = small.data() + static_cast<std::size_t> (iy) * static_cast<std::size_t> (sw) * 3;
            const float* r1 = small.data() + static_cast<std::size_t> (std::min (iy + 1, sh - 1)) * static_cast<std::size_t> (sw) * 3;
            for (int x = 0; x < w; ++x)
            {
                const float fx = std::clamp ((static_cast<float> (x) + 0.5f) / kScale - 0.5f, 0.0f, static_cast<float> (sw - 1));
                const int ix = static_cast<int> (fx), jx = std::min (ix + 1, sw - 1);
                const float tx = fx - static_cast<float> (ix);
                for (int c = 0; c < 3; ++c)
                {
                    const float a = r0[ix * 3 + c] + tx * (r0[jx * 3 + c] - r0[ix * 3 + c]);
                    const float b = r1[ix * 3 + c] + tx * (r1[jx * 3 + c] - r1[ix * 3 + c]);
                    out[x * 3 + c] += amount * (a + ty * (b - a));
                }
            }
        }
    }

    // Straight up to 0.6, then a soft shoulder: highlights keep their colour and never clip.
    for (auto& v : light)
        if (v > 0.6f)
            v = 0.6f + 0.4f * (v - 0.6f) / (v - 0.6f + 0.4f);
}

void Canvas::toBgra (std::uint8_t* out, std::size_t stride) const
{
    for (int y = 0; y < h; ++y)
    {
        const float* in = light.data() + static_cast<std::size_t> (y) * static_cast<std::size_t> (w) * 3;
        std::uint8_t* p = out + static_cast<std::size_t> (y) * stride;
        for (int x = 0; x < w; ++x, in += 3, p += 4)
        {
            const float d = 0.5f + dither (x, y);
            auto byte = [d] (float v) { return static_cast<std::uint8_t> (std::clamp (v * 255.0f + d, 0.0f, 255.0f)); };
            p[0] = byte (in[2]);
            p[1] = byte (in[1]);
            p[2] = byte (in[0]);
            p[3] = 255;
        }
    }
}

void Canvas::toNv12 (std::uint8_t* out) const
{
    const auto stride = static_cast<std::size_t> (w) * 3;
    for (int y = 0; y < h; ++y)
    {
        const float* in = light.data() + static_cast<std::size_t> (y) * stride;
        std::uint8_t* p = out + static_cast<std::size_t> (y) * static_cast<std::size_t> (w);
        for (int x = 0; x < w; ++x, in += 3)
        {
            const float luma = 0.2126f * in[0] + 0.7152f * in[1] + 0.0722f * in[2];
            p[x] = static_cast<std::uint8_t> (std::clamp (16.5f + 219.0f * luma + dither (x, y), 16.0f, 235.0f));
        }
    }
    std::uint8_t* p = out + static_cast<std::size_t> (w) * static_cast<std::size_t> (h);
    for (int y = 0; y + 1 < h; y += 2)
    {
        const float* a = light.data() + static_cast<std::size_t> (y) * stride;
        const float* b = a + stride;
        for (int x = 0; x + 1 < w; x += 2, a += 6, b += 6, p += 2)
        {
            const float r = 0.25f * (a[0] + a[3] + b[0] + b[3]);
            const float g = 0.25f * (a[1] + a[4] + b[1] + b[4]);
            const float bl = 0.25f * (a[2] + a[5] + b[2] + b[5]);
            const float luma = 0.2126f * r + 0.7152f * g + 0.0722f * bl;
            p[0] = static_cast<std::uint8_t> (std::clamp (128.5f + 224.0f * (bl - luma) / 1.8556f, 16.0f, 240.0f));
            p[1] = static_cast<std::uint8_t> (std::clamp (128.5f + 224.0f * (r - luma) / 1.5748f, 16.0f, 240.0f));
        }
    }
}

} // namespace mbox::video
