#pragma once

#include "mbox/instrument/Fretboard.h"

#include <optional>
#include <vector>

namespace mbox::instrument
{

/** One fingering: a fret per string (lowest string first), -1 = muted. */
struct GuitarVoicing
{
    std::vector<int> frets;

    /** Sounding pitches, lowest string first (muted strings skipped). */
    std::vector<int> pitches (const Fretboard& board) const;

    /** Lowest fretted (non-open) fret, or 0 if everything is open/muted. */
    int lowestFret() const noexcept;
    int highestFret() const noexcept;
    int numSounding() const noexcept;

    friend bool operator== (const GuitarVoicing&, const GuitarVoicing&) = default;
};

/** One finger laid flat over several strings of the same fret. */
struct Barre
{
    int fret = 0;
    int firstString = 0, lastString = 0; // lowest and highest string pressed (0 = lowest string)

    friend bool operator== (const Barre&, const Barre&) = default;
};

/** Which finger presses each string: 1 = index .. 4 = little finger, 0 = open or muted string. */
struct Fingering
{
    std::vector<int> fingers;
    std::optional<Barre> barre; // always the index finger, on the lowest fret
    int fingersUsed = 0;
};

/**
    Fingers for a shape (a fret per string, -1 = muted), or nothing when four
    fingers cannot hold it. Several notes on the lowest fret are taken with a
    barre when there are more notes than fingers, or when they are on
    neighbouring strings; never when an open string rings above the barre
    (the finger would stop it).
*/
std::optional<Fingering> fingerVoicing (const std::vector<int>& frets, int stepsPerOctave = 12);

struct VoicingOptions
{
    int maxSpan = 4;          // fretted span, counted in 12-TET frets (rescaled for N-TET)
    int maxFret = 12;         // highest starting position, in 12-TET frets
    int maxFingers = 4;       // see fingerVoicing: a barre counts as one finger
    int minSounding = 3;      // at least this many strings (capped by the string count)
    bool allowOpenStrings = true;
    bool contiguous = true;   // sounding strings form one block (no muted string in the middle)
    std::size_t maxResults = 48;
};

/**
    Finds playable fingerings of a chord on a fretted instrument.

    pitchClasses: the chord's pitch classes (mod board.stepsPerOctave()); each one must sound.
    bassClass:    if given, the lowest sounding pitch must have this class (root position or slash chord).
    Results are ranked: low positions and open shapes first, then more strings (first of all on four strings), then fewer fingers.
*/
std::vector<GuitarVoicing> findVoicings (const Fretboard& board,
                                         const std::vector<int>& pitchClasses,
                                         std::optional<int> bassClass = std::nullopt,
                                         const VoicingOptions& options = {});

} // namespace mbox::instrument
