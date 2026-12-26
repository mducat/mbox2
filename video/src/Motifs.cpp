#include "mbox/video/Motifs.h"
#include "mbox/i18n/Translation.h"

#include "Lettering.h"
#include "SpectrumMotifs.h"

#include <mbox/theory/Chord.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <numbers>
#include <numeric>
#include <string>

namespace mbox::video
{

namespace
{
    constexpr float kTurn = 2.0f * std::numbers::pi_v<float>;
    using Bands = std::array<float, FeatureTrack::kBands>;

    /** Centre and scale of the picture: 1 unit = half of its smaller side. */
    struct Frame
    {
        explicit Frame (const Canvas& c)
            : centre { 0.5f * static_cast<float> (c.width()), 0.5f * static_cast<float> (c.height()) },
              unit (0.5f * static_cast<float> (std::min (c.width(), c.height())))
        {
        }

        Point polar (float turns, float radius) const // 0 = top, clockwise
        {
            return { centre.x + std::sin (turns * kTurn) * radius * unit, centre.y - std::cos (turns * kTurn) * radius * unit };
        }

        Point centre;
        float unit;
        float px (float size) const { return size * unit; } // size in units -> pixels
    };

    int whole (float v) { return static_cast<int> (std::lround (v)); }
    float fraction (float v) { return v - std::floor (v); }
    float turnsAt (double time, double turnsPerSecond) { return static_cast<float> (std::fmod (time * turnsPerSecond, 1.0)); }

    /** 1 for the default setting, 0.25 .. 2.5 at the ends. */
    float gainOf (float setting) { return setting < 0.5f ? 0.25f + 1.5f * setting : 1.0f + 3.0f * (setting - 0.5f); }

    /** Average of the bands from..to (positions 0..1 of the spectrum). */
    float average (const Bands& b, float from, float to)
    {
        const int i0 = std::clamp (static_cast<int> (from * FeatureTrack::kBands), 0, FeatureTrack::kBands - 1);
        const int i1 = std::clamp (static_cast<int> (to * FeatureTrack::kBands), i0 + 1, FeatureTrack::kBands);
        return std::accumulate (b.begin() + i0, b.begin() + i1, 0.0f) / static_cast<float> (i1 - i0);
    }

    float bandAt (const Bands& b, float position)
    {
        const float p = std::clamp (position, 0.0f, 1.0f) * (FeatureTrack::kBands - 1);
        const auto i = static_cast<std::size_t> (p);
        const auto j = std::min (i + 1, b.size() - 1);
        return b[i] + (p - static_cast<float> (i)) * (b[j] - b[i]);
    }

    /** Step reached by going up `fifths` fifths; every step once when the fifth generates the tuning, else chromatic. */
    std::vector<int> circleOrder (const theory::Tuning& tuning)
    {
        const int n = tuning.divisions();
        const int fifth = tuning.stepsFromRatio (1.5);
        std::vector<int> order (static_cast<std::size_t> (n));
        const bool generates = std::gcd (fifth, n) == 1;
        for (int i = 0; i < n; ++i)
            order[static_cast<std::size_t> (i)] = generates ? (i * fifth) % n : i;
        return order;
    }

    /** Mixed hues turn grey: brings their colour back, as bright as a pure one. */
    Colour vivid (Colour c)
    {
        const float low = 0.75f * std::min ({ c.r, c.g, c.b });
        const float high = std::max ({ c.r, c.g, c.b }) - low;
        return high > 1.0e-4f ? Colour { (c.r - low) / high, (c.g - low) / high, (c.b - low) / high } : Colour {};
    }

    float positionOf (const theory::Tuning& tuning, int step)
    {
        return static_cast<float> (tuning.stepCents (step) / tuning.periodCents());
    }

    // -- Halo: the spectrum around a circle, its past flying outwards ----------------
    void drawHalo (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [size, echoes, rays, symmetry] = parameters<4> (style);
        const Frame f (canvas);
        const auto now = track.at (time);
        const float gain = gainOf (style.reaction);
        const float turn = turnsAt (time, 0.04 * style.speed);
        const float base = size + 0.05f * gain * now.bass;

        constexpr int kPoints = 240;
        std::array<Point, kPoints> shape;
        Bands bands;
        const int trails = whole (echoes);
        for (int k = trails; k >= 0; --k)
        {
            const float age = static_cast<float> (k) / static_cast<float> (std::max (1, trails));
            track.bands (time - 0.07 * k, bands);
            const float level = track.at (time - 0.07 * k).level;
            if (k > 0 && level <= 0.01f)
                continue;
            for (int i = 0; i < kPoints; ++i)
            {
                // Mirrored: the bass at the bottom, the treble meets at the top.
                const float a = static_cast<float> (i) / kPoints;
                const float across = 1.0f - std::abs (2.0f * fraction (a * symmetry) - 1.0f);
                const float v = bandAt (bands, 0.06f + 0.8f * (1.0f - across));
                const float bump = v * v * 0.40f * gain;
                shape[static_cast<std::size_t> (i)] = f.polar (a + 0.5f + turn * (1.0f - age), base + bump * (1.0f - 0.35f * age) + 0.5f * age * age);
            }
            const float light = k == 0 ? 0.95f : 0.55f * (1.0f - age) * (1.0f - age);
            canvas.polyline (shape, f.px (k == 0 ? 0.008f : 0.004f), paletteColour (style.palette, 0.75f * age + turn) * light, true);
        }

        // Rays from the circle, one per third of the spectrum's octave.
        track.bands (time, bands);
        constexpr int kRays = 128;
        for (int i = 0; i < kRays; ++i)
        {
            const float a = (static_cast<float> (i) + 0.5f) / kRays;
            const float across = 1.0f - std::abs (2.0f * fraction (a * symmetry) - 1.0f);
            const float v = bandAt (bands, 0.06f + 0.8f * (1.0f - across));
            const float length = v * v * rays * gain;
            canvas.line (f.polar (a + 0.5f + turn, base - 0.015f), f.polar (a + 0.5f + turn, base - 0.015f - length),
                         f.px (0.006f), paletteColour (style.palette, across * 0.8f) * (0.25f + 0.75f * v));
        }
        canvas.glow (f.centre, f.px (base * (0.7f + 0.6f * now.onset)), paletteColour (style.palette, turn) * (0.10f + 0.35f * now.onset));
    }

    // -- Spiral: one turn per octave, so that octaves line up --------------------------
    void drawSpiral (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [width, trails, spokes] = parameters<3> (style);
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const auto now = track.at (time);
        const auto& tuning = track.getTuning();
        const int n = tuning.divisions();
        const float turn = turnsAt (time, 0.02 * style.speed);
        constexpr float kFirst = 0.12f, kPitch = 0.098f; // radius of C1, and what an octave adds
        const float breathe = 1.0f + 0.02f * gain * now.bass;

        // Spokes: the notes of the tuning.
        std::vector<float> chroma (static_cast<std::size_t> (n));
        track.chroma (time, chroma);
        for (int s = 0; s < n; ++s)
        {
            const float at = positionOf (tuning, s);
            const float v = chroma[static_cast<std::size_t> (s)];
            canvas.line (f.polar (at + turn, 0.1f), f.polar (at + turn, 0.95f), f.px (0.002f + 0.004f * v),
                         paletteColour (style.palette, at) * (spokes * (0.05f + 0.35f * v * v)));
        }

        Bands bands;
        constexpr int kSteps = FeatureTrack::kBands * 4;
        const int echoes = whole (trails);
        for (int e = echoes; e >= 0; --e)
        {
            track.bands (time - 0.09 * e, bands);
            const float fade = e == 0 ? 1.0f : 0.22f * (1.0f - static_cast<float> (e) / static_cast<float> (echoes + 1));
            const float spread = 1.0f + 0.025f * static_cast<float> (e);
            Point previousIn {}, previousOut {};
            for (int i = 0; i <= kSteps - 4; ++i)
            {
                const float octave = static_cast<float> (i) / (4.0f * FeatureTrack::kBandsPerOctave);
                const float v = bandAt (bands, static_cast<float> (i) / (4.0f * (FeatureTrack::kBands - 1)));
                const float peak = v * v * v;
                const float radius = (kFirst + kPitch * octave) * breathe * spread + (e == 0 ? 0.0f : 0.02f * peak);
                // A ribbon as wide as the level: its pieces share their edges, so no seam shows.
                const float half = 0.5f * (e == 0 ? 0.003f + width * gain * peak : 0.55f * width * gain * peak);
                const Point in = f.polar (octave + turn, radius - half), out = f.polar (octave + turn, radius + half);
                if (i > 0 && (e == 0 || peak > 0.05f))
                {
                    const std::array<Point, 4> piece { previousIn, previousOut, out, in };
                    canvas.fill (piece, paletteColour (style.palette, fraction (octave)) * (e == 0 ? 0.12f + 0.8f * v * v : fade * v));
                }
                previousIn = in;
                previousOut = out;
            }
        }
        canvas.glow (f.centre, f.px (0.16f + 0.1f * now.onset), paletteColour (style.palette, 0.0f) * (0.1f + 0.4f * now.bass));
    }

    // -- Chords -------------------------------------------------------------------------
    // The next two motifs draw one figure per chord and hold it until the harmony
    // changes: what moves is the music, not the drawing.

    /** Name of a step: the closest of the twelve notes, with what separates it from that note in cents. */
    std::string stepName (const theory::Tuning& tuning, int step, bool flats)
    {
        if (tuning.periodCents() != 1200.0)
            return std::to_string (step); // letters mean nothing without octaves
        const double cents = tuning.stepCents (step);
        const int nearest = static_cast<int> (std::ceil (cents / 100.0 - 0.5));
        const auto offset = std::lround (cents - 100.0 * nearest);
        return theory::PitchClass (nearest).name (flats) + (offset > 0 ? "+" : "") + (offset != 0 ? std::to_string (offset) : std::string());
    }

    /** Chords usually written with flats: F, Bb, Eb, Ab, and the minor ones on C, D, G. */
    bool prefersFlats (const theory::Tuning& tuning, const HeldChord& chord)
    {
        const auto semitones = [&] (int step) { return static_cast<int> (std::lround (tuning.stepCents (step) / 100.0)) % 12; };
        const int root = semitones (chord.root);
        const bool minor = std::any_of (chord.steps.begin(), chord.steps.end(), [&] (int s) { return (semitones (s) - root + 12) % 12 == 3; });
        return root == 5 || root == 10 || root == 3 || root == 8 || (minor && (root == 0 || root == 2 || root == 7));
    }

    /** "Am7"; empty when the chord has no usual name. */
    std::string chordName (const theory::Tuning& tuning, const HeldChord& chord)
    {
        if (! tuning.isEqual() || tuning.periodCents() != 1200.0 || chord.steps.size() < 3)
            return {};
        auto set = theory::PitchClassSet::withDivisions (tuning.divisions());
        for (const int s : chord.steps)
            set.insert (theory::PitchClass (s, tuning.divisions()));
        const auto found = theory::identifyChords (set, theory::PitchClass (chord.root, tuning.divisions()));
        if (! found.empty())
            return found.front().symbol (prefersFlats (tuning, chord));
        // "F(add9)", but not the longer descriptions.
        const auto described = tuning.isTwelveTet() ? theory::describeChord (set, theory::PitchClass (chord.root), prefersFlats (tuning, chord)) : std::string();
        return described.size() <= 10 ? described : std::string();
    }

    /** Index of the last chord begun at that time, -1 before the first. */
    int chordAt (const FeatureTrack& track, double time)
    {
        const auto& chords = track.chords();
        const auto next = std::upper_bound (chords.begin(), chords.end(), time, [] (double t, const HeldChord& c) { return t < c.start; });
        return static_cast<int> (next - chords.begin()) - 1;
    }

    /** Seconds from one chord to the next: 0.5 for the default setting. */
    double changeTime (const Style& style) { return 1.25 * std::pow (0.16, static_cast<double> (style.speed)); }

    float eased (double t)
    {
        const auto x = static_cast<float> (std::clamp (t, 0.0, 1.0));
        return x * x * (3.0f - 2.0f * x);
    }

    /** Mean colour of the notes of a chord. */
    Colour chordColour (const theory::Tuning& tuning, const HeldChord& chord, Palette palette)
    {
        Colour sum {};
        for (const int s : chord.steps)
            sum = sum + paletteColour (palette, positionOf (tuning, s));
        return vivid (sum);
    }

    /** Name of the chord, in the corner that the circle leaves free. */
    void writeChordName (Canvas& canvas, const Frame& f, const theory::Tuning& tuning, const HeldChord& chord, Colour colour)
    {
        const auto name = chordName (tuning, chord);
        const float size = f.px (0.10f);
        write (canvas, name, { f.px (0.06f) + 0.5f * widthOf (name, size), static_cast<float> (canvas.height()) - f.px (0.12f) }, size, colour);
    }

    // -- Chord polygons: each chord on the circle of fifths, the previous ones sinking behind it --------
    void drawChordPolygons (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [circle, echoes, filling, thickness] = parameters<4> (style);
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        auto order = circleOrder (tuning);
        if (whole (circle) == 1)
            std::iota (order.begin(), order.end(), 0);
        const std::size_t n = order.size();
        std::vector<float> place (n), chroma (n); // place: on the circle, by step
        for (std::size_t i = 0; i < n; ++i)
            place[static_cast<std::size_t> (order[i])] = static_cast<float> (i) / static_cast<float> (n);
        track.chroma (time, chroma);

        constexpr float kRadius = 0.76f;
        const int past = whole (echoes);
        const auto& chords = track.chords();
        const int current = chordAt (track, time);
        const HeldChord* held = current >= 0 ? &chords[static_cast<std::size_t> (current)] : nullptr;
        const bool flats = held != nullptr && prefersFlats (tuning, *held);
        const float arrived = held != nullptr ? eased ((time - held->start) / changeTime (style)) : 0.0f;
        const float sounding = std::min (1.0f, 4.0f * track.at (time).level);

        canvas.ring (f.centre, f.px (kRadius), f.px (0.003f), paletteColour (style.palette, 0.6f) * 0.2f);
        std::vector<Point> corners;
        for (int k = std::min (past, current); k >= 0; --k)
        {
            const auto& chord = chords[static_cast<std::size_t> (current - k)];
            // Each change of chord pushes the previous ones one step deeper.
            const float depth = k == 0 ? 0.0f : static_cast<float> (k - 1) + arrived;
            const float radius = kRadius * std::pow (0.62f, depth);
            const float light = k == 0 ? arrived * (0.45f + 0.55f * sounding) : std::pow (0.42f, depth) * (k == past ? 1.0f - arrived : 1.0f);

            auto steps = chord.steps;
            std::sort (steps.begin(), steps.end(), [&] (int a, int b) { return place[static_cast<std::size_t> (a)] < place[static_cast<std::size_t> (b)]; });
            corners.clear();
            for (const int s : steps)
                corners.push_back (f.polar (place[static_cast<std::size_t> (s)], radius));

            canvas.fill (corners, chordColour (tuning, chord, style.palette) * (filling * light));
            const std::size_t sides = corners.size() > 2 ? corners.size() : corners.size() - 1;
            for (std::size_t i = 0; i < sides; ++i)
            {
                const std::size_t j = (i + 1) % corners.size();
                const Point a = corners[i], b = corners[j];
                const float drawn = k == 0 ? arrived : 1.0f; // a new side runs from one note to the next
                const auto colour = vivid (paletteColour (style.palette, positionOf (tuning, steps[i])) + paletteColour (style.palette, positionOf (tuning, steps[j])));
                canvas.line (a, { a.x + drawn * (b.x - a.x), a.y + drawn * (b.y - a.y) }, f.px (thickness / (1.0f + depth)), colour * (0.9f * light));
            }
        }

        for (std::size_t s = 0; s < n; ++s)
        {
            const int step = static_cast<int> (s);
            const auto colour = paletteColour (style.palette, positionOf (tuning, step));
            const bool inChord = held != nullptr && std::binary_search (held->steps.begin(), held->steps.end(), step);
            const float on = inChord ? arrived * std::max (0.35f, sounding) : 0.0f;
            const float size = std::min (0.045f, 0.6f / static_cast<float> (n));
            const Point p = f.polar (place[s], kRadius);
            // Lit by the note itself: this follows every attack.
            canvas.disc (p, f.px (size * (0.25f + 0.35f * on + 0.45f * chroma[s] * std::sqrt (gain))), colour * (0.25f + 0.75f * std::max (on, chroma[s])));
            canvas.glow (p, f.px (size * (1.0f + 4.0f * chroma[s])), colour * (0.35f * chroma[s]));
            if (style.names && (on > 0.0f || n <= 12))
                write (canvas, stepName (tuning, step, flats), f.polar (place[s], 0.89f), f.px (n <= 12 ? 0.062f : 0.05f), colour * (n <= 12 ? 0.22f + 0.7f * on : 0.9f * on));
        }
        if (style.names && held != nullptr)
            writeChordName (canvas, f, tuning, *held, Colour { 0.8f, 0.8f, 0.85f } * arrived);
    }

    // -- Rosette: the chord drawn by turning circles, one per note --------------------------
    void drawRosette (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [size, turns, trails, thickness] = parameters<4> (style);
        const Frame f (canvas);
        const auto now = track.at (time);
        const auto& tuning = track.getTuning();
        const auto n = static_cast<std::size_t> (tuning.divisions());
        const float gain = gainOf (style.reaction);

        std::vector<float> chroma (n), bass (n);
        const int layers = whole (trails);
        for (int layer = layers - 1; layer >= 0; --layer)
        {
            const double past = time - 0.13 * layer;
            track.chroma (past, chroma);
            track.bassChroma (past, bass);

            struct Wheel { float speed, size, phase; };
            std::vector<Wheel> wheels;
            float total = 0.0f;
            Colour tint {};
            for (std::size_t s = 0; s < n; ++s)
            {
                const float at = positionOf (tuning, static_cast<int> (s));
                const float ratio = std::exp2 (at);
                // Bass wheels turn one way, the others the opposite way an octave
                // above: two notes p:q draw a figure with p + 2q lobes.
                const auto phase = static_cast<float> (std::fmod (past * 0.05 * style.speed * ratio, 1.0));
                if (bass[s] > 0.02f)
                    wheels.push_back ({ ratio, bass[s] * bass[s], phase });
                if (chroma[s] > 0.02f)
                    wheels.push_back ({ -2.0f * ratio, chroma[s] * chroma[s], -phase });
                total += bass[s] * bass[s] + chroma[s] * chroma[s];
                tint = tint + paletteColour (style.palette, at) * (chroma[s] * chroma[s]);
            }
            if (total < 1.0e-3f)
                continue;
            const float presence = std::min (1.0f, 2.0f * total);
            const float reach = (size + 0.20f * gain * track.at (past).level) * presence / std::pow (std::max (total, 0.5f), 0.85f);

            // Enough turns to show whether the figure closes: a consonance does, a dissonance fills the disc.
            constexpr int kPerTurn = 220;
            std::array<Point, 45> piece;
            const int count = whole (turns) * kPerTurn;
            const float wide = thickness * f.px (layer == 0 ? 0.0045f : 0.003f);
            const float light = presence * (layer == 0 ? 0.38f : 0.10f);
            for (int start = 0; start < count; start += static_cast<int> (piece.size()) - 1)
            {
                for (std::size_t i = 0; i < piece.size(); ++i)
                {
                    const float t = static_cast<float> (start + static_cast<int> (i)) / kPerTurn;
                    float x = 0.0f, y = 0.0f;
                    for (const auto& wheel : wheels)
                    {
                        const float angle = kTurn * fraction (wheel.speed * t + wheel.phase);
                        x += wheel.size * std::cos (angle);
                        y += wheel.size * std::sin (angle);
                    }
                    piece[i] = { f.centre.x + f.px (reach) * x, f.centre.y + f.px (reach) * y };
                }
                const float along = static_cast<float> (start) / static_cast<float> (count);
                const auto own = style.palette == Palette::notes ? vivid (tint) : paletteColour (style.palette, along);
                const float ends = std::min (1.0f, 8.0f * std::min (along, 1.0f - along) + 0.1f);
                canvas.polyline (piece, wide, mix (own, vivid (mix (own, paletteColour (style.palette, along), 0.5f)), 0.6f) * (light * ends));
            }
        }
        canvas.glow (f.centre, f.px (0.9f), paletteColour (style.palette, 0.55f) * (0.03f + 0.12f * now.onset));
    }

    // -- Chladni: sand gathering on the still lines of a vibrating plate --------------------
    void drawChladni (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [size, thickness, areas] = parameters<3> (style);
        // Symmetric modes (n, m) of a square plate held at its centre, in order of
        // frequency (n2 + m2): each listens to its part of the spectrum. Beyond
        // the plate the pattern repeats, which fills any picture.
        static constexpr std::array<std::array<int, 2>, 14> modes { {
            { 0, 1 }, { 1, 1 }, { 0, 2 }, { 1, 2 }, { 0, 3 }, { 1, 3 }, { 2, 3 }, { 1, 4 }, { 2, 4 }, { 3, 4 }, { 1, 5 }, { 3, 5 }, { 2, 6 }, { 4, 6 } } };
        constexpr int kHighest = 6;

        const Frame f (canvas);
        const auto now = track.at (time);
        const float gain = gainOf (style.reaction);
        Bands bands;
        track.bands (time, bands);

        std::array<float, modes.size()> weights {};
        float total = 0.0f;
        for (std::size_t i = 0; i < modes.size(); ++i)
        {
            const float from = 0.12f + 0.62f * static_cast<float> (i) / modes.size();
            const float v = average (bands, from, from + 0.62f / modes.size());
            weights[i] = std::pow (v, 2.0f + 3.0f * gain) + 1.0e-5f;
            total += weights[i];
        }
        for (std::size_t i = 0; i < weights.size(); ++i)
            // Slow swell of each mode, so that a held chord keeps moving.
            weights[i] *= (0.75f + 0.5f * std::sin (kTurn * turnsAt (time, 0.11 * style.speed * (1.0 + 0.37 * static_cast<double> (i))))) / total;

        const float side = size * f.unit;
        const int w = canvas.width();
        std::array<std::vector<float>, kHighest + 1> cosX;
        for (int k = 0; k <= kHighest; ++k)
        {
            auto& c = cosX[static_cast<std::size_t> (k)];
            c.resize (static_cast<std::size_t> (w));
            for (int x = 0; x < w; ++x)
                c[static_cast<std::size_t> (x)] = std::cos (std::numbers::pi_v<float> * static_cast<float> (k)
                                                             * (static_cast<float> (x) + 0.5f - f.centre.x) / side);
        }

        const Colour lineColour = paletteColour (style.palette, 0.08f + turnsAt (time, 0.02 * style.speed));
        const Colour areaColour = paletteColour (style.palette, 0.55f + turnsAt (time, 0.02 * style.speed));
        const float brightness = 0.25f + 0.75f * std::min (1.0f, 1.5f * now.level);
        const float sharpness = 1.0f / (thickness + 0.03f * now.onset);
        std::vector<float> field (static_cast<std::size_t> (w));
        const float corner = std::hypot (f.centre.x, f.centre.y);
        for (int y = 0; y < canvas.height(); ++y)
        {
            const float v = (static_cast<float> (y) + 0.5f - f.centre.y) / side;
            std::array<float, kHighest + 1> cosY {};
            for (int k = 0; k <= kHighest; ++k)
                cosY[static_cast<std::size_t> (k)] = std::cos (std::numbers::pi_v<float> * static_cast<float> (k) * v);
            std::fill (field.begin(), field.end(), 0.0f);
            for (std::size_t i = 0; i < modes.size(); ++i)
            {
                const auto a = static_cast<std::size_t> (modes[i][0]), b = static_cast<std::size_t> (modes[i][1]);
                const float ka = weights[i] * cosY[b], kb = weights[i] * cosY[a];
                const float *ca = cosX[a].data(), *cb = cosX[b].data();
                for (int x = 0; x < w; ++x)
                    field[static_cast<std::size_t> (x)] += ka * ca[x] + kb * cb[x];
            }
            float* out = canvas.row (y);
            for (int x = 0; x < w; ++x)
            {
                const float z = std::abs (field[static_cast<std::size_t> (x)]);
                const float s = z * sharpness;
                const float edge = std::hypot (static_cast<float> (x) - f.centre.x, static_cast<float> (y) - f.centre.y) / corner;
                const float vignette = 1.0f - 0.75f * edge * edge;
                const float line = vignette * brightness / (1.0f + s * s * s * s);
                const float area = areas * vignette * brightness * std::min (1.0f, z);
                out[x * 3] += lineColour.r * line + areaColour.r * area;
                out[x * 3 + 1] += lineColour.g * line + areaColour.g * area;
                out[x * 3 + 2] += lineColour.b * line + areaColour.b * area;
            }
        }
    }

    // -- Relief: the last seconds of the spectrum as a mountain range ----------------------------
    void drawRelief (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [lines, height, perspective] = parameters<3> (style);
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const int w = canvas.width(), h = canvas.height();
        const int count = whole (lines);
        const double spacing = 0.05 + 0.10 * (1.0 - style.speed); // seconds between two lines
        const float across = std::min (0.46f * static_cast<float> (w), 1.25f * f.unit);
        const float bottom = f.centre.y + 0.80f * f.unit, top = f.centre.y - 0.55f * f.unit;

        // The lines are tied to the sound (one every `spacing`) and glide back.
        const double newest = std::floor (time / spacing);
        const auto glide = static_cast<float> (time / spacing - newest);

        // Drawn front to back, keeping the highest point of each column: what is behind stays hidden.
        std::vector<float> horizon (static_cast<std::size_t> (w), static_cast<float> (h));
        std::vector<float> heights (static_cast<std::size_t> (w));
        Bands bands;
        for (int k = 0; k < count; ++k)
        {
            const float depth = (static_cast<float> (k) + glide) / static_cast<float> (count); // 0 = front
            track.bands ((newest - k) * spacing, bands);
            const float scale = 1.0f - perspective * depth;
            const float base = bottom + (top - bottom) * (1.0f - (1.0f - depth) * (1.0f - depth));
            const float half = across * scale;
            const auto colour = paletteColour (style.palette, 0.8f * depth);
            const float light = std::min (1.0f, 8.0f * depth + 0.3f) * (1.0f - 0.8f * depth);
            const float thickness = std::max (1.0f, f.px (0.005f) * scale);

            for (int x = 0; x < w; ++x)
            {
                const float u = (static_cast<float> (x) + 0.5f - f.centre.x) / half; // -1..1
                float y = std::abs (u) <= 1.0f ? base : -1.0f;
                if (y >= 0.0f)
                {
                    const float v = bandAt (bands, 0.05f + 0.85f * (0.5f * u + 0.5f));
                    const float window = 1.0f - u * u * u * u;
                    y -= v * v * v * window * height * gain * f.unit * scale;
                }
                heights[static_cast<std::size_t> (x)] = y;
            }
            for (int x = 0; x < w; ++x)
            {
                const auto i = static_cast<std::size_t> (x);
                const float y = heights[i];
                if (y < 0.0f)
                    continue;
                // Vertical extent of the line in this column, steep slopes included.
                const float left = x > 0 && heights[i - 1] >= 0.0f ? 0.5f * (heights[i - 1] + y) : y;
                const float right = x + 1 < w && heights[i + 1] >= 0.0f ? 0.5f * (heights[i + 1] + y) : y;
                const float from = std::min ({ y, left, right }) - 0.5f * thickness;
                const float to = std::min (std::max ({ y, left, right }) + 0.5f * thickness, horizon[i]);
                const int y0 = std::max (0, static_cast<int> (std::floor (from))), y1 = std::min (h - 1, static_cast<int> (std::floor (to)));
                const float lift = std::clamp ((base - y) / (0.3f * f.unit), 0.0f, 1.0f);
                for (int py = y0; py <= y1; ++py)
                {
                    const float cover = std::min (to, static_cast<float> (py + 1)) - std::max (from, static_cast<float> (py));
                    if (cover <= 0.0f)
                        continue;
                    const auto c = colour * (light * cover * (0.45f + 0.75f * lift));
                    float* p = canvas.row (py) + x * 3;
                    p[0] += c.r;
                    p[1] += c.g;
                    p[2] += c.b;
                }
                horizon[i] = std::min (horizon[i], from);
            }
        }
    }

    // -- Tunnel: the spectrum on the walls, the past far away ------------------------------------------
    void drawTunnel (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [sectors, rings, twist, opening] = parameters<4> (style);
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const auto now = track.at (time);
        const float turn = turnsAt (time, 0.03 * style.speed);
        const double pace = 0.10 + 0.25 * (1.0 - style.speed);

        // Spectra by age, once: the pixels then only look up a table.
        constexpr int kAges = 320;
        constexpr float kFarthest = 14.0f;
        std::vector<Bands> table (kAges + 1);
        std::vector<Colour> colours (kAges + 1);
        for (int i = 0; i <= kAges; ++i)
        {
            const float depth = kFarthest * static_cast<float> (i) / kAges;
            track.bands (time - pace * depth, table[static_cast<std::size_t> (i)]);
            for (auto& v : table[static_cast<std::size_t> (i)])
                v = std::pow (v, 2.2f / std::sqrt (gain));
            // Rings along the wall, darker with the distance.
            const float rib = 0.65f + 0.35f * std::cos (kTurn * (depth * rings + static_cast<float> (std::fmod (time / pace * static_cast<double> (rings), 1.0))));
            colours[static_cast<std::size_t> (i)] = paletteColour (style.palette, depth * 0.09f + turn) * (rib * std::exp (-0.24f * depth) * 1.25f);
        }

        const float mouth = opening + 0.03f * gain * now.bass;
        for (int y = 0; y < canvas.height(); ++y)
        {
            float* out = canvas.row (y);
            const float dy = (static_cast<float> (y) + 0.5f - f.centre.y) / f.unit;
            for (int x = 0; x < canvas.width(); ++x, out += 3)
            {
                const float dx = (static_cast<float> (x) + 0.5f - f.centre.x) / f.unit;
                const float r = std::sqrt (dx * dx + dy * dy);
                if (r < mouth)
                    continue;
                const float depth = std::max (0.0f, 1.25f / r - 0.65f); // 0 near the edges
                if (depth >= kFarthest)
                    continue;
                const float angle = std::atan2 (dx, -dy) / kTurn + turn + twist * depth * style.speed;
                const float sector = fraction (angle * sectors); // the spectrum, mirrored, this many times around
                const float position = 0.06f + 0.72f * std::abs (2.0f * sector - 1.0f);

                const float p = depth / kFarthest * kAges;
                const auto i = static_cast<std::size_t> (p);
                const float t = p - static_cast<float> (i);
                const float v = bandAt (table[i], position) * (1.0f - t) + bandAt (table[std::min<std::size_t> (i + 1, kAges)], position) * t;

                const auto c = mix (colours[i], colours[std::min<std::size_t> (i + 1, kAges)], t) * (v * std::min (1.0f, (r - mouth) * 12.0f));
                out[0] += c.r;
                out[1] += c.g;
                out[2] += c.b;
            }
        }
        canvas.glow (f.centre, f.px (0.28f + 0.2f * now.onset), paletteColour (style.palette, turn + 0.9f) * (0.05f + 0.3f * now.onset));
    }

    // -- Tonnetz: a net of fifths and thirds, chords are the lit triangles ---------------------------------
    void drawTonnetz (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [cell, nodes, triangles] = parameters<3> (style);
        const Frame f (canvas);
        const auto now = track.at (time);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const int n = tuning.divisions();
        const int fifth = tuning.stepsFromRatio (1.5), third = tuning.stepsFromRatio (1.25);
        std::vector<float> chroma (static_cast<std::size_t> (n));
        track.chroma (time, chroma);

        const float drift = static_cast<float> (0.03 * style.speed * 2.0);
        const float angle = 0.12f * std::sin (kTurn * turnsAt (time, 0.02 * style.speed));
        const float shiftX = drift * std::sin (kTurn * turnsAt (time, 0.05)), shiftY = drift * std::cos (kTurn * turnsAt (time, 0.037));
        const float zoom = 1.0f + 0.03f * gain * now.bass;
        auto place = [&] (int i, int j) // i fifths to the right, j major thirds up
        {
            const float x = cell * (static_cast<float> (i) + 0.5f * static_cast<float> (j)) + shiftX;
            const float y = -cell * 0.8660254f * static_cast<float> (j) + shiftY;
            const float c = std::cos (angle), s = std::sin (angle);
            return Point { f.centre.x + f.px (zoom * (x * c - y * s)), f.centre.y + f.px (zoom * (x * s + y * c)) };
        };
        auto step = [&] (int i, int j) { return ((i * fifth + j * third) % n + n) % n; };
        auto lit = [&] (int s) { return std::clamp ((chroma[static_cast<std::size_t> (s)] - 0.2f) * 1.25f, 0.0f, 1.0f); };
        auto colourOf = [&] (int s) { return paletteColour (style.palette, positionOf (tuning, s)); };

        const float halfWidth = 0.5f * static_cast<float> (canvas.width()) / f.unit, halfHeight = 0.5f * static_cast<float> (canvas.height()) / f.unit;
        const int rows = static_cast<int> (halfHeight * 1.3f / (cell * 0.866f)) + 2;
        const int columns = static_cast<int> (halfWidth * 1.2f / cell) + 2;

        for (int j = -rows; j <= rows; ++j)
        {
            const int middle = -j / 2;
            for (int i = middle - columns; i <= middle + columns; ++i)
            {
                const Point a = place (i, j), b = place (i + 1, j), c = place (i, j + 1), d = place (i + 1, j - 1);
                const int sa = step (i, j), sb = step (i + 1, j), sc = step (i, j + 1), sd = step (i + 1, j - 1);
                const float la = lit (sa), lb = lit (sb), lc = lit (sc), ld = lit (sd);

                // Major triad above the fifth, minor below.
                for (const auto& [third_, corner, level] : { std::tuple { sc, c, la * lb * lc }, std::tuple { sd, d, la * lb * ld } })
                    if (const float light = std::cbrt (level); level > 0.002f)
                    {
                        const std::array<Point, 3> triangle { a, b, corner };
                        canvas.fill (triangle, vivid (colourOf (sa) + colourOf (sb) + colourOf (third_)) * (light * light * (triangles + 0.2f * gain * now.onset)));
                    }

                const Colour quiet = paletteColour (style.palette, 0.6f) * 0.07f;
                for (const auto& [to, s, l] : { std::tuple { b, sb, lb }, std::tuple { c, sc, lc }, std::tuple { d, sd, ld } })
                    canvas.line (a, to, f.px (0.003f + 0.010f * la * l), quiet + mix (colourOf (sa), colourOf (s), 0.5f) * (0.8f * la * l));

                canvas.disc (a, f.px (nodes * (0.014f + 0.032f * la * std::sqrt (gain))), colourOf (sa) * (0.18f + 0.85f * la));
                if (la > 0.05f)
                    canvas.glow (a, f.px (0.17f), colourOf (sa) * (la * (0.12f + 0.3f * now.onset)));
            }
        }
    }

    // -- Bloom: every attack opens a flower of the notes heard at that moment ----------------------------------
    void drawBloom (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [leaves, roundness, duration, size] = parameters<4> (style);
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const auto n = static_cast<std::size_t> (tuning.divisions());
        const double life = (3.6 - 2.0 * style.speed) * static_cast<double> (duration);
        const float turn = turnsAt (time, 0.02 * style.speed);
        std::vector<float> chroma (n);

        const auto& attacks = track.onsets();
        const auto first = std::lower_bound (attacks.begin(), attacks.end(), time - life, [] (const Onset& o, double t) { return o.time < t; });
        const auto last = std::upper_bound (first, attacks.end(), time, [] (double t, const Onset& o) { return t < o.time; });
        const float crowd = 1.0f / std::sqrt (std::max (1.0f, 0.5f * static_cast<float> (last - first))); // fast playing must not burn the picture
        for (auto it = first; it != last; ++it)
        {
            const auto age = static_cast<float> ((time - it->time) / life); // 0..1
            track.chroma (it->time + 0.08, chroma);                         // once the notes have settled
            const float open = 1.0f - (1.0f - age) * (1.0f - age) * (1.0f - age);
            const float reach = (0.55f + 0.5f * it->strength * std::sqrt (gain)) * open;
            const float light = (1.0f - age) * (1.0f - age) * (0.35f + 0.65f * it->strength) * crowd;
            const auto index = static_cast<float> (it - attacks.begin());
            const float tilt = turn + fraction (index * 0.381966f) + 0.08f * age; // golden angle: flowers never line up

            // One layer of petals per note: as many as its rank in the chord allows.
            int rank = 0;
            for (std::size_t s = 0; s < n; ++s)
            {
                const float v = chroma[s];
                if (v < 0.35f)
                    continue;
                const float at = positionOf (tuning, static_cast<int> (s));
                const auto colour = paletteColour (style.palette, at);
                const int petals = whole (leaves) + 2 * (rank % 4);
                const float radius = 1.05f * size * reach * (0.55f + 0.45f * v) * (1.0f - 0.10f * static_cast<float> (rank % 4));
                std::array<Point, 200> outline;
                for (std::size_t i = 0; i < outline.size(); ++i)
                {
                    const float a = static_cast<float> (i) / static_cast<float> (outline.size());
                    const float petal = std::abs (std::cos (0.5f * kTurn * a * static_cast<float> (petals)));
                    outline[i] = f.polar (a + tilt + at, radius * (0.42f + 0.58f * std::pow (petal, 1.4f - roundness)));
                }
                canvas.fill (outline, colour * (0.09f * light * v));
                canvas.polyline (outline, f.px (0.0055f * (1.0f - 0.5f * age)), colour * (1.6f * light * v), true);
                for (int p = 0; p < petals; ++p)
                    canvas.disc (f.polar (static_cast<float> (p) / static_cast<float> (petals) + tilt + at, radius * (1.03f + 0.25f * age)),
                                 f.px (0.010f * (1.0f - age)), colour * (light * v));
                ++rank;
            }
        }

        // The heart breathes with the level between the attacks.
        const auto now = track.at (time);
        Bands bands;
        track.bands (time, bands);
        std::array<Point, 120> heart;
        for (std::size_t i = 0; i < heart.size(); ++i)
        {
            const float a = static_cast<float> (i) / static_cast<float> (heart.size());
            const float v = bandAt (bands, 0.1f + 0.6f * std::abs (2.0f * fraction (a * 3.0f) - 1.0f));
            heart[i] = f.polar (a - turn, 0.05f + 0.07f * now.level + 0.09f * gain * v * v);
        }
        canvas.fill (heart, paletteColour (style.palette, turn) * (0.15f + 0.3f * now.level));
        canvas.polyline (heart, f.px (0.005f), paletteColour (style.palette, turn + 0.1f) * 0.8f, true);
    }

    // == Geometry of the tuning ===========================================================
    // The motifs below take their very shape from the number of notes in the octave:
    // the same music does not draw the same thing in 12, 19 or 31 notes.

    struct Sounding
    {
        int step;
        float at;     // position in the octave, 0..1
        float weight; // 0..1, comes and goes smoothly
    };

    /** The strongest notes of an instant, in ascending order. */
    std::vector<Sounding> soundingNotes (const FeatureTrack& track, double time, std::size_t most)
    {
        const auto& tuning = track.getTuning();
        std::vector<float> chroma (static_cast<std::size_t> (tuning.divisions()));
        track.chroma (time, chroma);

        // Measured from the first note left out, so that a note entering the list does so from zero.
        float floor = 0.22f;
        if (chroma.size() > most)
        {
            auto sorted = chroma;
            std::nth_element (sorted.begin(), sorted.begin() + static_cast<std::ptrdiff_t> (most), sorted.end(), std::greater<>());
            floor = std::max (floor, sorted[most]);
        }
        std::vector<Sounding> notes;
        for (std::size_t s = 0; s < chroma.size(); ++s)
            if (chroma[s] > floor)
                notes.push_back ({ static_cast<int> (s), positionOf (tuning, static_cast<int> (s)), std::min (1.0f, (chroma[s] - floor) * 2.5f) });
        return notes;
    }

    // -- Stars: each interval heard, repeated until it closes on itself -------------------------
    void drawStars (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [echoes, most, thickness] = parameters<3> (style);
        const Frame f (canvas);
        const auto now = track.at (time);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const int n = tuning.divisions();
        const auto count = static_cast<std::size_t> (n);
        const float turn = turnsAt (time, 0.02 * style.speed);
        const float thin = std::min (1.0f, std::sqrt (24.0f / static_cast<float> (n)));

        std::vector<float> chroma (count);
        track.chroma (time, chroma);

        const int trails = whole (echoes);
        for (int e = trails; e >= 0; --e)
        {
            const auto notes = soundingNotes (track, time - 0.22 * e, static_cast<std::size_t> (whole (most)));
            std::vector<float> intervals (count / 2 + 1);
            for (std::size_t i = 0; i < notes.size(); ++i)
                for (std::size_t j = i + 1; j < notes.size(); ++j)
                {
                    const int up = notes[j].step - notes[i].step;
                    auto& w = intervals[static_cast<std::size_t> (std::min (up, n - up))];
                    w = std::max (w, notes[i].weight * notes[j].weight);
                }

            // Past stars shrink towards the centre, turning a little.
            const float radius = (0.86f + 0.03f * gain * now.bass) * std::pow (0.66f, static_cast<float> (e));
            const float twist = turn - 0.03f * style.speed * static_cast<float> (e);
            const float fade = e == 0 ? 1.0f : 0.45f / static_cast<float> (e);
            for (int k = 1; k <= n / 2; ++k)
            {
                const float w = intervals[static_cast<std::size_t> (k)];
                if (w < 0.01f)
                    continue;
                const auto colour = paletteColour (style.palette, 2.0f * positionOf (tuning, k) * 0.83f);
                const int lines = 2 * k == n ? k : n; // half an octave: each diameter once
                for (int s = 0; s < lines; ++s)
                {
                    const int to = (s + k) % n;
                    const float own = e == 0 ? chroma[static_cast<std::size_t> (s)] * chroma[static_cast<std::size_t> (to)] : 0.0f;
                    canvas.line (f.polar (positionOf (tuning, s) + twist, radius), f.polar (positionOf (tuning, to) + twist, radius),
                                 f.px (thickness * (0.0035f + 0.009f * own)), colour * (fade * w * (0.30f * thin + 0.25f * now.onset * thin + 0.7f * own)));
                }
            }
        }

        for (int s = 0; s < n; ++s)
        {
            const float v = chroma[static_cast<std::size_t> (s)];
            const auto colour = paletteColour (style.palette, positionOf (tuning, s));
            const Point p = f.polar (positionOf (tuning, s) + turn, 0.86f + 0.03f * gain * now.bass);
            canvas.disc (p, f.px (std::min (0.035f, 0.8f / static_cast<float> (n)) * (0.3f + 0.8f * v)), colour * (0.3f + 0.7f * v));
            canvas.glow (p, f.px (0.12f * v), colour * (0.4f * v));
        }
    }

    // -- Mosaic: a rosette of rhombi with one tile, and only one, for every pair of notes ---------------
    void drawMosaic (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [size, filling, edges] = parameters<3> (style);
        const Frame f (canvas);
        const auto now = track.at (time);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const int n = tuning.divisions();
        const auto count = static_cast<std::size_t> (n);
        const float turn = turnsAt (time, 0.015 * style.speed);
        if (n < 3)
            return;

        // One unit vector per note, in its direction on the circle. The tile of two notes is the
        // rhombus built on their vectors; the ring it stands in is the size of the interval.
        std::vector<Point> direction (count);
        for (int s = 0; s < n; ++s)
        {
            const float a = (positionOf (tuning, s) + turn) * kTurn;
            direction[static_cast<std::size_t> (s)] = { std::sin (a), -std::cos (a) };
        }
        const int rings = (n - 1) / 2;
        const float scale = f.px (size * (1.0f + 0.015f * gain * now.bass)) * std::sin (0.5f * kTurn / static_cast<float> (n));

        std::vector<float> chroma (count);
        track.chroma (time, chroma);
        auto lit = [&] (int s) { return std::clamp ((chroma[static_cast<std::size_t> (s)] - 0.15f) * 1.2f, 0.0f, 1.0f); };
        auto colourOf = [&] (int s) { return paletteColour (style.palette, positionOf (tuning, s)); };
        const float thickness = f.px (std::min (0.005f, 0.09f / static_cast<float> (n)));

        for (int s = 0; s < n; ++s)
        {
            Point base {}; // sum of the vectors strictly between the two notes
            for (int m = 1; m <= rings + (n % 2 == 0 ? 1 : 0); ++m)
            {
                const int t = (s + m) % n;
                const Point a = direction[static_cast<std::size_t> (s)], b = direction[static_cast<std::size_t> (t)];
                auto place = [&] (float x, float y) { return Point { f.centre.x + scale * x, f.centre.y + scale * y }; };
                const Point p0 = place (base.x, base.y), p1 = place (base.x + a.x, base.y + a.y);
                const Point p2 = place (base.x + a.x + b.x, base.y + a.y + b.y), p3 = place (base.x + b.x, base.y + b.y);
                base = { base.x + b.x, base.y + b.y };

                const float la = lit (s), lb = lit (t), both = std::sqrt (la * lb);
                const auto colour = vivid (colourOf (s) + colourOf (t));
                if (m > rings)
                {
                    // Half an octave exactly: the rhombus is flat, a side of the outline.
                    canvas.line (p0, p1, thickness * (1.0f + 3.0f * both), colour * (0.12f + 0.9f * both));
                    continue;
                }
                const std::array<Point, 4> tile { p0, p1, p2, p3 };
                // A single note shows as the two spirals of tiles it belongs to.
                canvas.fill (tile, colour * (filling * (0.025f + 0.10f * std::max (la, lb) * (0.4f + now.level) + (0.65f + 0.3f * gain * now.onset) * both * both)));
                canvas.line (p0, p1, thickness, colour * (edges * (0.10f + 0.6f * both)));
                canvas.line (p1, p2, thickness, colour * (edges * (0.10f + 0.6f * both)));
            }
        }
    }

    // -- Quasicrystal: one plane wave per note of the tuning, in its direction on the octave ----------------
    void drawQuasicrystal (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [scale, sharpness, outlines] = parameters<3> (style);
        const Frame f (canvas);
        const auto now = track.at (time);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const int n = tuning.divisions();

        std::vector<float> sounding (static_cast<std::size_t> (n));
        for (const auto& note : soundingNotes (track, time, 7))
            sounding[static_cast<std::size_t> (note.step)] = note.weight;

        // Waves of equal strength make a pattern with the symmetry of the tuning, which never
        // repeats (except for 2, 3, 4 or 6 directions); the notes heard pull it their way.
        const float density = kTurn * scale / (1.0f + 0.06f * gain * now.bass);
        const float swell = kTurn * turnsAt (time, 0.12 * style.speed);
        const float quiet = 1.0f / std::sqrt (static_cast<float> (n));

        // The pattern is smooth: worked out on a grid about 200 points high, then interpolated.
        const float cell = std::max (1.0f, f.unit / 200.0f);
        const int gw = static_cast<int> (std::ceil (static_cast<float> (canvas.width()) / cell)) + 2;
        const int gh = static_cast<int> (std::ceil (static_cast<float> (canvas.height()) / cell)) + 2;
        struct Cell { float sum = 0.0f; Colour tint; };
        std::vector<Cell> grid (static_cast<std::size_t> (gw) * static_cast<std::size_t> (gh));
        float power = 0.0f, tints = 0.0f;
        for (int note = 0; note < n; ++note)
        {
            const float own = sounding[static_cast<std::size_t> (note)];
            const float weight = quiet + 0.32f * std::sqrt (gain) * own;
            const float share = 0.04f * quiet + own;
            const float at = positionOf (tuning, note), angle = at * kTurn;
            const auto colour = paletteColour (style.palette, at);
            const float dx = std::sin (angle) * density * cell / f.unit, dy = -std::cos (angle) * density * cell / f.unit;
            power += weight * weight;
            tints += share;
            const float stepC = std::cos (dx), stepS = std::sin (dx);
            for (int y = 0; y < gh; ++y)
            {
                // cos (start + x * dx) along the row, by rotation.
                const float start = -f.centre.x / cell * dx + (static_cast<float> (y) - f.centre.y / cell) * dy + swell;
                float c = std::cos (start), sine = std::sin (start);
                Cell* row = grid.data() + static_cast<std::size_t> (y) * static_cast<std::size_t> (gw);
                for (int x = 0; x < gw; ++x)
                {
                    row[x].sum += weight * c;
                    row[x].tint = row[x].tint + colour * (share * (1.05f + c));
                    const float next = c * stepC - sine * stepS;
                    sine = sine * stepC + c * stepS;
                    c = next;
                }
            }
        }

        const float level = 0.65f / std::sqrt (power), tintLevel = 1.0f / std::max (1.0e-6f, tints);
        const float brightness = 0.22f + 0.78f * std::min (1.0f, 1.5f * now.level);
        const float corner = f.centre.x * f.centre.x + f.centre.y * f.centre.y;
        for (int y = 0; y < canvas.height(); ++y)
        {
            float* out = canvas.row (y);
            const float gy = (static_cast<float> (y) + 0.5f) / cell;
            const int iy = static_cast<int> (gy);
            const float ty = gy - static_cast<float> (iy), py = static_cast<float> (y) + 0.5f - f.centre.y;
            const Cell* r0 = grid.data() + static_cast<std::size_t> (iy) * static_cast<std::size_t> (gw);
            const Cell* r1 = r0 + gw;
            for (int x = 0; x < canvas.width(); ++x, out += 3)
            {
                const float gx = (static_cast<float> (x) + 0.5f) / cell;
                const int ix = static_cast<int> (gx);
                const float tx = gx - static_cast<float> (ix), px = static_cast<float> (x) + 0.5f - f.centre.x;
                const float a = r0[ix].sum + tx * (r0[ix + 1].sum - r0[ix].sum), b = r1[ix].sum + tx * (r1[ix + 1].sum - r1[ix].sum);
                const float v = (a + ty * (b - a)) * level;
                const auto tint = mix (mix (r0[ix].tint, r0[ix + 1].tint, tx), mix (r1[ix].tint, r1[ix + 1].tint, tx), ty) * tintLevel;

                // Bright islands where the waves agree, thin lines around them.
                const float island = v > 0.0f ? std::min (1.1f, v * v * 2.2f) : 0.0f;
                const float edge = (v - 0.18f) * sharpness;
                const float light = brightness * (1.0f - 0.65f * (px * px + py * py) / corner) * (island + outlines / (1.0f + edge * edge));
                const auto c = vivid (tint) * light;
                out[0] += c.r;
                out[1] += c.g;
                out[2] += c.b;
            }
        }
    }

    // -- Torus: the notes on a ring where fifths and thirds are close neighbours ----------------------------------
    struct TorusLayout { int n = 0, fifth = 0, third = 0, around = 0, across = 0; };

    float wrapped (float v) { return v - std::round (v); } // -0.5..0.5

    /**
        Step s stands at (s * around / n, s * across / n) turns. Among all such even layouts, the one
        where fifths, major and minor thirds are the shortest for the room between two notes.
    */
    const TorusLayout& torusLayout (int n, int fifth, int third)
    {
        thread_local TorusLayout layout;
        if (layout.n == n && layout.fifth == fifth && layout.third == third)
            return layout;
        layout = { n, fifth, third, 1, 0 };
        float best = 1.0e9f;
        const int most = std::min (n, 64);
        for (int a = 0; a < most; ++a)
            for (int b = 0; b < most; ++b)
            {
                auto length2 = [&] (int s)
                {
                    const float u = 2.2f * wrapped (static_cast<float> (s * a % n) / static_cast<float> (n)); // the long way round
                    const float v = wrapped (static_cast<float> (s * b % n) / static_cast<float> (n));
                    return u * u + v * v;
                };
                const float edges = length2 (fifth) + length2 (third) + length2 (((fifth - third) % n + n) % n);
                float room = 1.0e9f;
                for (int s = 1; s <= n / 2 && room > edges / best; ++s)
                    room = std::min (room, length2 (s));
                if (room > 1.0e-6f && edges / room < best)
                {
                    best = edges / room;
                    layout.around = a;
                    layout.across = b;
                }
            }
        return layout;
    }

    void drawTorus (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [thickness, angle, mesh] = parameters<3> (style);
        const Frame f (canvas);
        const auto now = track.at (time);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const int n = tuning.divisions();
        const int fifth = tuning.stepsFromRatio (1.5) % n, third = tuning.stepsFromRatio (1.25) % n;
        const auto& layout = torusLayout (n, fifth, third);

        std::vector<float> chroma (static_cast<std::size_t> (n));
        track.chroma (time, chroma);
        auto lit = [&] (int s) { return std::clamp ((chroma[static_cast<std::size_t> (s)] - 0.15f) * 1.2f, 0.0f, 1.0f); };
        auto colourOf = [&] (int s) { return paletteColour (style.palette, positionOf (tuning, s)); };

        const float spin = kTurn * turnsAt (time, 0.05 * style.speed), roll = turnsAt (time, 0.03 * style.speed);
        const float tilt = angle + 0.25f * std::sin (kTurn * turnsAt (time, 0.03 * style.speed));
        const float tube = thickness * (1.0f + 0.08f * gain * now.bass);
        // Wider than high: a square or upright picture must still hold it whole.
        const float fit = 3.6f * std::min (1.0f, 0.74f * f.centre.x / f.unit);
        struct Spot { Point p; float depth; }; // depth: 0 at the back, 1 at the front
        auto project = [&] (float u, float v, float swell)
        {
            const float a = u * kTurn + spin, b = (v + roll) * kTurn;
            const float r = 0.66f + tube * swell * std::cos (b);
            const float x = r * std::cos (a), y0 = r * std::sin (a), z0 = tube * swell * std::sin (b);
            const float y = y0 * std::cos (tilt) - z0 * std::sin (tilt), z = y0 * std::sin (tilt) + z0 * std::cos (tilt);
            const float zoom = fit / (3.4f - z);
            return Spot { { f.centre.x + f.px (x * zoom), f.centre.y + f.px (y * zoom) }, std::clamp (0.5f + 0.55f * z, 0.0f, 1.0f) };
        };
        auto placeOf = [&] (int s)
        {
            return std::pair { static_cast<float> (s * layout.around % n) / static_cast<float> (n), static_cast<float> (s * layout.across % n) / static_cast<float> (n) };
        };
        const float light = std::min (1.0f, std::sqrt (19.0f / static_cast<float> (n)));

        // The surface itself, barely visible.
        const auto wall = paletteColour (style.palette, 0.6f);
        auto trace = [&] (auto&& place, int pieces)
        {
            Spot previous = place (0.0f);
            for (int i = 1; i <= pieces; ++i)
            {
                const Spot next = place (static_cast<float> (i) / static_cast<float> (pieces));
                const float depth = 0.5f * (previous.depth + next.depth);
                canvas.line (previous.p, next.p, f.px (0.0025f), wall * (mesh * (0.03f + 0.16f * depth * depth)));
                previous = next;
            }
        };
        for (int i = 0; i < 48; ++i)
            trace ([&] (float k) { return project (static_cast<float> (i) / 48.0f, k, 1.0f); }, 28);
        for (int i = 0; i < 12; ++i)
            trace ([&] (float k) { return project (k, static_cast<float> (i) / 12.0f - roll, 1.0f); }, 72);

        for (int s = 0; s < n; ++s)
        {
            const auto [u, v] = placeOf (s);
            const float la = lit (s);
            // Triads: major, then minor (the third below the fifth).
            const auto here = project (u, v, 1.0f);
            for (const int middle : { third, ((fifth - third) % n + n) % n })
            {
                const int t = (s + middle) % n, q = (s + fifth) % n;
                const float all = la * lit (t) * lit (q);
                if (all < 0.002f)
                    continue;
                const auto [ut, vt] = placeOf (t);
                const auto [uq, vq] = placeOf (q);
                const std::array<Point, 3> triangle { here.p, project (ut, vt, 1.0f).p, project (uq, vq, 1.0f).p };
                canvas.fill (triangle, vivid (colourOf (s) + colourOf (t) + colourOf (q)) * (std::cbrt (all * all) * (0.30f + 0.2f * gain * now.onset)));
            }
            // Fifths and thirds along the surface.
            for (const int interval : { fifth, third, ((fifth - third) % n + n) % n })
            {
                const int t = (s + interval) % n;
                const auto [ut, vt] = placeOf (t);
                const float du = wrapped (ut - u), dv = wrapped (vt - v);
                const float both = la * lit (t);
                const auto colour = mix (colourOf (s), colourOf (t), 0.5f);
                Spot previous = here;
                constexpr int kPieces = 10;
                for (int i = 1; i <= kPieces; ++i)
                {
                    const float k = static_cast<float> (i) / kPieces;
                    const auto next = project (u + du * k, v + dv * k, 1.0f);
                    const float depth = 0.5f * (previous.depth + next.depth);
                    canvas.line (previous.p, next.p, f.px ((0.003f + 0.006f * depth) * (1.0f + 1.5f * both)), colour * ((0.08f + 0.55f * light * depth) * (1.0f + 2.0f * both)));
                    previous = next;
                }
            }
            const float near = 0.25f + 0.75f * here.depth;
            canvas.disc (here.p, f.px ((0.012f + 0.030f * la * std::sqrt (gain)) * (0.5f + here.depth)), colourOf (s) * (near * (0.35f + 0.65f * la)));
            canvas.glow (here.p, f.px (0.16f * la * (0.5f + here.depth)), colourOf (s) * (near * la * (0.35f + 0.4f * now.onset)));
        }
    }

    // -- Fractal: the chord multiplied by itself: on each corner, the same chord transposed to that note --------------
    struct Fractal
    {
        struct Corner
        {
            float at;   // position in the octave, 0..1
            float glow; // how much the note is heard
            Colour colour;
        };

        Canvas& canvas;
        std::vector<Corner> corners;
        float root;                 // position of the root: its corner bears the chord untransposed
        float ratio, thickness, filling;
        static constexpr std::size_t kMostLevels = 5;
        std::array<float, kMostLevels> grown; // 0..1 for each level: they come out one after the other
        int depth;

        void draw (Point centre, float radius, float transposed, int level, float light, Colour colour) const
        {
            const float grow = static_cast<std::size_t> (level) < kMostLevels ? grown[static_cast<std::size_t> (level)] : 0.0f;
            if (grow <= 0.0f || radius < 1.0f || light < 0.01f)
                return;
            std::vector<Point> points;
            for (const auto& c : corners)
            {
                const float a = (c.at + transposed) * kTurn;
                points.push_back ({ centre.x + grow * radius * std::sin (a), centre.y - grow * radius * std::cos (a) });
            }
            canvas.fill (points, colour * ((level == 0 ? 0.10f : 0.16f) * filling * light));
            canvas.polyline (points, thickness * std::pow (0.6f, static_cast<float> (level)), colour * light, points.size() > 2);
            if (level + 1 < depth)
                for (std::size_t i = 0; i < corners.size(); ++i)
                    draw (points[i], radius * ratio, transposed + corners[i].at - root, level + 1,
                          level == 0 ? light * (0.45f + 0.55f * corners[i].glow) : light * 0.62f, level == 0 ? corners[i].colour : colour);
        }
    };

    void drawFractal (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [levels, proportion, thickness, filling] = parameters<4> (style);
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const int n = tuning.divisions();
        std::vector<float> chroma (static_cast<std::size_t> (n));
        track.chroma (time, chroma);

        // The scale the chord is cut from: a corner points to its note.
        for (int s = 0; s < n; ++s)
        {
            const float at = positionOf (tuning, s), v = chroma[static_cast<std::size_t> (s)];
            const auto colour = paletteColour (style.palette, at);
            canvas.line (f.polar (at, 0.82f), f.polar (at, 0.845f), f.px (0.004f + 0.006f * v), colour * (0.3f + 0.7f * v));
            canvas.glow (f.polar (at, 0.83f), f.px (0.10f * v), colour * (0.5f * v));
        }

        const auto& chords = track.chords();
        const int current = chordAt (track, time);
        const double change = changeTime (style);
        const float sounding = std::min (1.0f, 4.0f * track.at (time).level);
        for (int k = std::min (1, current); k >= 0; --k) // the previous chord fades while the new one unfolds
        {
            const auto& chord = chords[static_cast<std::size_t> (current - k)];
            const double age = time - chords[static_cast<std::size_t> (current)].start;
            const float light = k == 0 ? 0.35f + 0.6f * sounding : 0.6f * (1.0f - eased (age / change));
            if (light <= 0.0f)
                continue;

            const auto count = chord.steps.size();
            const int depth = std::min (whole (levels), count <= 3 ? 5 : count == 4 ? 4 : 3);
            const float ratio = proportion * (count <= 2 ? 0.5f : count == 3 ? 0.44f : count == 4 ? 0.37f : 0.33f);
            Fractal fractal { canvas, {}, positionOf (tuning, chord.root), ratio, f.px (thickness), filling, {}, depth };
            for (const int s : chord.steps)
                fractal.corners.push_back ({ positionOf (tuning, s), std::min (1.0f, chroma[static_cast<std::size_t> (s)] * std::sqrt (gain)),
                                             paletteColour (style.palette, positionOf (tuning, s)) });
            float extent = 0.0f, size = 1.0f;
            for (int level = 0; level < depth; ++level, size *= ratio)
            {
                extent += size;
                fractal.grown[static_cast<std::size_t> (level)] = k == 0 ? eased (age / change - 0.75 * level) : 1.0f;
            }
            fractal.draw (f.centre, f.px (0.80f / extent), 0.0f, 0, light, mix (chordColour (tuning, chord, style.palette), { 1.0f, 1.0f, 1.0f }, 0.5f));

            if (style.names)
            {
                // One after the other, or the two chords would write over each other.
                const float shown = k == 0 ? eased (2.0 * age / change - 1.0) : 1.0f - eased (2.0 * age / change);
                const bool flats = prefersFlats (tuning, chord);
                for (const int s : chord.steps)
                    write (canvas, stepName (tuning, s, flats), f.polar (positionOf (tuning, s), 0.915f), f.px (n <= 12 ? 0.062f : 0.05f),
                           paletteColour (style.palette, positionOf (tuning, s)) * (0.9f * shown));
                writeChordName (canvas, f, tuning, chord, Colour { 0.8f, 0.8f, 0.85f } * shown);
            }
        }
    }

    // -- Voices ----------------------------------------------------------------------------
    // The next three motifs follow each voice from one chord to the next (HeldChord::moves).
    // A voice leaves a little before the change, so as to arrive with the new chord.

    /** Seconds a voice takes to reach a chord; less when the chord before is short. */
    double leadInto (const std::vector<HeldChord>& chords, std::size_t chord, const Style& style)
    {
        return chord == 0 ? 0.0 : std::min (1.4 * changeTime (style), 0.6 * (chords[chord].start - chords[chord - 1].start));
    }

    /** Where the voices are: on the way to `chord` from the one before, or there (progress 1). chord -1: nothing yet. */
    struct Passage
    {
        int chord;
        float progress;
    };

    Passage passageAt (const FeatureTrack& track, double time, const Style& style)
    {
        const auto& chords = track.chords();
        const int current = chordAt (track, time);
        const auto next = static_cast<std::size_t> (current + 1);
        if (current >= 0 && next < chords.size())
            if (const double lead = leadInto (chords, next, style); time > chords[next].start - lead)
                return { current + 1, eased (1.0 + (time - chords[next].start) / lead) };
        return { current, 1.0f };
    }

    /** One voice at one instant. */
    struct Voice
    {
        float height; // cents
        int step;     // the note it goes to, or is on
        Colour colour;
    };

    std::vector<Voice> voicesAt (const FeatureTrack& track, const Passage& p, Palette palette)
    {
        std::vector<Voice> voices;
        if (p.chord < 0)
            return voices;
        const auto& tuning = track.getTuning();
        const auto& chord = track.chords()[static_cast<std::size_t> (p.chord)];
        const auto colour = [&] (int step) { return paletteColour (palette, positionOf (tuning, step)); };
        if (p.progress >= 1.0f || p.chord == 0)
            for (std::size_t i = 0; i < chord.steps.size(); ++i)
                voices.push_back ({ chord.heights[i], chord.steps[i], colour (chord.steps[i]) });
        else
        {
            const auto& before = track.chords()[static_cast<std::size_t> (p.chord - 1)];
            for (const auto& m : chord.moves)
                voices.push_back ({ before.heights[static_cast<std::size_t> (m.from)] + p.progress * m.cents, chord.steps[static_cast<std::size_t> (m.to)],
                                    mix (colour (before.steps[static_cast<std::size_t> (m.from)]), colour (chord.steps[static_cast<std::size_t> (m.to)]), p.progress) });
        }
        std::sort (voices.begin(), voices.end(), [] (const Voice& a, const Voice& b) { return a.height < b.height; });
        return voices;
    }

    /** A strand of a voice, short enough to be drawn straight. */
    struct Strand
    {
        double from, to; // seconds
        float fromHeight, toHeight;
        Colour colour;
    };

    /** The voices between two instants, cut in strands of `longest` seconds at most. `now` is always a cut. */
    template <typename Draw>
    void forEachStrand (const FeatureTrack& track, const Style& style, double from, double to, double now, double longest, Draw&& draw)
    {
        const auto& tuning = track.getTuning();
        const auto& chords = track.chords();
        const auto colour = [&] (int step) { return paletteColour (style.palette, positionOf (tuning, step)); };
        const auto cut = [&] (double a, double b, double piece, auto&& heightAt, auto&& colourAt)
        {
            // Cuts at fixed instants of the piece, not of the picture: nothing shimmers as it scrolls.
            const int count = std::max (1, static_cast<int> (std::ceil ((b - a) / piece)));
            const auto one = [&] (double x, double y)
            {
                x = std::max (x, from);
                y = std::min (y, to);
                if (y > x)
                    draw (Strand { x, y, heightAt ((x - a) / (b - a)), heightAt ((y - a) / (b - a)), colourAt ((0.5 * (x + y) - a) / (b - a)) });
            };
            for (int i = 0; i < count; ++i)
            {
                const double x = a + (b - a) * i / count, y = a + (b - a) * (i + 1) / count;
                if (now > x && now < y)
                {
                    one (x, now);
                    one (now, y);
                }
                else
                    one (x, y);
            }
        };
        for (auto c = static_cast<std::size_t> (std::max (0, chordAt (track, from))); c < chords.size(); ++c)
        {
            const auto& chord = chords[c];
            const double lead = leadInto (chords, c, style);
            if (chord.start - lead > to)
                break;
            if (c > 0 && lead > 0.0)
                for (const auto& m : chord.moves)
                {
                    const auto& before = chords[c - 1];
                    const float start = before.heights[static_cast<std::size_t> (m.from)];
                    const auto a = colour (before.steps[static_cast<std::size_t> (m.from)]), b = colour (chord.steps[static_cast<std::size_t> (m.to)]);
                    cut (chord.start - lead, chord.start, std::min (longest, lead / 14.0), [&] (double t) { return start + eased (t) * m.cents; }, [&] (double t) { return mix (a, b, eased (t)); });
                }
            const double until = c + 1 < chords.size() ? chords[c + 1].start - leadInto (chords, c + 1, style) : chord.end;
            if (until > chord.start)
                for (std::size_t i = 0; i < chord.steps.size(); ++i)
                    cut (chord.start, until, longest, [&] (double) { return chord.heights[i]; }, [&] (double) { return colour (chord.steps[i]); });
        }
    }

    /** Straight piece of a ribbon: flat ends, so that the next piece carries on without a bead of light. */
    void ribbon (Canvas& canvas, Point a, Point b, Point acrossA, Point acrossB, Colour colour)
    {
        const std::array<Point, 4> corners { Point { a.x + acrossA.x, a.y + acrossA.y }, Point { b.x + acrossB.x, b.y + acrossB.y },
                                             Point { b.x - acrossB.x, b.y - acrossB.y }, Point { a.x - acrossA.x, a.y - acrossA.y } };
        canvas.fill (corners, colour);
    }

    // -- Voice lines: time runs to the left, one line per voice -----------------------------------
    void drawVoiceLines (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [height, cursor, thickness, staff] = parameters<4> (style);
        const Frame f (canvas);
        const auto& tuning = track.getTuning();
        const auto& chords = track.chords();
        const int n = tuning.divisions();
        const float width = static_cast<float> (canvas.width());
        const float nowX = cursor * width;
        const float perSecond = f.px (0.20f + 0.34f * style.speed);
        const float perCent = f.px (height) / 1200.0f;
        const auto passage = passageAt (track, time, style);
        if (chords.empty())
            return;

        // The view follows the voices when they climb or go down together.
        const auto middle = [&] (int chord)
        {
            const auto& h = chords[static_cast<std::size_t> (std::max (0, chord))].heights;
            return std::accumulate (h.begin(), h.end(), 0.0f) / static_cast<float> (h.size());
        };
        const float camera = middle (passage.chord - 1) + passage.progress * (middle (passage.chord) - middle (passage.chord - 1));
        const auto xOf = [&] (double t) { return nowX + static_cast<float> (t - time) * perSecond; };
        const auto yOf = [&] (float cents) { return f.centre.y - (cents - camera) * perCent; };
        const auto lightOf = [&] (double t) { return t > time ? 0.16f : 0.45f + 0.55f * std::exp (static_cast<float> (t - time) * 0.5f); };
        const double first = time - static_cast<double> (nowX / perSecond), last = time + static_cast<double> ((width - nowX) / perSecond);

        if (n <= 31) // the steps of the tuning, as staff lines
        {
            const auto period = static_cast<float> (tuning.periodCents());
            const float reach = 0.5f * static_cast<float> (canvas.height()) / perCent;
            for (int octave = static_cast<int> (std::floor ((camera - reach) / period)); static_cast<float> (octave) * period < camera + reach; ++octave)
                for (int s = 0; s < n; ++s)
                {
                    const float y = yOf (static_cast<float> (octave) * period + static_cast<float> (tuning.stepCents (s)));
                    canvas.line ({ 0.0f, y }, { width, y }, f.px (0.0025f), paletteColour (style.palette, positionOf (tuning, s)) * staff);
                }
        }
        canvas.line ({ nowX, 0.0f }, { nowX, static_cast<float> (canvas.height()) }, f.px (0.003f), { 0.12f, 0.12f, 0.14f });

        // Each chord ties its notes together where it starts.
        for (std::size_t c = 0; c < chords.size(); ++c)
        {
            const auto& chord = chords[c];
            const float x = xOf (chord.start);
            if (chord.end < first || x > width)
                continue;
            const bool current = static_cast<int> (c) == chordAt (track, time);
            const float light = current ? 1.0f : 0.5f * lightOf (chord.start);
            const auto [low, high] = std::minmax_element (chord.heights.begin(), chord.heights.end());
            canvas.line ({ x, yOf (*low) }, { x, yOf (*high) }, f.px (0.007f), chordColour (tuning, chord, style.palette) * (0.55f * light));
            const bool flats = prefersFlats (tuning, chord);
            for (std::size_t i = 0; i < chord.steps.size(); ++i)
            {
                const auto colour = paletteColour (style.palette, positionOf (tuning, chord.steps[i])) * light;
                canvas.disc ({ x, yOf (chord.heights[i]) }, f.px (0.018f), colour);
                if (style.names)
                {
                    const auto name = stepName (tuning, chord.steps[i], flats);
                    const float size = f.px (0.05f);
                    write (canvas, name, { x + f.px (0.03f) + 0.5f * widthOf (name, size), yOf (chord.heights[i]) - f.px (0.052f) }, size, colour * 0.9f);
                }
            }
            if (style.names)
            {
                const auto name = chordName (tuning, chord);
                const float size = f.px (0.085f);
                write (canvas, name, { x + 0.5f * widthOf (name, size), static_cast<float> (canvas.height()) - f.px (0.12f) }, size, Colour { 0.8f, 0.8f, 0.85f } * light);
            }
        }

        const float half = f.px (thickness);
        forEachStrand (track, style, first, last, time, 0.4, [&] (const Strand& s)
        {
            const Point a { xOf (s.from), yOf (s.fromHeight) }, b { xOf (s.to), yOf (s.toHeight) };
            // Upright ends: every strand of a voice meets the next one exactly.
            const float slope = std::hypot (b.x - a.x, b.y - a.y) / std::max (1.0e-3f, b.x - a.x);
            const Point across { 0.0f, half * std::min (3.0f, slope) };
            ribbon (canvas, a, b, across, across, s.colour * (0.9f * lightOf (0.5 * (s.from + s.to))));
        });

        std::vector<float> chroma (static_cast<std::size_t> (n));
        track.chroma (time, chroma);
        for (const auto& v : voicesAt (track, passage, style.palette))
        {
            const float heard = std::min (1.0f, chroma[static_cast<std::size_t> (v.step)] * std::sqrt (gainOf (style.reaction)));
            const Point p { nowX, yOf (v.height) };
            canvas.disc (p, f.px (0.016f + 0.016f * heard), v.colour);
            canvas.glow (p, f.px (0.06f + 0.10f * heard), v.colour * (0.2f + 0.45f * heard));
        }
    }

    // -- Glides: the chord on the circle of pitches, each note sliding to its next place --------------
    void drawVoiceGlides (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [trail, filling, thickness] = parameters<3> (style);
        const Frame f (canvas);
        const auto& tuning = track.getTuning();
        const auto& chords = track.chords();
        const int n = tuning.divisions();
        const auto period = static_cast<float> (tuning.periodCents());
        constexpr float kRadius = 0.76f;
        std::vector<float> chroma (static_cast<std::size_t> (n));
        track.chroma (time, chroma);

        canvas.ring (f.centre, f.px (kRadius), f.px (0.003f), paletteColour (style.palette, 0.6f) * 0.2f);
        const auto passage = passageAt (track, time, style);
        const HeldChord* chord = passage.chord >= 0 ? &chords[static_cast<std::size_t> (passage.chord)] : nullptr;
        const bool flats = chord != nullptr && prefersFlats (tuning, *chord);
        for (int s = 0; s < n; ++s)
        {
            const auto colour = paletteColour (style.palette, positionOf (tuning, s));
            const float at = positionOf (tuning, s), v = chroma[static_cast<std::size_t> (s)];
            canvas.disc (f.polar (at, kRadius), f.px (std::min (0.012f, 0.3f / static_cast<float> (n))), colour * 0.35f);
            canvas.glow (f.polar (at, kRadius), f.px (0.16f * v), colour * (0.35f * v));
            if (! style.names)
                continue;
            const auto has = [&] (const HeldChord& c) { return std::binary_search (c.steps.begin(), c.steps.end(), s); };
            float on = chord != nullptr && has (*chord) ? passage.progress : 0.0f;
            if (passage.chord > 0 && has (chords[static_cast<std::size_t> (passage.chord - 1)]))
                on = std::max (on, 1.0f - passage.progress);
            if (n <= 12 || on > 0.0f)
                write (canvas, stepName (tuning, s, flats), f.polar (at, 0.89f), f.px (n <= 12 ? 0.062f : 0.05f), colour * (n <= 12 ? 0.22f + 0.7f * on : 0.9f * on));
        }
        if (chord == nullptr)
            return;

        const float sounding = 0.5f + 0.5f * std::min (1.0f, 4.0f * track.at (time).level);
        std::vector<Point> corners;
        if (passage.chord > 0)
        {
            // The chord it comes from, and the way each voice went, brighter towards the arrival.
            const auto& before = chords[static_cast<std::size_t> (passage.chord - 1)];
            auto heights = before.heights;
            std::sort (heights.begin(), heights.end());
            for (const float h : heights)
                corners.push_back (f.polar (h / period, kRadius));
            canvas.polyline (corners, f.px (0.005f), chordColour (tuning, before, style.palette) * 0.22f, corners.size() > 2);

            constexpr int kPieces = 24;
            for (const auto& m : chord->moves)
            {
                const float start = before.heights[static_cast<std::size_t> (m.from)] / period, turn = passage.progress * m.cents / period;
                const auto a = paletteColour (style.palette, positionOf (tuning, before.steps[static_cast<std::size_t> (m.from)]));
                const auto b = paletteColour (style.palette, positionOf (tuning, chord->steps[static_cast<std::size_t> (m.to)]));
                for (int i = 0; i < kPieces && m.cents != 0.0f; ++i)
                {
                    const float x = static_cast<float> (i) / kPieces, y = static_cast<float> (i + 1) / kPieces;
                    const std::array<Point, 4> piece { f.polar (start + turn * x, kRadius - trail * x), f.polar (start + turn * y, kRadius - trail * y),
                                                       f.polar (start + turn * y, kRadius + trail * y), f.polar (start + turn * x, kRadius + trail * x) };
                    canvas.fill (piece, mix (a, b, y) * (0.15f + 0.75f * y));
                }
            }
        }

        const auto voices = voicesAt (track, passage, style.palette);
        corners.clear();
        for (const auto& v : voices)
            corners.push_back (f.polar (v.height / period, kRadius));
        auto tint = chordColour (tuning, *chord, style.palette);
        if (passage.chord > 0)
            tint = mix (chordColour (tuning, chords[static_cast<std::size_t> (passage.chord - 1)], style.palette), tint, passage.progress);
        canvas.fill (corners, tint * (filling * sounding));
        const std::size_t sides = corners.size() > 2 ? corners.size() : corners.size() - 1;
        for (std::size_t i = 0; i < sides; ++i)
        {
            const std::size_t j = (i + 1) % corners.size();
            canvas.line (corners[i], corners[j], f.px (thickness), vivid (voices[i].colour + voices[j].colour) * (0.85f * sounding));
        }
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            const float heard = std::min (1.0f, chroma[static_cast<std::size_t> (voices[i].step)] * std::sqrt (gainOf (style.reaction)));
            canvas.disc (corners[i], f.px (0.024f + 0.014f * heard), voices[i].colour);
        }
        if (style.names)
            writeChordName (canvas, f, tuning, *chord, Colour { 0.8f, 0.8f, 0.85f } * std::max (0.0f, 2.0f * passage.progress - 1.0f));
    }

    // -- Braid: the same circle seen along time, the voices as threads from chord to chord -------------
    void drawVoiceBraid (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const auto [depth, thickness, frames] = parameters<3> (style);
        const Frame f (canvas);
        const auto& tuning = track.getTuning();
        const auto& chords = track.chords();
        const auto period = static_cast<float> (tuning.periodCents());
        const double pace = static_cast<double> (depth) * (0.25 + 0.7 * static_cast<double> (style.speed)); // depth per second
        const auto scaleOf = [&] (double t) { return 1.0f / (1.0f + static_cast<float> (pace * (time - t))); };
        const auto lightOf = [&] (double t) { return std::pow (scaleOf (t), 0.7f); };
        const auto place = [&] (double t, float height) { return f.polar (height / period, 0.78f * scaleOf (t)); };
        const double first = std::max (0.0, time - 16.0 / pace);
        const auto passage = passageAt (track, time, style);

        // From the bottom to the front: each chord is a frame that the threads go through.
        std::vector<Point> corners;
        for (std::size_t c = 0; c < chords.size() && chords[c].start <= time; ++c)
        {
            if (chords[c].start < first)
                continue;
            auto heights = chords[c].heights;
            std::sort (heights.begin(), heights.end());
            corners.clear();
            for (const float h : heights)
                corners.push_back (place (chords[c].start, h));
            const float light = lightOf (chords[c].start);
            const auto colour = chordColour (tuning, chords[c], style.palette);
            canvas.fill (corners, colour * (0.18f * frames * light));
            canvas.polyline (corners, f.px (0.007f * scaleOf (chords[c].start) + 0.001f), colour * (frames * light), corners.size() > 2);
        }

        forEachStrand (track, style, first, time, time, 0.12, [&] (const Strand& s)
        {
            const Point a = place (s.from, s.fromHeight), b = place (s.to, s.toHeight);
            const float length = std::hypot (b.x - a.x, b.y - a.y);
            if (length < 1.0e-3f)
                return;
            const Point side { (a.y - b.y) / length, (b.x - a.x) / length };
            const float wide = f.px (thickness) * scaleOf (s.from) + 0.35f, wider = f.px (thickness) * scaleOf (s.to) + 0.35f;
            ribbon (canvas, a, b, { side.x * wide, side.y * wide }, { side.x * wider, side.y * wider }, s.colour * (0.95f * lightOf (0.5 * (s.from + s.to))));
        });

        const auto voices = voicesAt (track, passage, style.palette);
        if (voices.empty())
            return;
        std::vector<float> chroma (static_cast<std::size_t> (tuning.divisions()));
        track.chroma (time, chroma);
        corners.clear();
        for (const auto& v : voices)
            corners.push_back (place (time, v.height));
        const auto& chord = chords[static_cast<std::size_t> (passage.chord)];
        const float sounding = 0.4f + 0.6f * std::min (1.0f, 4.0f * track.at (time).level);
        canvas.polyline (corners, f.px (0.009f), chordColour (tuning, chord, style.palette) * (0.7f * sounding), corners.size() > 2);
        const bool flats = prefersFlats (tuning, chord);
        for (std::size_t i = 0; i < voices.size(); ++i)
        {
            const auto& v = voices[i];
            const float heard = std::min (1.0f, chroma[static_cast<std::size_t> (v.step)] * std::sqrt (gainOf (style.reaction)));
            canvas.disc (corners[i], f.px (0.022f + 0.014f * heard), v.colour);
            canvas.glow (corners[i], f.px (0.07f + 0.10f * heard), v.colour * (0.15f + 0.4f * heard));
            if (style.names)
                write (canvas, stepName (tuning, v.step, flats), f.polar (v.height / period, 0.90f), f.px (0.058f), v.colour * (0.9f * std::max (0.0f, 2.0f * passage.progress - 1.0f)));
        }
        if (style.names)
            writeChordName (canvas, f, tuning, chord, Colour { 0.8f, 0.8f, 0.85f } * std::max (0.0f, 2.0f * passage.progress - 1.0f));
    }

    Colour gradient (std::span<const Colour> stops, float position)
    {
        // There and back, so that the palette is cyclic without a seam.
        const float p = (1.0f - std::abs (2.0f * fraction (position) - 1.0f)) * static_cast<float> (stops.size() - 1);
        const auto i = std::min (static_cast<std::size_t> (p), stops.size() - 2);
        return mix (stops[i], stops[i + 1], p - static_cast<float> (i));
    }
} // namespace

const char* paletteName (Palette p) noexcept
{
    switch (p)
    {
        case Palette::notes: return tr ("Une couleur par note");
        case Palette::ember: return tr ("Braise");
        case Palette::ocean: return tr ("Océan");
        case Palette::neon:  return tr ("Néon");
        case Palette::ink:   return tr ("Noir et blanc");
        case Palette::count: break;
    }
    return "";
}

Colour paletteColour (Palette p, float position) noexcept
{
    static constexpr std::array<Colour, 4> ember { { { 0.55f, 0.06f, 0.10f }, { 0.95f, 0.25f, 0.08f }, { 1.0f, 0.60f, 0.15f }, { 1.0f, 0.90f, 0.60f } } };
    static constexpr std::array<Colour, 4> ocean { { { 0.08f, 0.16f, 0.60f }, { 0.05f, 0.45f, 0.85f }, { 0.10f, 0.80f, 0.80f }, { 0.75f, 1.0f, 0.90f } } };
    static constexpr std::array<Colour, 4> neon { { { 0.10f, 0.95f, 0.95f }, { 0.25f, 0.35f, 1.0f }, { 0.75f, 0.15f, 1.0f }, { 1.0f, 0.15f, 0.60f } } };
    static constexpr std::array<Colour, 2> ink { { { 0.45f, 0.46f, 0.50f }, { 1.0f, 0.98f, 0.94f } } };
    switch (p)
    {
        case Palette::ember: return gradient (ember, position);
        case Palette::ocean: return gradient (ocean, position);
        case Palette::neon:  return gradient (neon, position);
        case Palette::ink:   return gradient (ink, position);
        case Palette::notes:
        case Palette::count: break;
    }
    return fromHsv (position, 0.72f, 1.0f);
}

const char* familyName (Family f) noexcept
{
    switch (f)
    {
        case Family::spectrum: return tr ("Spectre");
        case Family::particles: return tr ("Particules");
        case Family::chords:   return tr ("Accords");
        case Family::voices:   return tr ("Voix");
        case Family::tuning:   return tr ("Tempérament");
        case Family::count:    break;
    }
    return "";
}

const std::vector<Motif>& allMotifs()
{
    static const std::vector<Motif> list {
        { "halo", Family::spectrum, "Halo", "Le spectre autour d'un cercle, son passé s'éloigne en ondes.", drawHalo, false, {
            { "radius", "Rayon", "Taille du cercle", 0.2f, 0.6f, 0.42f },
            { "echoes", "Ondes", "Nombre d'ondes qui s'éloignent", 0.0f, 16.0f, 9.0f, true },
            { "rays", "Rayons", "Longueur des rayons vers le centre", 0.0f, 0.5f, 0.2f },
            { "symmetry", "Symétrie", "Nombre de fois où le spectre se répète autour du cercle", 1.0f, 8.0f, 1.0f, true } } },
        { "spiral", Family::spectrum, "Spirale des octaves", "Un tour par octave : les notes et leurs octaves s'alignent sur un même rayon.", drawSpiral, false, {
            { "width", "Épaisseur", "Largeur du ruban là où ça sonne", 0.015f, 0.14f, 0.055f },
            { "echoes", "Échos", "Nombre de rubans passés", 0.0f, 8.0f, 5.0f, true },
            { "spokes", "Rayons", "Lumière des rayons des notes", 0.0f, 3.0f, 1.0f } } },
        { "relief", Family::spectrum, "Relief", "Les dernières secondes du spectre en chaîne de montagnes.", drawRelief, false, {
            { "lines", "Lignes", "Nombre de lignes, donc durée visible", 15.0f, 80.0f, 46.0f, true },
            { "height", "Hauteur", "Hauteur des montagnes", 0.15f, 1.1f, 0.55f },
            { "perspective", "Perspective", "Rétrécissement vers le fond", 0.0f, 0.85f, 0.45f } } },
        { "tunnel", Family::spectrum, "Tunnel", "Le spectre en kaléidoscope sur les parois, le passé au fond.", drawTunnel, false, {
            { "sectors", "Facettes", "Nombre de répétitions du spectre autour du tunnel", 1.0f, 16.0f, 6.0f, true },
            { "rings", "Anneaux", "Nombre d'anneaux le long du tunnel", 0.0f, 6.0f, 2.0f, true },
            { "twist", "Torsion", "Enroulement des parois (dépend aussi du mouvement)", -0.3f, 0.3f, 0.03f },
            { "opening", "Fond", "Taille du trou noir au fond", 0.04f, 0.45f, 0.1f } } },
        { "chladni", Family::spectrum, "Plaque de Chladni", "Le sable sur une plaque qui vibre : chaque zone du spectre excite un mode.", drawChladni, false, {
            { "size", "Taille", "Taille de la plaque : petite, le dessin se répète", 0.35f, 1.8f, 0.98f },
            { "thickness", "Sable", "Largeur des lignes de sable", 0.006f, 0.08f, 0.022f },
            { "areas", "Zones", "Lumière des zones qui vibrent", 0.0f, 0.8f, 0.28f } } },
        { "bloom", Family::spectrum, "Éclosion", "Chaque attaque ouvre une fleur aux couleurs des notes jouées.", drawBloom, false, {
            { "petals", "Pétales", "Nombre de pétales de la première fleur", 3.0f, 12.0f, 5.0f, true },
            { "roundness", "Rondeur", "Forme des pétales, de pointue à ronde", -0.6f, 1.2f, 0.7f },
            { "duration", "Durée", "Temps que met une fleur à s'éteindre", 0.4f, 2.0f, 1.0f },
            { "size", "Taille", "Taille des fleurs", 0.5f, 1.6f, 1.0f } } },
        // These only follow the frequencies, whatever the notes are (SpectrumMotifs.cpp, ParticleMotifs.cpp).
        { "bars", Family::spectrum, "Égaliseur", "Une barre par bande de fréquences, des graves aux aigus, avec ses crêtes et son reflet.", drawBars, false, {
            { "density", "Barres", "Finesse du découpage en fréquences", 8.0f, 40.0f, 18.0f },
            { "width", "Largeur", "Largeur des barres dans leur case", 0.2f, 1.0f, 0.68f },
            { "reflection", "Reflet", "Lumière du reflet", 0.0f, 0.8f, 0.24f },
            { "peaks", "Crêtes", "Traits qui retiennent le niveau le plus haut", 0.0f, 1.0f, 1.0f, true, { "Cachées", "Visibles" } } } },
        { "sparks", Family::spectrum, "Étincelles", "Chaque fréquence projette ses étincelles, chaque attaque fait éclater un feu d'artifice.", drawSparks, false, {
            { "columns", "Jets", "Nombre de jets de la fontaine", 16.0f, 110.0f, 56.0f, true },
            { "height", "Hauteur", "Hauteur des jets", 0.5f, 1.4f, 1.0f },
            { "rays", "Feux", "Nombre d'éclats par feu d'artifice", 0.0f, 240.0f, 90.0f, true },
            { "thickness", "Épaisseur", "Épaisseur des étincelles", 0.4f, 2.5f, 1.0f } } },
        { "lava", Family::spectrum, "Lave", "Une goutte par zone du spectre : elle gonfle avec le son et se fond dans ses voisines.", drawLava, false, {
            { "drops", "Gouttes", "Nombre de gouttes, donc de zones du spectre", 4.0f, 28.0f, 14.0f, true },
            { "size", "Taille", "Taille des gouttes", 0.5f, 1.7f, 1.0f },
            { "shine", "Reflets", "Brillance de la surface", 0.0f, 0.8f, 0.16f },
            { "aura", "Aura", "Lumière autour des gouttes", 0.0f, 0.6f, 0.16f } } },
        { "planet", Family::spectrum, "Planète 3D", "Une boule dont chaque région se soulève avec sa fréquence.", drawPlanet, false, {
            { "size", "Taille", "Rayon de la planète", 0.3f, 0.7f, 0.52f },
            { "relief", "Relief", "Hauteur des montagnes", 0.05f, 0.8f, 0.34f },
            { "regions", "Régions", "Finesse du découpage en régions", 0.4f, 2.5f, 1.0f },
            { "facets", "Facettes", "Nombre de facettes : peu, la planète devient un cristal", 12.0f, 192.0f, 144.0f, true } } },
        { "city", Family::spectrum, "Ville 3D", "Des tours qui montent avec le spectre : les graves au centre, les aigus en périphérie.", drawCity, false, {
            { "streets", "Tours", "Nombre de tours sur un côté", 7.0f, 31.0f, 19.0f, true },
            { "height", "Hauteur", "Hauteur des tours", 0.3f, 1.7f, 0.95f },
            { "width", "Largeur", "Largeur des tours dans leur case", 0.15f, 0.5f, 0.38f },
            { "tilt", "Vue", "De la rue (à gauche) au ciel (à droite)", 0.2f, 1.4f, 0.6f } } },
        { "knot", Family::spectrum, "Nœud 3D", "Un tube noué sur lui-même, qui gonfle là où sa fréquence sonne.", drawKnot, false, {
            { "loops", "Nœud", "Nombre de lobes du nœud", 0.0f, 3.0f, 0.0f, true, { "3 lobes", "5 lobes", "7 lobes", "9 lobes" } },
            { "thickness", "Épaisseur", "Épaisseur du tube au repos", 0.015f, 0.11f, 0.05f },
            { "swelling", "Gonflement", "Épaisseur ajoutée par le son", 0.02f, 0.26f, 0.125f } } },
        { "galaxy", Family::particles, "Galaxie 3D", "Des milliers d'étoiles : les graves au cœur, les aigus au bord, une onde à chaque attaque.", drawGalaxy, false, {
            { "arms", "Bras", "Nombre de bras", 1.0f, 7.0f, 2.0f, true },
            { "winding", "Enroulement", "Enroulement des bras", 0.0f, 1.2f, 0.42f },
            { "stars", "Étoiles", "Nombre d'étoiles", 1000.0f, 10000.0f, 5200.0f, true },
            { "tilt", "Vue", "De profil (à gauche) à dessus (à droite)", 0.1f, 1.5f, 0.62f } } },
        { "attractor", Family::particles, "Attracteur 3D", "Des particules emportées par un courant chaotique, écartées par le son de leur fréquence.", drawAttractor, false, {
            { "particles", "Particules", "Nombre de particules", 1500.0f, 13000.0f, 6500.0f, true },
            { "size", "Taille", "Taille des particules", 0.4f, 2.5f, 1.0f },
            { "spread", "Dispersion", "Écart des particules quand leur fréquence sonne", 0.0f, 0.7f, 0.16f },
            { "tilt", "Vue", "De profil (à gauche) à dessus (à droite)", 0.0f, 1.5f, 0.62f } } },
        { "tornado", Family::particles, "Tornade 3D", "Un entonnoir de particules : les graves au sol, les aigus au sommet, élargi là où ça sonne.", drawTornado, false, {
            { "particles", "Particules", "Nombre de particules", 1500.0f, 13000.0f, 6000.0f, true },
            { "width", "Largeur", "Largeur de l'entonnoir en haut", 0.15f, 0.9f, 0.5f },
            { "twist", "Torsion", "Enroulement des particules", 0.0f, 1.6f, 0.45f },
            { "sway", "Balancement", "Inclinaison du tourbillon", 0.0f, 0.4f, 0.13f } } },
        { "ripples", Family::particles, "Océan 3D", "Une nappe de particules : le son tombe au centre et s'éloigne en vagues.", drawRipples, false, {
            { "points", "Finesse", "Nombre de points sur un côté de la nappe", 40.0f, 150.0f, 104.0f, true },
            { "height", "Hauteur", "Hauteur des vagues", 0.1f, 0.9f, 0.42f },
            { "delay", "Lenteur", "Secondes que met une vague à atteindre le bord", 0.4f, 4.0f, 1.5f },
            { "tilt", "Vue", "De profil (à gauche) à dessus (à droite)", 0.15f, 1.4f, 0.55f } } },
        { "hyperspace", Family::particles, "Hyperespace 3D", "Des étoiles foncent vers l'écran et s'étirent quand leur fréquence sonne.", drawHyperspace, false, {
            { "particles", "Étoiles", "Nombre d'étoiles", 500.0f, 6000.0f, 2600.0f, true },
            { "trail", "Traînées", "Étirement des étoiles quand leur fréquence sonne", 0.0f, 0.6f, 0.2f },
            { "thickness", "Épaisseur", "Épaisseur des étoiles", 0.4f, 2.5f, 1.0f },
            { "roll", "Rotation", "Vitesse à laquelle tout tourne", -0.25f, 0.25f, 0.03f } } },
        { "morph", Family::particles, "Métamorphose 3D", "Un nuage de particules passe de la sphère au tore, au cube et à la double hélice, soulevé par le spectre.", drawMorph, false, {
            { "shape", "Forme", "Garder une forme, ou les enchaîner", 0.0f, 4.0f, 0.0f, true, { "Enchaînées", "Sphère", "Tore", "Cube", "Double hélice" } },
            { "particles", "Particules", "Nombre de particules", 1500.0f, 13000.0f, 6400.0f, true },
            { "size", "Taille", "Taille des particules", 0.4f, 2.5f, 1.0f },
            { "spread", "Dispersion", "Écart des particules quand leur fréquence sonne", 0.0f, 1.2f, 0.4f } } },
        { "supernova", Family::particles, "Supernova 3D", "Chaque attaque fait exploser une étoile, chaque fréquence y lance ses éclats.", drawSupernova, false, {
            { "particles", "Éclats", "Nombre d'éclats par explosion", 300.0f, 3500.0f, 1700.0f, true },
            { "reach", "Portée", "Distance que parcourent les éclats", 0.4f, 1.7f, 1.0f },
            { "duration", "Durée", "Temps que met une explosion à s'éteindre", 0.8f, 4.0f, 2.2f },
            { "core", "Étoile", "Taille de l'étoile au centre", 0.0f, 2.5f, 1.0f } } },
        // These read the notes, the chords or the tuning.
        { "chords", Family::chords, "Polygones d'accords", "Chaque accord relie ses notes sur le cercle des quintes ; les accords précédents s'enfoncent derrière lui.", drawChordPolygons, true, {
            { "circle", "Cercle", "Ordre des notes sur le cercle", 0.0f, 1.0f, 0.0f, true, { "Quintes", "Chromatique" } },
            { "echoes", "Passé", "Nombre d'accords passés encore visibles", 0.0f, 6.0f, 3.0f, true },
            { "filling", "Remplissage", "Lumière à l'intérieur des accords", 0.0f, 0.7f, 0.2f },
            { "thickness", "Épaisseur", "Épaisseur des côtés", 0.004f, 0.035f, 0.014f } } },
        { "tonnetz", Family::chords, "Tonnetz", "Le réseau des quintes et des tierces : les accords allument leurs triangles.", drawTonnetz, false, {
            { "cell", "Maille", "Distance entre deux notes", 0.16f, 0.65f, 0.34f },
            { "nodes", "Notes", "Taille des notes", 0.3f, 2.5f, 1.0f },
            { "triangles", "Triangles", "Lumière des accords", 0.1f, 1.0f, 0.38f } } },
        { "rosette", Family::chords, "Rosace", "Une roue par note : un accord consonant dessine une figure nette, un accord tendu la brouille.", drawRosette, false, {
            { "size", "Taille", "Taille de la figure", 0.35f, 1.1f, 0.72f },
            { "turns", "Tours", "Nombre de tours de roue dessinés", 2.0f, 24.0f, 12.0f, true },
            { "trails", "Échos", "Nombre de figures superposées", 1.0f, 6.0f, 3.0f, true },
            { "thickness", "Épaisseur", "Épaisseur du trait", 0.4f, 3.0f, 1.0f } } },
        { "fractal", Family::chords, "Fractale d'accord", "L'accord, puis le même accord transposé sur chacune de ses notes, et ainsi de suite.", drawFractal, true, {
            { "levels", "Niveaux", "Nombre de copies emboîtées (moins pour les accords riches)", 1.0f, 5.0f, 5.0f, true },
            { "proportion", "Proportion", "Taille d'une copie par rapport à son modèle", 0.6f, 1.35f, 1.0f },
            { "thickness", "Épaisseur", "Épaisseur du trait", 0.004f, 0.03f, 0.013f },
            { "filling", "Remplissage", "Lumière à l'intérieur des accords", 0.0f, 4.0f, 1.0f } } },
        { "voices", Family::voices, "Lignes des voix", "Le temps défile : chaque voix est une ligne qui va d'un accord au suivant par le plus court chemin.", drawVoiceLines, true, {
            { "height", "Hauteur", "Écart entre les notes", 0.5f, 2.4f, 1.15f },
            { "cursor", "Présent", "Place de l'instant présent, de gauche à droite", 0.15f, 0.95f, 0.62f },
            { "thickness", "Épaisseur", "Épaisseur des voix", 0.002f, 0.025f, 0.0075f },
            { "staff", "Portée", "Lumière des lignes de notes", 0.0f, 0.3f, 0.07f } } },
        { "glides", Family::voices, "Glissements", "Sur le cercle des hauteurs, chaque note glisse vers sa place dans l'accord suivant ; la traînée montre le chemin fait.", drawVoiceGlides, true, {
            { "trail", "Traînée", "Largeur du chemin parcouru", 0.0f, 0.08f, 0.022f },
            { "filling", "Remplissage", "Lumière à l'intérieur de l'accord", 0.0f, 0.7f, 0.2f },
            { "thickness", "Épaisseur", "Épaisseur des côtés", 0.004f, 0.035f, 0.012f } } },
        { "braid", Family::voices, "Tresse", "Les voix en fils tendus d'accord en accord, le passé au fond.", drawVoiceBraid, true, {
            { "depth", "Profondeur", "Vitesse à laquelle le passé s'éloigne", 0.3f, 2.5f, 1.0f },
            { "thickness", "Épaisseur", "Épaisseur des fils", 0.003f, 0.035f, 0.011f },
            { "frames", "Cadres", "Lumière des accords que traversent les fils", 0.0f, 1.2f, 0.5f } } },
        { "stars", Family::tuning, "Étoiles d'intervalles", "Chaque intervalle entendu, répété jusqu'à se refermer : l'étoile dépend du nombre de notes dans l'octave.", drawStars, false, {
            { "echoes", "Échos", "Nombre d'étoiles passées", 0.0f, 6.0f, 3.0f, true },
            { "most", "Notes", "Nombre de notes prises en compte", 2.0f, 10.0f, 6.0f, true },
            { "thickness", "Épaisseur", "Épaisseur du trait", 0.4f, 3.0f, 1.0f } } },
        { "mosaic", Family::tuning, "Mosaïque", "Une rosace de losanges : une tuile pour chaque paire de notes du tempérament, un anneau par taille d'intervalle.", drawMosaic, false, {
            { "size", "Taille", "Taille de la rosace", 0.4f, 1.9f, 0.94f },
            { "filling", "Remplissage", "Lumière des tuiles", 0.2f, 2.5f, 1.0f },
            { "edges", "Contours", "Lumière des contours", 0.0f, 4.0f, 1.0f } } },
        { "quasicrystal", Family::tuning, "Quasi-cristal", "Une onde par note du tempérament, dans sa direction sur l'octave : un ordre qui ne se répète jamais, attiré par les notes jouées.", drawQuasicrystal, false, {
            { "scale", "Densité", "Nombre d'ondes dans l'image", 1.5f, 11.0f, 4.6f },
            { "sharpness", "Finesse", "Finesse des lignes", 4.0f, 45.0f, 14.0f },
            { "outlines", "Lignes", "Lumière des lignes autour des îlots", 0.0f, 0.9f, 0.3f } } },
        { "torus", Family::tuning, "Tore", "Les notes du tempérament sur un anneau où quintes et tierces se touchent ; les accords y allument leurs triangles.", drawTorus, false, {
            { "thickness", "Épaisseur", "Épaisseur de l'anneau", 0.12f, 0.55f, 0.36f },
            { "angle", "Vue", "Inclinaison de l'anneau", 0.1f, 1.6f, 0.95f },
            { "mesh", "Maillage", "Lumière de la surface", 0.0f, 4.0f, 1.0f } } },
    };
    return list;
}

const Motif* findMotif (std::string_view id)
{
    for (const auto& m : allMotifs())
        if (id == m.id)
            return &m;
    return nullptr;
}

void drawFrame (Canvas& canvas, const Motif& motif, const FeatureTrack& track, double time, const Style& style)
{
    auto complete = style;
    complete.own = completed (motif.parameters, style.own);
    canvas.clear ({ 0.012f, 0.013f, 0.020f });
    motif.draw (canvas, track, time, complete);
    canvas.finish (style.halo);
    applyEffects (canvas, track, time, style.effects);
}

} // namespace mbox::video
