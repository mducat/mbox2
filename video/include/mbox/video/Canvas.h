#pragma once

#include <cstdint>
#include <span>
#include <vector>

namespace mbox::video
{

struct Colour
{
    float r = 0.0f, g = 0.0f, b = 0.0f;

    friend Colour operator* (Colour c, float k) noexcept { return { c.r * k, c.g * k, c.b * k }; }
    friend Colour operator+ (Colour a, Colour b) noexcept { return { a.r + b.r, a.g + b.g, a.b + b.b }; }
};

inline Colour mix (Colour a, Colour b, float t) noexcept { return a * (1.0f - t) + b * t; }

/** Hue in turns (cyclic), saturation and value 0..1. */
Colour fromHsv (float hue, float saturation, float value) noexcept;

struct Point
{
    float x = 0.0f, y = 0.0f;
};

/**
    Software canvas in floating point. Shapes add their light to what is
    already there (crossing lines get brighter) and are anti-aliased; finish()
    then spreads a halo around the bright parts and brings everything back to
    the displayable range.

    Positions are in pixels, origin at the top left.
*/
class Canvas
{
public:
    Canvas (int width, int height);

    int width() const noexcept { return w; }
    int height() const noexcept { return h; }

    void clear (Colour background = {});

    void line (Point a, Point b, float thickness, Colour);
    void polyline (std::span<const Point>, float thickness, Colour, bool closed = false);
    void disc (Point centre, float radius, Colour);
    void ring (Point centre, float radius, float thickness, Colour);

    /** Soft round spot, brightest in the middle, gone at `radius`. */
    void glow (Point centre, float radius, Colour);

    /** Convex or concave polygon (even-odd rule). */
    void fill (std::span<const Point>, Colour);

    /** Direct access, for the motifs computed pixel by pixel: 3 floats per pixel. */
    float* row (int y) noexcept { return light.data() + static_cast<std::size_t> (y) * static_cast<std::size_t> (w) * 3; }

    /** Halo (0 = none, 1 = strong), then compression of the highlights. To call once, when the drawing is complete. */
    void finish (float halo);

    // -- Reading the picture, after finish() ----------------------------------

    /** 8 bits per channel, blue first, opaque alpha: juce::Image::ARGB layout on little-endian machines. */
    void toBgra (std::uint8_t* out, std::size_t stride) const;

    /**
        NV12 (BT.709, 16-235), what H.264 encoders take: width * height bytes of
        luma, then half as many of interleaved chroma. Even sizes only.
    */
    void toNv12 (std::uint8_t* out) const;

private:
    void add (int x, int y, Colour c, float amount) noexcept
    {
        float* p = light.data() + (static_cast<std::size_t> (y) * static_cast<std::size_t> (w) + static_cast<std::size_t> (x)) * 3;
        p[0] += c.r * amount;
        p[1] += c.g * amount;
        p[2] += c.b * amount;
    }

    int w, h;
    std::vector<float> light;
    std::vector<float> small, scratch, coverage; // halo at quarter size; one row of fill()
};

} // namespace mbox::video
