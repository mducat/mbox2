#include "mbox/video/Motifs.h"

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
        const Frame f (canvas);
        const auto now = track.at (time);
        const float gain = gainOf (style.reaction);
        const float turn = turnsAt (time, 0.04 * style.speed);
        const float base = 0.42f + 0.05f * gain * now.bass;

        constexpr int kPoints = 240;
        std::array<Point, kPoints> shape;
        Bands bands;
        constexpr int kTrails = 9;
        for (int k = kTrails; k >= 0; --k)
        {
            const float age = static_cast<float> (k) / kTrails;
            track.bands (time - 0.07 * k, bands);
            const float level = track.at (time - 0.07 * k).level;
            if (k > 0 && level <= 0.01f)
                continue;
            for (int i = 0; i < kPoints; ++i)
            {
                // Mirrored: the bass at the bottom, the treble meets at the top.
                const float a = static_cast<float> (i) / kPoints;
                const float across = 1.0f - std::abs (2.0f * a - 1.0f);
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
            const float across = 1.0f - std::abs (2.0f * a - 1.0f);
            const float v = bandAt (bands, 0.06f + 0.8f * (1.0f - across));
            const float length = v * v * 0.2f * gain;
            canvas.line (f.polar (a + 0.5f + turn, base - 0.015f), f.polar (a + 0.5f + turn, base - 0.015f - length),
                         f.px (0.006f), paletteColour (style.palette, across * 0.8f) * (0.25f + 0.75f * v));
        }
        canvas.glow (f.centre, f.px (base * (0.7f + 0.6f * now.onset)), paletteColour (style.palette, turn) * (0.10f + 0.35f * now.onset));
    }

    // -- Spiral: one turn per octave, so that octaves line up --------------------------
    void drawSpiral (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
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
                         paletteColour (style.palette, at) * (0.05f + 0.35f * v * v));
        }

        Bands bands;
        constexpr int kSteps = FeatureTrack::kBands * 4;
        constexpr int kEchoes = 5;
        for (int e = kEchoes; e >= 0; --e)
        {
            track.bands (time - 0.09 * e, bands);
            const float fade = e == 0 ? 1.0f : 0.22f * (1.0f - static_cast<float> (e) / (kEchoes + 1));
            const float spread = 1.0f + 0.025f * static_cast<float> (e);
            Point previousIn {}, previousOut {};
            for (int i = 0; i <= kSteps - 4; ++i)
            {
                const float octave = static_cast<float> (i) / (4.0f * FeatureTrack::kBandsPerOctave);
                const float v = bandAt (bands, static_cast<float> (i) / (4.0f * (FeatureTrack::kBands - 1)));
                const float peak = v * v * v;
                const float radius = (kFirst + kPitch * octave) * breathe * spread + (e == 0 ? 0.0f : 0.02f * peak);
                // A ribbon as wide as the level: its pieces share their edges, so no seam shows.
                const float half = 0.5f * (e == 0 ? 0.003f + 0.055f * gain * peak : 0.03f * gain * peak);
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
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const auto order = circleOrder (tuning);
        const std::size_t n = order.size();
        std::vector<float> place (n), chroma (n); // place: on the circle, by step
        for (std::size_t i = 0; i < n; ++i)
            place[static_cast<std::size_t> (order[i])] = static_cast<float> (i) / static_cast<float> (n);
        track.chroma (time, chroma);

        constexpr float kRadius = 0.76f;
        constexpr int kPast = 3;
        const auto& chords = track.chords();
        const int current = chordAt (track, time);
        const HeldChord* held = current >= 0 ? &chords[static_cast<std::size_t> (current)] : nullptr;
        const bool flats = held != nullptr && prefersFlats (tuning, *held);
        const float arrived = held != nullptr ? eased ((time - held->start) / changeTime (style)) : 0.0f;
        const float sounding = std::min (1.0f, 4.0f * track.at (time).level);

        canvas.ring (f.centre, f.px (kRadius), f.px (0.003f), paletteColour (style.palette, 0.6f) * 0.2f);
        std::vector<Point> corners;
        for (int k = std::min (kPast, current); k >= 0; --k)
        {
            const auto& chord = chords[static_cast<std::size_t> (current - k)];
            // Each change of chord pushes the previous ones one step deeper.
            const float depth = k == 0 ? 0.0f : static_cast<float> (k - 1) + arrived;
            const float radius = kRadius * std::pow (0.62f, depth);
            const float light = k == 0 ? arrived * (0.45f + 0.55f * sounding) : std::pow (0.42f, depth) * (k == kPast ? 1.0f - arrived : 1.0f);

            auto steps = chord.steps;
            std::sort (steps.begin(), steps.end(), [&] (int a, int b) { return place[static_cast<std::size_t> (a)] < place[static_cast<std::size_t> (b)]; });
            corners.clear();
            for (const int s : steps)
                corners.push_back (f.polar (place[static_cast<std::size_t> (s)], radius));

            canvas.fill (corners, chordColour (tuning, chord, style.palette) * (0.20f * light));
            const std::size_t sides = corners.size() > 2 ? corners.size() : corners.size() - 1;
            for (std::size_t i = 0; i < sides; ++i)
            {
                const std::size_t j = (i + 1) % corners.size();
                const Point a = corners[i], b = corners[j];
                const float drawn = k == 0 ? arrived : 1.0f; // a new side runs from one note to the next
                const auto colour = vivid (paletteColour (style.palette, positionOf (tuning, steps[i])) + paletteColour (style.palette, positionOf (tuning, steps[j])));
                canvas.line (a, { a.x + drawn * (b.x - a.x), a.y + drawn * (b.y - a.y) }, f.px (0.014f / (1.0f + depth)), colour * (0.9f * light));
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
        const Frame f (canvas);
        const auto now = track.at (time);
        const auto& tuning = track.getTuning();
        const auto n = static_cast<std::size_t> (tuning.divisions());
        const float gain = gainOf (style.reaction);

        std::vector<float> chroma (n), bass (n);
        constexpr int kLayers = 3;
        for (int layer = kLayers - 1; layer >= 0; --layer)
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
            const float size = (0.72f + 0.20f * gain * track.at (past).level) * presence / std::pow (std::max (total, 0.5f), 0.85f);

            // Enough turns to show whether the figure closes: a consonance does, a dissonance fills the disc.
            constexpr int kTurns = 12, kPerTurn = 220;
            std::array<Point, 45> piece;
            const int count = kTurns * kPerTurn;
            const float thickness = f.px (layer == 0 ? 0.0045f : 0.003f);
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
                    piece[i] = { f.centre.x + f.px (size) * x, f.centre.y + f.px (size) * y };
                }
                const float along = static_cast<float> (start) / static_cast<float> (count);
                const auto own = style.palette == Palette::notes ? vivid (tint) : paletteColour (style.palette, along);
                const float ends = std::min (1.0f, 8.0f * std::min (along, 1.0f - along) + 0.1f);
                canvas.polyline (piece, thickness, mix (own, vivid (mix (own, paletteColour (style.palette, along), 0.5f)), 0.6f) * (light * ends));
            }
        }
        canvas.glow (f.centre, f.px (0.9f), paletteColour (style.palette, 0.55f) * (0.03f + 0.12f * now.onset));
    }

    // -- Chladni: sand gathering on the still lines of a vibrating plate --------------------
    void drawChladni (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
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

        const float side = 0.98f * f.unit;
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
        const float sharpness = 1.0f / (0.022f + 0.03f * now.onset);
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
                const float area = 0.28f * vignette * brightness * std::min (1.0f, z);
                out[x * 3] += lineColour.r * line + areaColour.r * area;
                out[x * 3 + 1] += lineColour.g * line + areaColour.g * area;
                out[x * 3 + 2] += lineColour.b * line + areaColour.b * area;
            }
        }
    }

    // -- Relief: the last seconds of the spectrum as a mountain range ----------------------------
    void drawRelief (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const int w = canvas.width(), h = canvas.height();
        constexpr int kLines = 46;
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
        for (int k = 0; k < kLines; ++k)
        {
            const float depth = (static_cast<float> (k) + glide) / kLines; // 0 = front
            track.bands ((newest - k) * spacing, bands);
            const float scale = 1.0f - 0.45f * depth;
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
                    y -= v * v * v * window * 0.55f * gain * f.unit * scale;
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
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const auto now = track.at (time);
        const float turn = turnsAt (time, 0.03 * style.speed);
        const double pace = 0.10 + 0.25 * (1.0 - style.speed);

        // Spectra by age, once: the pixels then only look up a table.
        constexpr int kAges = 320;
        constexpr int kSectors = 6; // the spectrum, mirrored, this many times around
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
            const float rib = 0.65f + 0.35f * std::cos (kTurn * (depth * 2.0f + static_cast<float> (std::fmod (time / pace * 2.0, 1.0))));
            colours[static_cast<std::size_t> (i)] = paletteColour (style.palette, depth * 0.09f + turn) * (rib * std::exp (-0.24f * depth) * 1.25f);
        }

        const float mouth = 0.10f + 0.03f * gain * now.bass;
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
                const float angle = std::atan2 (dx, -dy) / kTurn + turn + 0.03f * depth * style.speed;
                const float sector = fraction (angle * kSectors);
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
        const Frame f (canvas);
        const auto now = track.at (time);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const int n = tuning.divisions();
        const int fifth = tuning.stepsFromRatio (1.5), third = tuning.stepsFromRatio (1.25);
        std::vector<float> chroma (static_cast<std::size_t> (n));
        track.chroma (time, chroma);

        const float cell = 0.34f;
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
                        canvas.fill (triangle, vivid (colourOf (sa) + colourOf (sb) + colourOf (third_)) * (light * light * (0.38f + 0.2f * gain * now.onset)));
                    }

                const Colour quiet = paletteColour (style.palette, 0.6f) * 0.07f;
                for (const auto& [to, s, l] : { std::tuple { b, sb, lb }, std::tuple { c, sc, lc }, std::tuple { d, sd, ld } })
                    canvas.line (a, to, f.px (0.003f + 0.010f * la * l), quiet + mix (colourOf (sa), colourOf (s), 0.5f) * (0.8f * la * l));

                canvas.disc (a, f.px (0.014f + 0.032f * la * std::sqrt (gain)), colourOf (sa) * (0.18f + 0.85f * la));
                if (la > 0.05f)
                    canvas.glow (a, f.px (0.17f), colourOf (sa) * (la * (0.12f + 0.3f * now.onset)));
            }
        }
    }

    // -- Bloom: every attack opens a flower of the notes heard at that moment ----------------------------------
    void drawBloom (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
        const Frame f (canvas);
        const float gain = gainOf (style.reaction);
        const auto& tuning = track.getTuning();
        const auto n = static_cast<std::size_t> (tuning.divisions());
        const double life = 3.6 - 2.0 * style.speed;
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
                const int petals = 5 + 2 * (rank % 4);
                const float radius = 1.05f * reach * (0.55f + 0.45f * v) * (1.0f - 0.10f * static_cast<float> (rank % 4));
                std::array<Point, 200> outline;
                for (std::size_t i = 0; i < outline.size(); ++i)
                {
                    const float a = static_cast<float> (i) / static_cast<float> (outline.size());
                    const float petal = std::abs (std::cos (0.5f * kTurn * a * static_cast<float> (petals)));
                    outline[i] = f.polar (a + tilt + at, radius * (0.42f + 0.58f * std::pow (petal, 0.7f)));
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

        constexpr int kEchoes = 3;
        for (int e = kEchoes; e >= 0; --e)
        {
            const auto notes = soundingNotes (track, time - 0.22 * e, 6);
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
                                 f.px (0.0035f + 0.009f * own), colour * (fade * w * (0.30f * thin + 0.25f * now.onset * thin + 0.7f * own)));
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
        const float scale = f.px (0.94f * (1.0f + 0.015f * gain * now.bass)) * std::sin (0.5f * kTurn / static_cast<float> (n));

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
                canvas.fill (tile, colour * (0.025f + 0.10f * std::max (la, lb) * (0.4f + now.level) + (0.65f + 0.3f * gain * now.onset) * both * both));
                canvas.line (p0, p1, thickness, colour * (0.10f + 0.6f * both));
                canvas.line (p1, p2, thickness, colour * (0.10f + 0.6f * both));
            }
        }
    }

    // -- Quasicrystal: one plane wave per note of the tuning, in its direction on the octave ----------------
    void drawQuasicrystal (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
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
        const float density = kTurn * 4.6f / (1.0f + 0.06f * gain * now.bass);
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
                const float edge = (v - 0.18f) * 14.0f;
                const float light = brightness * (1.0f - 0.65f * (px * px + py * py) / corner) * (island + 0.30f / (1.0f + edge * edge));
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
        const float tilt = 0.95f + 0.25f * std::sin (kTurn * turnsAt (time, 0.03 * style.speed));
        const float tube = 0.36f * (1.0f + 0.08f * gain * now.bass);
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
                canvas.line (previous.p, next.p, f.px (0.0025f), wall * (0.03f + 0.16f * depth * depth));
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
        float ratio, thickness;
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
            canvas.fill (points, colour * ((level == 0 ? 0.10f : 0.16f) * light));
            canvas.polyline (points, thickness * std::pow (0.6f, static_cast<float> (level)), colour * light, points.size() > 2);
            if (level + 1 < depth)
                for (std::size_t i = 0; i < corners.size(); ++i)
                    draw (points[i], radius * ratio, transposed + corners[i].at - root, level + 1,
                          level == 0 ? light * (0.45f + 0.55f * corners[i].glow) : light * 0.62f, level == 0 ? corners[i].colour : colour);
        }
    };

    void drawFractal (Canvas& canvas, const FeatureTrack& track, double time, const Style& style)
    {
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
            const int depth = count <= 3 ? 5 : count == 4 ? 4 : 3;
            const float ratio = count <= 2 ? 0.5f : count == 3 ? 0.44f : count == 4 ? 0.37f : 0.33f;
            Fractal fractal { canvas, {}, positionOf (tuning, chord.root), ratio, f.px (0.013f), {}, depth };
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
        case Palette::notes: return "Une couleur par note";
        case Palette::ember: return "Braise";
        case Palette::ocean: return "Océan";
        case Palette::neon:  return "Néon";
        case Palette::ink:   return "Noir et blanc";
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

const std::vector<Motif>& allMotifs()
{
    static const std::vector<Motif> list {
        { "halo", "Halo", "Le spectre autour d'un cercle, son passé s'éloigne en ondes.", drawHalo },
        { "spiral", "Spirale des octaves", "Un tour par octave : les notes et leurs octaves s'alignent sur un même rayon.", drawSpiral },
        { "chords", "Polygones d'accords", "Chaque accord relie ses notes sur le cercle des quintes ; les accords précédents s'enfoncent derrière lui.", drawChordPolygons, true },
        { "rosette", "Rosace", "Une roue par note : un accord consonant dessine une figure nette, un accord tendu la brouille.", drawRosette },
        { "chladni", "Plaque de Chladni", "Le sable sur une plaque qui vibre : chaque zone du spectre excite un mode.", drawChladni },
        { "relief", "Relief", "Les dernières secondes du spectre en chaîne de montagnes.", drawRelief },
        { "tunnel", "Tunnel", "Le spectre en kaléidoscope sur les parois, le passé au fond.", drawTunnel },
        { "tonnetz", "Tonnetz", "Le réseau des quintes et des tierces : les accords allument leurs triangles.", drawTonnetz },
        { "bloom", "Éclosion", "Chaque attaque ouvre une fleur aux couleurs des notes jouées.", drawBloom },
        { "stars", "Étoiles d'intervalles", "Chaque intervalle entendu, répété jusqu'à se refermer : l'étoile dépend du nombre de notes dans l'octave.", drawStars },
        { "mosaic", "Mosaïque", "Une rosace de losanges : une tuile pour chaque paire de notes du tempérament, un anneau par taille d'intervalle.", drawMosaic },
        { "quasicrystal", "Quasi-cristal", "Une onde par note du tempérament, dans sa direction sur l'octave : un ordre qui ne se répète jamais, attiré par les notes jouées.", drawQuasicrystal },
        { "torus", "Tore", "Les notes du tempérament sur un anneau où quintes et tierces se touchent ; les accords y allument leurs triangles.", drawTorus },
        { "fractal", "Fractale d'accord", "L'accord, puis le même accord transposé sur chacune de ses notes, et ainsi de suite.", drawFractal, true },
        // These only follow the frequencies, whatever the notes are (SpectrumMotifs.cpp).
        { "bars", "Égaliseur", "Une barre par bande de fréquences, des graves aux aigus, avec ses crêtes et son reflet.", drawBars },
        { "sparks", "Étincelles", "Chaque fréquence projette ses étincelles, chaque attaque fait éclater un feu d'artifice.", drawSparks },
        { "lava", "Lave", "Une goutte par zone du spectre : elle gonfle avec le son et se fond dans ses voisines.", drawLava },
        { "planet", "Planète 3D", "Une boule dont chaque région se soulève avec sa fréquence.", drawPlanet },
        { "city", "Ville 3D", "Des tours qui montent avec le spectre : les graves au centre, les aigus en périphérie.", drawCity },
        { "knot", "Nœud 3D", "Un tube noué sur lui-même, qui gonfle là où sa fréquence sonne.", drawKnot },
        { "galaxy", "Galaxie 3D", "Des milliers d'étoiles : les graves au cœur, les aigus au bord, une onde à chaque attaque.", drawGalaxy },
        { "attractor", "Attracteur 3D", "Des particules emportées par un courant chaotique, écartées par le son de leur fréquence.", drawAttractor },
        { "tornado", "Tornade 3D", "Un entonnoir de particules : les graves au sol, les aigus au sommet, élargi là où ça sonne.", drawTornado },
        { "ripples", "Océan 3D", "Une nappe de particules : le son tombe au centre et s'éloigne en vagues.", drawRipples },
        { "hyperspace", "Hyperespace 3D", "Des étoiles foncent vers l'écran et s'étirent quand leur fréquence sonne.", drawHyperspace },
        { "morph", "Métamorphose 3D", "Un nuage de particules passe de la sphère au tore, au cube et à la double hélice, soulevé par le spectre.", drawMorph },
        { "supernova", "Supernova 3D", "Chaque attaque fait exploser une étoile, chaque fréquence y lance ses éclats.", drawSupernova },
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
    canvas.clear ({ 0.012f, 0.013f, 0.020f });
    motif.draw (canvas, track, time, style);
    canvas.finish (style.halo);
}

} // namespace mbox::video
