#pragma once

#include "mbox/theory/ChordSymbol.h"
#include "mbox/theory/Form.h"
#include "mbox/theory/Meter.h"
#include "mbox/theory/Scale.h"

#include <string>
#include <vector>

namespace mbox::theory
{

/**
    Generator of whole chord grids in a style, to start a piece from a complete
    progression instead of one chord at a time.

      - Jazz:    4-bar cells (ii - V - I, secondary dominants, backdoor...)
                 chained by what they lead to, in an 8-bar phrase, a 12-bar
                 blues, a 16-bar AA' or a 32-bar AABA;
      - Pop:     4-bar loops drawn from the usual motions between the chords of
                 the key, one per section (couplet, refrain, pont);
      - Modal:   the tonic and the chords that hold the characteristic note of
                 the mode, without V7 - I;
      - Baroque: an opening, a sequence (falling fifths, romanesca, lamento...),
                 a cadence in a neighbouring key and the final cadence, in
                 figured inversions.

    The skeleton only depends on the style, the mode, the length and the
    variant; the colour then dresses it (extensions, substitutions, passing
    chords, borrowed chords...), so the same grid can be compared in the three
    colours. Everything is deterministic.

    Chords are kept as degrees, so they are spelled from the tonic and land on
    the right steps in any N-TET (the major III of C minor is Eb, not D#).
*/
enum class ProgressionStyle
{
    Jazz,
    Pop,
    Modal,
    Baroque
};

inline constexpr ProgressionStyle kProgressionStyles[] = { ProgressionStyle::Jazz, ProgressionStyle::Pop,
                                                           ProgressionStyle::Modal, ProgressionStyle::Baroque };

/** "Jazz", "Pop", "Modal", "Baroque". */
const char* progressionStyleName (ProgressionStyle style) noexcept;

/** How far the skeleton is dressed. */
enum class ProgressionColour
{
    Simple, // plain triads (sevenths in jazz)
    Usual,  // the usual colours of the style
    Rich    // substitutions, borrowed chords, richer extensions
};

/** Lengths offered, in bars. */
inline constexpr int kProgressionLengths[] = { 4, 8, 12, 16, 32 };

/** The modes a style is written in: major and minor, or the church modes for the modal style. */
const std::vector<const ScaleType*>& progressionModes (ProgressionStyle style);

/** The mode of progressionModes (style) closest to a key: its own type, else major or minor by its third. */
const ScaleType& closestProgressionMode (ProgressionStyle style, const ScaleType& keyType);

struct StyleProgressionSettings
{
    ProgressionStyle style = ProgressionStyle::Jazz;
    const ScaleType* mode = &scales::major; // one of progressionModes (style), else the closest one is used
    int bars = 8;                           // one of kProgressionLengths, else the closest one is used
    ProgressionColour colour = ProgressionColour::Usual;
    int variant = 0;
};

/** A chord of a generated grid, relative to the tonic. */
struct GridChord
{
    /** A note as a degree of the major scale of the tonic (0..6) and an alteration: Eb in C = { 2, -1 }. */
    struct Degree
    {
        int index = 0;
        int alteration = 0;

        /** Semitones above the tonic, 0..11. */
        int semitones() const noexcept;

        /** The note in an N-division octave, `tonic` being in N divisions (Eb and D# differ in 19- or 31-TET). */
        PitchClass in (PitchClass tonic) const noexcept;

        friend bool operator== (const Degree&, const Degree&) = default;
    };

    int bar = 0;         // 0-based
    Degree root, bass;   // bass = root in root position
    std::string suffix;  // quality as in a chord symbol: "m7", "maj9", "7b9", ""
    std::string numeral; // "V7/ii", "subV7", "V6/5", "bVII" (VI, VII... are those of the natural minor in minor)

    friend bool operator== (const GridChord&, const GridChord&) = default;
};

/** Start of a section of the form. */
struct GridSection
{
    std::string label; // "A", "B", "Couplet", "Refrain", "Pont"...
    int bar = 0;

    friend bool operator== (const GridSection&, const GridSection&) = default;
};

struct StyleProgression
{
    ProgressionStyle style = ProgressionStyle::Jazz;
    const ScaleType* mode = &scales::major;
    int bars = 0;
    std::vector<GridChord> chords;     // in order, every bar has at least one
    std::vector<GridSection> sections; // empty when the grid is a single phrase
    std::vector<std::string> ideas;    // what it is made of, in French: "anatole", "substitution tritonique"...

    /** Chord symbols on `tonic` (closest 12-TET tonic), in the current note naming, one per chord. */
    std::vector<std::string> symbols (PitchClass tonic) const;
};

StyleProgression generateStyleProgression (const StyleProgressionSettings& settings);

/** `count` different grids, from `settings.variant` on (fewer if the style runs out of them). */
std::vector<StyleProgression> generateStyleProgressions (const StyleProgressionSettings& settings, int count);

/** A chord of a grid written in a key, a tuning and a meter. */
struct RealisedGridChord
{
    Chord chord;            // in the tonic's divisions
    std::vector<int> notes; // note numbers of the tuning (MIDI in 12-TET), bass first, ascending
    std::string numeral;
    std::string symbol;     // in the current note naming
    int ticks = 0;          // the chords of a bar share it: 2 + 1 + 1 beats for three chords in 4/4
};

/**
    Writes a grid on `tonic` (in N divisions): keyboard voicings, the bass in
    octave 3 and close upper voices moving the least from chord to chord,
    starting near `previous` (the chord before it, empty for none). A baroque
    grid is written for four voices instead (realiseFourParts), in their ranges.
*/
std::vector<RealisedGridChord> realiseStyleProgression (const StyleProgression& progression, PitchClass tonic,
                                                        const TimeSignature& meter, std::vector<int> previous = {});

/** The sections of a grid as sections of the form, its first chord being chord 0. */
std::vector<FormSection> formSections (const StyleProgression& progression);

} // namespace mbox::theory
