#pragma once

#include "mbox/theory/Tuning.h"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

/**
    Scala files (https://www.huygens-fokker.org/scala/scl_format.html):

      - .scl : a scale, as the pitches of its degrees above 1/1, in cents
               ("701.955") or as ratios ("3/2", "2"). The last pitch is the
               period (normally 2/1, the octave).
      - .kbm : a keyboard mapping: which MIDI key plays which degree, and the
               reference frequency.

    The Scala archive holds several thousand tunings (just intonation,
    historical temperaments, non-octave scales, world music...). Importing
    one gives a table Tuning; exporting writes any Tuning (N-TET included)
    so that other synths and tuning tools can use it.

    The Tuning model has no key map: MIDI keys reach the tuning by pitch
    (Tuning::convertNote). So from a .kbm only what places the scale in pitch
    is kept: the key of degree 0 (middle note) and the reference frequency.
    A non-linear key map is reported in the warnings and ignored.
*/
namespace mbox::theory::scala
{

/** Contents of a .scl file. */
struct ScaleFile
{
    std::string description;
    /** The pitches as written in the file ("9/8", "701.955"), degrees 1..N. */
    std::vector<std::string> pitchText;
    /** Same pitches in cents. The last one is the period. */
    std::vector<double> cents;

    int size() const noexcept { return static_cast<int> (cents.size()); }
};

/** Contents of a .kbm file. */
struct KeyboardMapping
{
    int mapSize = 0;          // 0 = linear mapping (every key is the next degree)
    int firstNote = 0;        // range of MIDI keys to retune
    int lastNote = 127;
    int middleNote = 60;      // key where degree 0 is
    int referenceNote = 69;   // key whose frequency is given
    double referenceHz = 440.0;
    int octaveDegree = 0;     // degree of the formal octave (0 = the scale size)
    std::vector<int> mapping; // degree of each key of the pattern, -1 = unmapped ("x")

    /** True when key k simply plays degree k - middleNote. */
    bool isLinear() const noexcept;

    /** Linear mapping, degree 0 on middle C, with the frequency of middle C. */
    static KeyboardMapping linear (double middleCHz);
};

/** Parses a .scl file. On failure returns nothing and, if wanted, the reason (in French). */
std::optional<ScaleFile> parseScl (std::string_view text, std::string* error = nullptr);

/** Parses a .kbm file. On failure returns nothing and, if wanted, the reason (in French). */
std::optional<KeyboardMapping> parseKbm (std::string_view text, std::string* error = nullptr);

/** A tuning built from Scala files, with what could not be kept. */
struct Import
{
    Tuning tuning;
    std::vector<std::string> warnings; // in French, for the UI
};

/**
    Builds a table tuning from a scale (and optionally a keyboard mapping).

    Degree 0 becomes step 0 (shown as C), placed on the mapping's middle note
    (MIDI 60, middle C, without a mapping) with the mapping's reference
    frequency (A4 = 440 Hz without one). Degrees beyond the period are folded
    back into it. `name` defaults to the description.
*/
Import toTuning (const ScaleFile& scale, const KeyboardMapping* mapping = nullptr, std::string name = {});

/** Writes a tuning as a .scl file. Just intervals are written as ratios, the rest in cents. */
std::string writeScl (const Tuning& tuning, std::string_view description = {});

/** Writes the .kbm that goes with writeScl: linear, degree 0 on MIDI 60 at the tuning's C4. */
std::string writeKbm (const Tuning& tuning);

/** Turns a ratio into cents (0 if not positive). */
double ratioToCents (double numerator, double denominator) noexcept;

} // namespace mbox::theory::scala
