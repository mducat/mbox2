#pragma once

#include "mbox/video/Canvas.h"
#include "mbox/video/Effects.h"
#include "mbox/video/FeatureTrack.h"
#include "mbox/video/Parameters.h"

#include <array>
#include <cstddef>
#include <string_view>
#include <vector>

namespace mbox::video
{

enum class Palette
{
    notes, // one hue per note of the tuning
    ember, ocean, neon, ink,
    count
};

const char* paletteName (Palette) noexcept; // UTF-8, French (shown in the UI)

/** What the user can change: the same for every motif, then what this motif adds, then the effects. */
struct Style
{
    Palette palette = Palette::notes;
    float reaction = 0.5f; // 0..1: how strongly the sound deforms the shapes
    float halo = 0.5f;     // 0..1: light around the bright parts
    float speed = 0.5f;    // 0..1: rotations, scrolling and changes of chord (0 = slowest)
    bool names = true;     // notes and chords written, on the motifs that name them

    Values own;            // of the parameters of the motif drawn, in their order
    Values effects;        // of allEffects(), in their order
};

/** The first N parameters of the motif being drawn (drawFrame() has completed them), to unpack into names. */
template <std::size_t N>
std::array<float, N> parameters (const Style& style)
{
    std::array<float, N> values {};
    for (std::size_t i = 0; i < N && i < style.own.size(); ++i)
        values[i] = style.own[i];
    return values;
}

/** Colour at `position` of the palette, cyclic with a period of 1. */
Colour paletteColour (Palette, float position) noexcept;

/** How the motifs are sorted in the library. */
enum class Family { spectrum, particles, chords, voices, tuning, count };

const char* familyName (Family) noexcept; // UTF-8, French

/**
    A way of turning sound into shapes. Drawing is a pure function of the time:
    no state is kept from one frame to the next, trails are read from the past
    of the track. Any frame can therefore be drawn on its own, on any thread
    and at any size (positions follow the smaller side of the canvas).

    To add one: write its draw function in Motifs.cpp and add a line to the
    list there. The UI, the command line tool and the tests follow.
*/
struct Motif
{
    const char* id;          // saved in projects: never change it
    Family family;
    const char* name;        // UTF-8, French
    const char* description; // the same, one sentence
    void (*draw) (Canvas&, const FeatureTrack&, double time, const Style&);
    bool names = false;      // names the notes: Style::names applies
    std::vector<Parameter> parameters = {}; // its own; draw() reads them by their rank (parameters<N>())
};

/** All of them, family by family. */
const std::vector<Motif>& allMotifs();

/** nullptr when there is none by that id. */
const Motif* findMotif (std::string_view id);

/** Clears the canvas, draws a complete frame, finishes it and applies the effects: ready for toBgra() / toNv12(). */
void drawFrame (Canvas&, const Motif&, const FeatureTrack&, double time, const Style&);

} // namespace mbox::video
