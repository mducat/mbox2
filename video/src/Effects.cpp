#include "mbox/video/Effects.h"
#include "mbox/i18n/Translation.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <numbers>
#include <string_view>
#include <utility>

namespace mbox::video
{

namespace
{
    constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;

    /** Ranks in allEffects(). */
    enum Rank : std::size_t
    {
        kKaleidoscope, kLens, kWave, kPump, kShake, kGlitch, kFringes, kPixels, kRays, kEdges,
        kExposure, kContrast, kSaturation, kHue, kLevels, kInvert, kFlash,
        kVignette, kGrain, kScanlines,
        kNumEffects
    };

    float hash (std::uint32_t x, std::uint32_t y, std::uint32_t z)
    {
        std::uint32_t v = x * 0x9e3779b1u ^ y * 0x85ebca6bu ^ z * 0xc2b2ae35u;
        v = (v ^ (v >> 15)) * 0x2c1b3c6du;
        v = (v ^ (v >> 12)) * 0x297a2d39u;
        return static_cast<float> ((v ^ (v >> 15)) >> 8) / 16777216.0f;
    }

    /** A picture at rest, read between its pixels. Past its edges it goes on mirrored. */
    struct Picture
    {
        std::vector<float> light;
        int w = 0, h = 0;

        static float mirrored (float v, float size)
        {
            if (v >= 0.0f && v <= size)
                return v;
            v = std::fmod (std::abs (v), 2.0f * size);
            return v > size ? 2.0f * size - v : v;
        }

        /** Calls take (a, b, c, d, tx, ty) with the four pixels around a place given in pixels. */
        template <typename Take>
        void around (float x, float y, Take&& take) const
        {
            x = mirrored (x - 0.5f, static_cast<float> (w - 1));
            y = mirrored (y - 0.5f, static_cast<float> (h - 1));
            const int ix = std::clamp (static_cast<int> (x), 0, w - 1), iy = std::clamp (static_cast<int> (y), 0, h - 1);
            const std::size_t right = ix + 1 < w ? 3 : 0, below = iy + 1 < h ? static_cast<std::size_t> (w) * 3 : 0;
            const float* a = light.data() + (static_cast<std::size_t> (iy) * static_cast<std::size_t> (w) + static_cast<std::size_t> (ix)) * 3;
            take (a, a + right, a + below, a + below + right, x - static_cast<float> (ix), y - static_cast<float> (iy));
        }

        float channel (float x, float y, int c) const
        {
            float out = 0.0f;
            around (x, y, [&] (const float* a, const float* b, const float* d, const float* e, float tx, float ty)
            {
                const float top = a[c] + tx * (b[c] - a[c]), bottom = d[c] + tx * (e[c] - d[c]);
                out = top + ty * (bottom - top);
            });
            return out;
        }

        void read (float x, float y, float* out) const
        {
            around (x, y, [&] (const float* a, const float* b, const float* d, const float* e, float tx, float ty)
            {
                for (int c = 0; c < 3; ++c)
                {
                    const float top = a[c] + tx * (b[c] - a[c]), bottom = d[c] + tx * (e[c] - d[c]);
                    out[c] = top + ty * (bottom - top);
                }
            });
        }
    };

    Picture copyOf (Canvas& canvas)
    {
        Picture p;
        p.w = canvas.width();
        p.h = canvas.height();
        const float* from = canvas.row (0); // the rows follow each other
        p.light.assign (from, from + static_cast<std::size_t> (p.w) * static_cast<std::size_t> (p.h) * 3);
        return p;
    }

    struct Place
    {
        float x, y; // pixels
        float unit; // half of the smaller side

        explicit Place (const Canvas& c)
            : x (0.5f * static_cast<float> (c.width())), y (0.5f * static_cast<float> (c.height())), unit (0.5f * static_cast<float> (std::min (c.width(), c.height())))
        {
        }
    };

    // -- Lens: where each pixel looks at the picture ----------------------------------------
    void bend (Canvas& canvas, const Moment& now, double time, const Values& v)
    {
        const auto picture = copyOf (canvas);
        const Place centre (canvas);
        const auto turns = [time] (double perSecond) { return kTurn * static_cast<float> (std::fmod (time * perSecond, 1.0)); };

        const int mirrors = static_cast<int> (v[kKaleidoscope]);
        const float slice = mirrors > 1 ? kTurn / static_cast<float> (mirrors) : 0.0f, spin = turns (0.02);
        const float zoom = 1.0f / (1.0f + 0.35f * v[kPump] * now.bass);
        const float jolt = 0.06f * v[kShake] * now.onset;
        const float shakeX = jolt * std::sin (turns (11.0)), shakeY = jolt * std::sin (turns (13.0) + 1.0f);
        const float wave = 0.05f * v[kWave], waveX = turns (0.23), waveY = turns (0.17);
        // Neither way looks outside the picture: hollow, the centre stays and the edges come nearer; rounded, the corners stay.
        const float lens = (v[kLens] < 0.0f ? 0.32f : 0.45f) * v[kLens], still = lens > 0.0f ? 1.0f : 0.0f;
        const float corner = (centre.x * centre.x + centre.y * centre.y) / (centre.unit * centre.unit);
        const float cell = v[kPixels] > 0.0f ? std::max (1.0f, 0.09f * v[kPixels] * centre.unit) : 0.0f;
        const float fringes = 0.035f * v[kFringes] * (0.5f + 0.8f * now.onset);
        // The glitch cuts the picture in bands, moved aside for a fifteenth of a second: more of them on an attack.
        const float torn = v[kGlitch] * (0.12f + 0.75f * now.onset);
        const auto tick = static_cast<std::uint32_t> (static_cast<std::int64_t> (std::floor (time * 15.0)));

        for (int y = 0; y < canvas.height(); ++y)
        {
            float* out = canvas.row (y);
            float aside = 0.0f;
            if (torn > 0.0f)
            {
                const auto band = static_cast<std::uint32_t> (12.0f * (static_cast<float> (y) + 0.5f) / centre.unit);
                const auto thin = static_cast<std::uint32_t> (45.0f * (static_cast<float> (y) + 0.5f) / centre.unit);
                if (hash (band, 1, tick) < 0.6f * torn)
                    aside += 0.45f * (hash (band, 2, tick) - 0.5f);
                if (hash (thin, 3, tick) < 0.4f * torn)
                    aside += 0.20f * (hash (thin, 4, tick) - 0.5f);
            }
            for (int x = 0; x < canvas.width(); ++x, out += 3)
            {
                float px = static_cast<float> (x) + 0.5f - centre.x, py = static_cast<float> (y) + 0.5f - centre.y;
                if (cell > 0.0f)
                {
                    px = (std::floor (px / cell) + 0.5f) * cell;
                    py = (std::floor (py / cell) + 0.5f) * cell;
                }
                px = px / centre.unit * zoom + shakeX + aside;
                py = py / centre.unit * zoom + shakeY;
                if (lens != 0.0f)
                {
                    const float bent = 1.0f + lens * ((px * px + py * py) / corner - still);
                    px *= bent;
                    py *= bent;
                }
                if (wave > 0.0f)
                {
                    const float before = px;
                    px += wave * std::sin (4.0f * py + waveX);
                    py += wave * std::sin (3.2f * before + waveY);
                }
                if (mirrors > 1)
                {
                    const float r = std::sqrt (px * px + py * py);
                    float a = std::atan2 (px, -py) + spin;
                    a = std::abs (a - slice * std::round (a / slice)) - spin;
                    px = r * std::sin (a);
                    py = -r * std::cos (a);
                }
                const float toX = centre.x + px * centre.unit, toY = centre.y + py * centre.unit;
                if (fringes > 0.0f)
                {
                    // Red and blue pulled apart, more so away from the centre.
                    const float apart = fringes * centre.unit * std::sqrt (px * px + py * py + 0.02f);
                    const float r = std::sqrt (px * px + py * py) + 0.05f, dx = apart * px / r, dy = apart * py / r;
                    out[0] = picture.channel (toX + dx, toY + dy, 0);
                    out[1] = picture.channel (toX, toY, 1);
                    out[2] = picture.channel (toX - dx, toY - dy, 2);
                }
                else
                    picture.read (toX, toY, out);
            }
        }
    }

    // -- Edges: only the outlines are left ----------------------------------------------------
    void outline (Canvas& canvas, float amount)
    {
        const auto picture = copyOf (canvas);
        const int w = canvas.width(), h = canvas.height();
        const int reach = std::max (1, std::min (w, h) / 700); // as thick at any size
        const auto luma = [&] (int x, int y)
        {
            const float* p = picture.light.data() + (static_cast<std::size_t> (std::clamp (y, 0, h - 1)) * static_cast<std::size_t> (w) + static_cast<std::size_t> (std::clamp (x, 0, w - 1))) * 3;
            return 0.3f * p[0] + 0.6f * p[1] + 0.1f * p[2];
        };
        for (int y = 0; y < h; ++y)
        {
            float* out = canvas.row (y);
            for (int x = 0; x < w; ++x, out += 3)
            {
                const float dx = luma (x + reach, y) - luma (x - reach, y), dy = luma (x, y + reach) - luma (x, y - reach);
                const float edge = std::min (1.0f, 5.0f * std::sqrt (dx * dx + dy * dy));
                const float high = std::max ({ out[0], out[1], out[2], 0.04f });
                for (int c = 0; c < 3; ++c)
                    out[c] += amount * (edge * (0.25f + 0.75f * out[c] / high) - out[c]);
            }
        }
    }

    // -- Rays: the bright parts spill outwards from the centre -----------------------------------
    void addRays (Canvas& canvas, float amount)
    {
        // Soft by nature: worked out on a picture about 270 points high.
        const int scale = std::max (1, std::min (canvas.width(), canvas.height()) / 270);
        Picture small;
        small.w = std::max (1, canvas.width() / scale);
        small.h = std::max (1, canvas.height() / scale);
        small.light.assign (static_cast<std::size_t> (small.w) * static_cast<std::size_t> (small.h) * 3, 0.0f);
        const float share = 1.0f / static_cast<float> (scale * scale);
        for (int y = 0; y < small.h * scale; ++y)
        {
            const float* in = canvas.row (y);
            float* out = small.light.data() + static_cast<std::size_t> (y / scale) * static_cast<std::size_t> (small.w) * 3;
            for (int x = 0; x < small.w * scale; ++x)
                for (int c = 0; c < 3; ++c)
                    out[x / scale * 3 + c] += share * std::max (0.0f, in[x * 3 + c] - 0.12f);
        }

        Picture rays;
        rays.w = small.w;
        rays.h = small.h;
        rays.light.resize (small.light.size());
        const float cx = 0.5f * static_cast<float> (small.w), cy = 0.5f * static_cast<float> (small.h);
        constexpr int kSamples = 28;
        for (int y = 0; y < small.h; ++y)
            for (int x = 0; x < small.w; ++x)
            {
                float* out = rays.light.data() + (static_cast<std::size_t> (y) * static_cast<std::size_t> (small.w) + static_cast<std::size_t> (x)) * 3;
                const float dx = static_cast<float> (x) + 0.5f - cx, dy = static_cast<float> (y) + 0.5f - cy;
                float weight = 1.0f, sum = 0.0f;
                for (int i = 0; i < kSamples; ++i)
                {
                    const float k = 1.0f - 0.75f * static_cast<float> (i) / kSamples; // towards the centre
                    std::array<float, 3> light;
                    small.read (cx + k * dx, cy + k * dy, light.data());
                    for (int c = 0; c < 3; ++c)
                        out[c] += weight * light[static_cast<std::size_t> (c)];
                    sum += weight;
                    weight *= 0.93f;
                }
                for (int c = 0; c < 3; ++c)
                    out[c] /= sum;
            }

        for (int y = 0; y < canvas.height(); ++y)
        {
            float* out = canvas.row (y);
            for (int x = 0; x < canvas.width(); ++x, out += 3)
            {
                std::array<float, 3> light;
                rays.read ((static_cast<float> (x) + 0.5f) / static_cast<float> (scale), (static_cast<float> (y) + 0.5f) / static_cast<float> (scale), light.data());
                for (int c = 0; c < 3; ++c) // less where the picture is bright already: it keeps its colours
                    out[c] += 1.8f * amount * light[static_cast<std::size_t> (c)] * std::max (0.0f, 1.0f - out[c]);
            }
        }
    }

    // -- Colour and texture: each pixel on its own -------------------------------------------------
    void grade (Canvas& canvas, const Moment& now, double time, const Values& v)
    {
        const Place centre (canvas);
        const float exposure = std::exp2 (v[kExposure]) * (1.0f + 1.5f * v[kFlash] * now.onset);
        const float lift = 0.10f * v[kFlash] * now.onset;
        const float shoulder = std::max (0.0f, exposure - 1.0f);
        const auto exposed = [=] (float light) { return light * exposure / (1.0f + light * shoulder) + lift; }; // full light stays so: nothing burns out
        const float contrast = std::exp2 (1.2f * v[kContrast]);
        const float levels = v[kLevels] >= 2.0f ? v[kLevels] - 1.0f : 0.0f;
        const float grain = 0.22f * v[kGrain];
        const auto picture = static_cast<std::uint32_t> (static_cast<std::int64_t> (std::floor (time * 24.0))); // as film, 24 a second
        const float grainSize = std::max (1.0f, centre.unit / 540.0f);
        const float lineHeight = std::max (3.0f, centre.unit / 135.0f);

        // Turning the hue keeps the luminance: a rotation around grey, mixed with the saturation.
        const float angle = kTurn * v[kHue], c = std::cos (angle), s = std::sin (angle), k = v[kSaturation];
        constexpr float lr = 0.2126f, lg = 0.7152f, lb = 0.0722f;
        const std::array<float, 9> turned {
            lr + c * (1.0f - lr) - s * lr, lg - c * lg - s * lg, lb - c * lb + s * (1.0f - lb),
            lr - c * lr + s * 0.143f, lg + c * (1.0f - lg) + s * 0.140f, lb - c * lb - s * 0.283f,
            lr - c * lr - s * (1.0f - lr), lg - c * lg + s * lg, lb + c * (1.0f - lb) + s * lb };
        std::array<float, 9> matrix {};
        const std::array<float, 3> grey { lr, lg, lb };
        for (std::size_t i = 0; i < 9; ++i)
            matrix[i] = grey[i % 3] * (1.0f - k) + turned[i] * k;
        const bool recolour = v[kHue] != 0.0f || k != 1.0f;

        for (int y = 0; y < canvas.height(); ++y)
        {
            float* p = canvas.row (y);
            const float dy = (static_cast<float> (y) + 0.5f - centre.y) / centre.y;
            const float scan = 1.0f - v[kScanlines] * (0.35f + 0.35f * std::cos (kTurn * (static_cast<float> (y) + 0.5f) / lineHeight));
            const auto grainY = static_cast<std::uint32_t> (static_cast<float> (y) / grainSize);
            for (int x = 0; x < canvas.width(); ++x, p += 3)
            {
                float r = exposed (p[0]), g = exposed (p[1]), b = exposed (p[2]);
                if (recolour)
                {
                    const float r0 = r, g0 = g, b0 = b;
                    r = matrix[0] * r0 + matrix[1] * g0 + matrix[2] * b0;
                    g = matrix[3] * r0 + matrix[4] * g0 + matrix[5] * b0;
                    b = matrix[6] * r0 + matrix[7] * g0 + matrix[8] * b0;
                }
                const float dx = (static_cast<float> (x) + 0.5f - centre.x) / centre.x;
                const float corner = 0.5f * (dx * dx + dy * dy);
                const float shade = scan * (1.0f - v[kVignette] * std::min (1.0f, 1.25f * corner));
                const float noise = grain > 0.0f ? grain * (hash (static_cast<std::uint32_t> (static_cast<float> (x) / grainSize), grainY, picture) - 0.5f) : 0.0f;
                int i = 0;
                for (float value : { r, g, b })
                {
                    value = std::max (0.0f, value);
                    if (contrast != 1.0f)
                        value = 0.25f * std::pow (4.0f * value, contrast); // around the dark grey of these pictures
                    if (levels > 0.0f)
                        value = std::round (std::sqrt (std::min (1.0f, value)) * levels) / levels, value *= value;
                    if (v[kInvert] > 0.0f)
                        value += v[kInvert] * (1.0f - 2.0f * std::min (1.0f, value));
                    value = value * shade + noise * (0.35f + std::min (1.0f, value));
                    p[i++] = std::clamp (value, 0.0f, 1.0f);
                }
            }
        }
    }

    Values preset (std::initializer_list<std::pair<const char*, float>> changes)
    {
        const auto& parameters = effectParameters();
        auto values = completed (parameters, {});
        for (const auto& [id, value] : changes)
            for (std::size_t i = 0; i < parameters.size(); ++i)
                if (std::string_view (parameters[i].id) == id)
                    values[i] = value;
        return values;
    }
} // namespace

const char* effectGroupName (EffectGroup g) noexcept
{
    switch (g)
    {
        case EffectGroup::lens:    return tr ("Objectif");
        case EffectGroup::colour:  return tr ("Couleur");
        case EffectGroup::texture: return tr ("Texture");
        case EffectGroup::count:   break;
    }
    return "";
}

const std::vector<Effect>& allEffects()
{
    using enum EffectGroup;
    static const std::vector<Effect> list {
        { lens, { "kaleidoscope", "Kaléidoscope", "Nombre de miroirs autour du centre (0 : aucun)", 0.0f, 16.0f, 0.0f, true } },
        { lens, { "lens", "Lentille", "Image creusée (à gauche) ou bombée (à droite)", -1.0f, 1.0f, 0.0f } },
        { lens, { "wave", "Ondulation", "L'image ondule lentement, comme sous l'eau", 0.0f, 1.0f, 0.0f } },
        { lens, { "pump", "Zoom des graves", "L'image avance à chaque coup de basse", 0.0f, 1.0f, 0.0f } },
        { lens, { "shake", "Secousse", "La caméra tremble à chaque attaque", 0.0f, 1.0f, 0.0f } },
        { lens, { "glitch", "Glitch", "Des bandes de l'image se décalent, surtout sur les attaques", 0.0f, 1.0f, 0.0f } },
        { lens, { "fringes", "Aberration", "Le rouge et le bleu se séparent vers les bords, plus fort sur les attaques", 0.0f, 1.0f, 0.0f } },
        { lens, { "pixels", "Pixels", "Taille des gros pixels", 0.0f, 1.0f, 0.0f } },
        { lens, { "rays", "Rayons", "Les parties claires rayonnent depuis le centre", 0.0f, 1.0f, 0.0f } },
        { lens, { "edges", "Contours", "Ne garde que les contours lumineux", 0.0f, 1.0f, 0.0f } },
        { colour, { "exposure", "Exposition", "Image plus sombre ou plus claire", -2.0f, 2.0f, 0.0f } },
        { colour, { "contrast", "Contraste", "Écart entre les parties sombres et claires", -1.0f, 1.0f, 0.0f } },
        { colour, { "saturation", "Saturation", "Du noir et blanc (à gauche) aux couleurs vives", 0.0f, 2.0f, 1.0f } },
        { colour, { "hue", "Teinte", "Fait tourner toutes les couleurs", -0.5f, 0.5f, 0.0f } },
        { colour, { "levels", "Aplats", "Nombre de niveaux par couleur, comme une affiche (0 : tous)", 0.0f, 8.0f, 0.0f, true } },
        { colour, { "invert", "Négatif", "Inverse les couleurs", 0.0f, 1.0f, 0.0f } },
        { colour, { "flash", "Flash", "L'image s'éclaire à chaque attaque", 0.0f, 1.0f, 0.0f } },
        { texture, { "vignette", "Vignette", "Assombrit les coins", 0.0f, 1.0f, 0.0f } },
        { texture, { "grain", "Grain", "Grain de pellicule", 0.0f, 1.0f, 0.0f } },
        { texture, { "scanlines", "Lignes d'écran", "Lignes d'un vieil écran", 0.0f, 1.0f, 0.0f } },
    };
    return list;
}

const std::vector<Parameter>& effectParameters()
{
    static const std::vector<Parameter> list = []
    {
        std::vector<Parameter> parameters;
        for (const auto& e : allEffects())
            parameters.push_back (e.parameter);
        return parameters;
    }();
    return list;
}

const std::vector<EffectPreset>& effectPresets()
{
    static const std::vector<EffectPreset> list {
        { "Aucun effet", preset ({}) },
        { "Cinéma", preset ({ { "contrast", 0.25f }, { "saturation", 0.85f }, { "vignette", 0.6f }, { "grain", 0.35f }, { "fringes", 0.15f } }) },
        { "Vieil écran", preset ({ { "lens", 0.35f }, { "fringes", 0.45f }, { "scanlines", 0.6f }, { "vignette", 0.6f }, { "grain", 0.25f }, { "exposure", 0.5f } }) },
        { "Club", preset ({ { "pump", 0.5f }, { "shake", 0.35f }, { "flash", 0.45f }, { "rays", 0.6f }, { "saturation", 1.3f } }) },
        { "Kaléidoscope", preset ({ { "kaleidoscope", 8.0f }, { "pump", 0.3f }, { "saturation", 1.2f }, { "vignette", 0.4f } }) },
        { "Glitch", preset ({ { "glitch", 0.7f }, { "fringes", 0.8f }, { "scanlines", 0.3f }, { "contrast", 0.2f } }) },
        { "Sous l'eau", preset ({ { "wave", 0.6f }, { "rays", 0.5f }, { "saturation", 0.8f }, { "vignette", 0.5f } }) },
        { "Rétro 8 bits", preset ({ { "pixels", 0.22f }, { "levels", 5.0f }, { "saturation", 1.3f }, { "exposure", 0.4f } }) },
        { "Encre", preset ({ { "edges", 1.0f }, { "saturation", 0.0f }, { "invert", 1.0f }, { "grain", 0.2f } }) },
    };
    return list;
}

void applyEffects (Canvas& canvas, const FeatureTrack& track, double time, const Values& given)
{
    static_assert (kNumEffects == 20);
    const auto& parameters = effectParameters();
    const auto v = completed (parameters, given);
    const auto changed = [&] (std::size_t from, std::size_t to)
    {
        for (std::size_t i = from; i < to; ++i)
            if (v[i] != parameters[i].usual)
                return true;
        return false;
    };
    const auto now = track.at (time);
    if (changed (kKaleidoscope, kRays))
        bend (canvas, now, time, v);
    if (v[kEdges] > 0.0f)
        outline (canvas, v[kEdges]);
    if (v[kRays] > 0.0f)
        addRays (canvas, v[kRays]);
    if (changed (kExposure, kNumEffects) || v[kRays] > 0.0f) // the rays may go past the displayable range
        grade (canvas, now, time, v);
}

} // namespace mbox::video
